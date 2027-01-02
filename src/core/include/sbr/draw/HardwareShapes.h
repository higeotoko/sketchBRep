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
inline constexpr double kCornerHoles = 990, kCornerPlate = 2.3;  // 火打金物 HB: between its two bolts, its thickness

// Anchor bolts, upright: y = 0 the lowest point of the hook, up to `length`. Z marked: M12 (its foot bent square), M16 (a hook).
Shape anchorSide(double d, double length, double scale);   // the hook in the paper's plane, to +x
Shape anchorEdge(double d, double length, double scale);   // seen along the hook, its shaft alone (a part of it over the foot)
Shape anchorFoot(double d, double length, double scale);   // the same whole: the bent end towards us, round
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
Shape nailFront(double head);              // a nail's or screw's head
inline constexpr double kZn65Head = 7.0, kZn90Head = 9.0, kZs50Head = 9.0;

// Plates nailed on the face, as they lie at a column's foot: y = 0 the joint, the column above it. At a head: turned over.
Shape cornerPlate(bool tee);   // CP-L (x = 0 the outside of its upright, its foot to +x) / CP-T (x = 0 its middle); ten ZN65
Shape gablePlate();            // VP: its point up the column, x = 0 its middle; eight ZN90
Shape clampFront(double length);  // かすがい C120 / C150, x = 0, y = 0 its middle, upright
Shape stripFront(double length, bool screws);  // 短ざく金物 S: y = 0 its middle, upright, its two M12 holes 30 from the ends
double stripLength(double needed);  // of 300 ... 450; 0: none is long enough
Shape plateWasherBolt(double length, double scale);  // 座金付きボルト M16W: from the washer's bearing face y = 0 up, the washer under it

// A brace's end plate: (0, 0) where the column's face (x = 0, the column at x < 0) meets the sill's top, the brace rising to +x at
// `angle` degrees with its near edge from the corner. `two`: BP-2 (45×90, ZS50 5・5・7) else BP (30×90, ZN65 3・4・3).
struct BracePlate {
  Shape front;                       // the plate, its nails and the square-necked bolt's head
  gp_Pnt2d bolt;
  std::vector<gp_Pnt2d> column, sill, brace;  // the nails
};
BracePlate bracePlate(bool two, double angle, double braceWidth);

// The roof's (published sizes; the twist's own length, the nails' places and the saddle's opened legs: a usual shape).
// Twist strap ST-9 / 12 / 15 (1.6×20×90 / 120 / 150), upright: y = 0 its middle (the joint), x = 0 its line. Its lower half is
// seen flat with its nails, its upper half on edge; turned by 180 it is the same strap from the other side.
Shape twistStrap(double length);
double twistLength(double plumb);  // the longest whose upper half stays under a rafter's top, `plumb` over the joint; 0: none
// Saddle strap SS (1.2, 18 wide, 50 across, legs of 175: 100 to the twist and 75 nailed), over a rafter whose top is `plumb` over
// the joint y = 0. Front: x = 0 the rafter's middle, the beam's face behind its feet. Side: x = 0 the beam's face, the rafter
// rising to +x by `slope`; its feet are seen on edge. `room`: the bearer's depth under the joint; its feet are opened as far as they
// need to stay on it.
Shape saddleFront(double plumb, double room);
Shape saddleSide(double plumb, double slope, double room);
bool saddleFits(double rafterWidth, double plumb);
// Corner metal CP・ZS (2.3, 50 wide, 80 up, 50 out). Side: x = 0 the post's face, y = 0 the beam's top, out to +x, its screws in
// both. Front: x = 0 its middle.
Shape cornerSide();
Shape cornerFront();
inline constexpr double kZn40Head = 6.0;

struct Source {
  std::string part, sizes, assumed, url, read;
};
const std::vector<Source>& hardwareSources();
}  // namespace sbr::draw::hardware
