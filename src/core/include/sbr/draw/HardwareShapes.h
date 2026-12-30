// Lane jointdraw1 (docs/lanes/jointdraw1.md): the timber frame's hardware as line drawings at its real size (mm): hold-downs,
// strap bolts, anchor bolts, hexagon bolts, nuts, washers. Each is drawn from published sizes (hardwareSources: the page and the
// day it was read); a size no page gives is a usual shape (HardwareSource::assumed) and is never written on a sheet as a number.
// No picture of a source is copied. The products stay 「同等以上」: a shape is the one the sheet names, not a choice of maker.
#pragma once

#include <string>
#include <vector>

#include <gp_Pnt2d.hxx>

#include "sbr/draw/Drawing.h"

namespace sbr::draw::hardware {

struct Shape {
  std::vector<Item> items;                    // in the part's own frame, mm
  std::vector<std::vector<gp_Pnt2d>> bodies;  // its outlines: what lies behind them is not seen
};
struct Place {
  gp_Pnt2d at;
  double turn = 0;      // degrees, anticlockwise
  bool mirror = false;  // left and right first, then turned
};
// Puts the part on the view; the lines already there are cut where it hides them (`covers`), so nothing is painted over (a DXF's
// lines stay true). Items under `from` are left alone.
void put(View& view, const Shape& shape, const Place& place, bool covers = true, std::size_t from = 0);
// The view's lines, polylines and arcs inside a closed outline taken out.
void hide(View& view, const std::vector<gp_Pnt2d>& outline, std::size_t from = 0);

// `scale` 10 for 1:10: threads and plates' edges at 1:10 and larger; plainer when smaller.
// Hexagon bolt: from the head's bearing face (x = 0) along +x; the head is at x < 0. `thread`: its length from the end.
Shape boltSide(double d, double length, double thread, double scale);
Shape headFront(double d);                              // the head (or a nut) seen along the bolt
Shape nutSide(double d);                                // from its bearing face x = 0 to x > 0
Shape washerSide(double thickness, double width);       // from x = 0 to its thickness
Shape washerFront(double width, bool round, double hole);
double nutHeight(double d);

// Anchor bolts, upright: y = 0 the lowest point of the hook, up to `length`. Z marked: M12 (its foot bent square), M16 (a hook).
Shape anchorSide(double d, double length, double scale);   // the hook in the paper's plane, to +x
Shape anchorEdge(double d, double length, double scale);   // seen along the hook
double anchorEmbedment(double d);                       // 250 / 360 (the Z mark's own mark on the shaft)
double anchorLength(double d, double needed);           // the shortest one sold of at least `needed`; 0: none is

// Hold-down HD-B10 / 15 / 20 / 25 by its bolts (2 to 5). x = 0 the column's face, y = 0 its foot.
Shape holdDownCut(int bolts);    // cut at its middle, standing out to +x
Shape holdDownFront(int bolts);  // facing it, x = 0 its middle
std::vector<double> holdDownHoles(int bolts);  // heights of the M12 holes
double holdDownLength(int bolts);
inline constexpr double kHoldDownAnchor = 40.0, kHoldDownBase = 9.2, kHoldDownPlate = 3.2, kHoldDownWidth = 80.0;

// Strap bolt SB-F / SB-F2 (`screw`: SB-F's hole for a ZS50). y = 0 the plate's end by the bolt hole, the rod up to `length`.
Shape strapSide(double length, double scale);  // x = 0 the column's face, standing out to +x
Shape strapFront(double length, bool screw, double scale);
double strapLength(double needed);  // of 280 ... 430; 0: none is long enough
inline constexpr double kStrapPlate = 130.0, kStrapHole = 25.0, kStrapScrew = 50.0, kStrapAxis = 3.2 + 10.65 / 2;
Shape screwSide(double length, double d);  // from the plate's face x = 0 into the timber (+x)

struct Source {
  std::string part, sizes, assumed, url, read;
};
const std::vector<Source>& hardwareSources();
}  // namespace sbr::draw::hardware
