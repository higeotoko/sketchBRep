#pragma once

// Lane sashmodel1 (docs/lanes/sashmodel1.md): the sash as solids, put together from its section (SashSection.h): every
// extrusion of the upright and the level section run along its side of the frame. The one maker of a sash's shape for the
// 3D, the elevations and the exports; the detail drawings take the same section.
//
// How the members meet (as an aluminium-resin sash is put together): the uprights run through and the heads and sills stop
// at them (縦勝ち), for the frame and for each leaf; the 額縁 are mitred (留め).
//
// Local coordinates: x to the right as seen from the room (0..W), y from the frame's room face to the outside, z up (0..H).

#include <memory>
#include <vector>

#include <TopoDS_Shape.hxx>

#include "sbr/doc/SashSection.h"

namespace sbr::doc {
enum class SashFitment { None, Crescent /*クレセント*/, Pull /*引手*/, Handle /*ハンドル*/ };
struct SashPiece {
  SashRole role = SashRole::Frame;
  SashMaterial material = SashMaterial::Unknown;
  int leaf = -1;  // 0: the outer track's; -1: the frame's; of four from the left 0, 1, 2, 3
  SashFitment fitment = SashFitment::None;
  TopoDS_Shape shape;
};
// Whole: every part as the section has it. Outer: outlines only (no hollows, a leaf's rail as its closed outline, no gaskets
// nor spacers, a leaf's panes as one), with the hardware: the screen and the exports. Plain: the same without the hardware,
// and of the frame what is seen: the elevations and sections of a drawing set, where every line costs.
// Exchange: as Outer, for the files given to others: the hardware as plain blocks, no packing (every curved face is hundreds
// of lines there). Small: a drawing at a small scale: the outline, and the line where the leaves of a 引違い meet. Middle: between Plain and
// Small: the frame about the wall's hole in one outline, each leaf a plain board in its own track.
enum class SashForm { Whole, Outer, Plain, Exchange, Small, Middle };
struct SashSolidsAsk {
  SashAsk sash;
  double trimInto = 0;    // the 額縁 from the frame's room face into the room (0: none)
  double trimThick = 25;
  int panels = 2;         // of a 引違い: 2, or 4 (the middle two nearer to the room, their stiles against each other)
  bool hingeLeft = true;  // a hinged leaf's hinge, as seen from the room
  double grip = 950;      // of a door, over the frame's foot
  SashForm form = SashForm::Outer;
  // How far the wall's hole stands inside the frame's outline (0: the wall is cut to the outer size), and the wall's outer
  // face from the frame's room face.
  double holeSide = 0, holeHead = 0, holeFoot = 0, wallFace = 0;
  bool wallMeetsTrim = false;  // the wall's board goes as far as the 額縁: no packing between
};
// The same ask gives the same shapes (shared: the screen meshes them once). Never null; empty when the size is too small.
std::shared_ptr<const std::vector<SashPiece>> sashSolids(const SashSolidsAsk& ask);
// Lane sashshape2: the front of the same sash, for the 建具表's drawing of it: each leaf (and the light over a 無目) and its pane as
// they are seen, from the room or from outside, x to the right, 0 at the frame's left end on that side.
struct SashFront {
  struct Part {
    int leaf = -1;         // as SashPiece's; -1: the pane in a FIX's own frame
    double x0 = 0, x1 = 0, z0 = 0, z1 = 0;      // the leaf
    double gx0 = 0, gx1 = 0, gz0 = 0, gz1 = 0;  // its pane (none: a flush door)
    bool pane() const { return gx1 > gx0 && gz1 > gz0; }
  };
  std::vector<Part> parts;  // from left to right; the light last
  std::optional<SashBar> bar;
};
SashFront sashFront(const SashSolidsAsk& ask, bool fromRoom);
// The hardware of a door on one of its faces, in its usual form: x along the leaf, y square to it, z up; `face` the leaf's
// face, `out` (1 or -1) which way of y is off it. The rose, its neck and the lever, which points `way` (1 or -1) along x.
std::vector<TopoDS_Shape> leverHandle(double x, double z, double face, double out, double way);
// 引手 of a sliding leaf: a rim with round ends about its hollow, and the hollow's bottom.
std::vector<TopoDS_Shape> fingerPull(double x, double z, double face, double out, double half);
}  // namespace sbr::doc
