#pragma once
// Lane rebardraw1 (docs/lanes/rebardraw1.md): a reinforcing bar drawn as the thing it is: from its diameter, the way it
// runs, its bends and its ends, the outline as wide as its name's number (D13: 13 mm) seen from the side, or the round of
// that diameter where it is cut. No dimension of a bar is known here (a bend's radius, a hook's tail): they are asked for.

#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt2d.hxx>

namespace sbr::draw {

enum class BarEnd { Straight, Hook90, Hook135, Hook180 };

struct BarPath {
  double dia = 10.0;                // the bar's width (its name's number, mm)
  bool deformed = true;             // 異形鉄筋: with ribs
  std::vector<gp_Pnt2d> points;     // the centre line's corners, from the start to the end
  double bendRadius = 0.0;          // the bends' inner radius (内法半径), at the corners and at the hooks
  BarEnd start = BarEnd::Straight, end = BarEnd::Straight;
  bool startLeft = true, endLeft = true;  // the side a hook turns to, going out of the bar's end
  double startTail = 0.0, endTail = 0.0;  // the straight part after a hook's bend (余長)
};

struct BarShape {
  double dia = 0.0;
  bool cut = false;                 // cut across: `outline` is the round
  std::vector<gp_Pnt2d> centre;     // the centre line, its bends and hooks as short pieces (cut: the one point)
  std::vector<gp_Pnt2d> outline;    // closed
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> ribs;  // 異形鉄筋の節 (when asked for)
  double length = 0.0;              // along the centre line
};

// The bar seen from the side. Corners too close for their radius take the largest arc there is room for.
BarShape barFromSide(const BarPath& path, bool ribs);
// The bar cut across.
BarShape barCut(const gp_Pnt2d& at, double dia);

// How far apart two bars are, surface to surface: 0 they touch, negative they run into each other.
double barGap(const BarShape& a, const BarShape& b);
// The least cover of the bar in a concrete outline (closed): negative when any of it is out.
// `open`: edges of the outline the concrete goes on over (the drawing is broken off there), by the index of their first point.
double barCover(const BarShape& bar, const std::vector<gp_Pnt2d>& concrete, const std::vector<std::size_t>& open = {});

}  // namespace sbr::draw
