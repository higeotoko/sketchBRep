// Lane sashshape3 (docs/lanes/sashshape3.md): a shutter as its parts: the case (箱), the shaft and the curtain wound on it (巻き取り), the
// guide rails at both sides, the slats hooked into each other and the bottom bar (座板); an overhead door as its panels, tracks and
// springs. Drawn for this program in their usual form: no product's section nor sizes. The 3D runs these outlines out, the detail
// drawings draw the same ones.
//
// Coordinates: x along the opening from its left end (0..w; both ends alike), z up from its foot, d off the wall's face the shutter is
// on (a window's: the outer face, outwards; a garage's: the room's face, into the room).
#pragma once

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt2d.hxx>

namespace sbr::draw {
struct ShutterAsk {
  bool window = false;    // 窓シャッター (drawn open, wound up in its case); else a garage's, closed
  bool overhead = false;  // オーバーヘッドドア
  bool plain = false;     // on a drawing at a small scale: outlines only
  double w = 0, h = 0;    // the opening
  double side = 0, head = 0, nose = 0;  // how far the sash's frame stands outside the opening at its sides and its head, and off the wall's face
  double caseHigh = 0, caseDeep = 0;    // as a person gave them; 0: large enough for the wound curtain
};
enum class ShutterRole { Case, Shaft, Curtain, Rail, Bottom, Panel, Spring };
struct ShutterPart {
  ShutterRole role = ShutterRole::Case;
  bool across = true;  // the outline is (d, z) and runs along x from..to; else it is (x, d) and runs up z from..to
  std::vector<gp_Pnt2d> outline;
  std::vector<std::vector<gp_Pnt2d>> holes;
  double from = 0, to = 0;
};
struct Shutter {
  std::vector<ShutterPart> parts;
  double caseHigh = 0, caseDeep = 0;  // of the case as drawn; 0: none
  double curtain = 0;                 // the curtain's middle, d
  double coilD = 0, coilZ = 0, coil = 0;  // the wound curtain's middle and its diameter when it is all wound; 0: no room for it in the case given
};
Shutter shutterOf(const ShutterAsk& ask);
// The parts as solids, x, d, z as x, y, z. The same ask gives the same shapes. Never null.
std::shared_ptr<const std::vector<std::pair<ShutterRole, TopoDS_Shape>>> shutterSolids(const ShutterAsk& ask);
}  // namespace sbr::draw
