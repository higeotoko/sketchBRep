#pragma once
// Lane housefix1 (docs/lanes/houses2.md §6 1 and 2): what the drawings draw once although the model holds it twice, and
// the floor as it is built round a unit bath.
//
// - A wall's 面材 (the frame's wall_panel) that is also a layer of the wall's own type is one board: a view that shows the
//   wall draws the wall's layer, and of the panel only what the wall does not cover (its strip on the sill or the beam).
// - The frame's 床下地合板 (floor_sheathing) inside a floor's own thickness is one board: a floor whose type names that
//   layer draws it (the frame's boards are left out); a floor of no type is drawn over the boards only (its finish).
// - Under a unit bath, and in a bathroom where the frame has no floor framing, there is no floor board and no floor
//   insulation.
// - The insulation of a floor on timber members lies between them, under the lowest board (床の充填断熱), not in the boards.
//
// The model is not changed: this is how it is drawn. Worked out once for a document (Document::kept) and only read.
#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/doc/Document.h"

namespace sbr::doc {

struct DrawnFloor {
  // The floor without the places of `baths` (its own shape when there are none), and that without the frame's boards
  // inside it too (of a floor with no type layers).
  TopoDS_Shape open, drawn;
  std::vector<std::string> baths;             // the names of the bathrooms with no floor under them
  std::vector<std::vector<gp_Pnt>> bathAreas;  // their outlines
  std::vector<bool> bathFramed;                // the frame still has 大引・根太・床板 under it (to be made again)
  double underside = 0.0;                      // the world height of the lowest board's underside (the floor's own, when lower)
  bool onMembers = false;                      // it lies on timber members (大引・根太・床梁) of a frame
  double membersTop = 0.0;                     // the top of the 大引・床梁: `underside`, or the underside of the 根太 there
  // The top of insulation `thickness` thick put between the members: between the 根太 where it fits in their depth, else
  // between the 大引 under them.
  double insulationTop(double thickness) const { return thickness <= underside - membersTop + 0.5 ? underside : membersTop; }
};

struct DrawnOnce {
  struct Doubled {
    std::vector<ObjectId> hosts;  // the walls / the floor whose layer it is
    TopoDS_Shape rest;            // what the hosts do not cover; null: nothing
  };
  std::map<ObjectId, Doubled> boards;  // the frame's boards that are layers of a wall or a floor
  std::map<ObjectId, DrawnFloor> floors;
};
DrawnOnce drawnOnce(const Document& document);
// Lane wronganswer1 (docs/406 その 46, I): what is under the first storey's bathroom, in the words of every sheet that shows the place:
// the 計画概要's 「1 階の浴室の下」, or 「未決定」. `drawnOnFoundation`: the sheet's own drawing has the unit bath on the foundation (said when
// a floor was chosen). "": no bathroom on that storey.
std::string bathFloorWords(const Document& document, bool drawnOnFoundation = false);

// The distance the frame's 間柱 (role stud) and 大引 (floor_girder) are set out at in the model: from each to the column,
// 間柱, 大引 or 土台 standing next to it, the most frequent of them (docs/lanes/houses2.md §6 3); a role is not there when the
// model has none of it side by side.
std::map<std::string, double> usualSpacing(const Document& document);

// Along an upright cut (`toLocal`: world to the view, X along the cut, Y up, Z the depth from it): where the floor's
// members stand in the band from `bottom` to `top` (world heights), as intervals of X in order, met ones joined.
std::vector<std::array<double, 2>> membersInBand(const Document& document, const gp_Trsf& toLocal, double bottom, double top);

}  // namespace sbr::doc
