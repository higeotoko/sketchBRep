#pragma once
// Lane refbuild3 (docs/lanes/refbuild3.md): a room whose timber floor lies under its storey's (a sunken living room).
//
// Lane upperfloor1 (docs/lanes/upperfloor1.md): a room of the second storey too, by one of three ways a person chooses
// (`method`); none chosen: nothing is made, the answer says 入力待ち with what each way would do there.
//
// One room of the lowest storey, its floor `drop` mm under the FL; a part of a room is parted first by a room line
// (Modeler::divideRoom), so its area, ceiling height and finishes are a room's own. What it is in the model:
// - the room's marker keeps what was asked (attribute "lowered_floor_shape") and the room's 床の高さ (FL から) is set;
// - the floors made by the slab tool are opened over the room and a floor like them is laid at the lower height;
// - the step (上がり框) where the raised floor meets it over a room line, and the upright boards round the drop;
// - the timber frame is made again with inputs.low_floors (a sill on each side, a floor of its own on 床束 inside), and
//   the foundations made from it again, so stems stand under those sills. The foundation's bottom is dug down
//   only when asked (`dig`, docs/lanes/refbuild6.md); else a drop whose girders would reach the concrete is refused.
// What cannot be made yet is refused or told as 未評価, never drawn as an ordinary floor: a third storey, a raised floor,
// an outline off the frame's grid, two lowered rooms parted only by a room line.

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
class Modeler;

struct LoweredFloorShape {
  ObjectId room;
  std::string name;
  std::vector<gp_Pnt> outline;  // world, plan (z = 0), counter-clockwise: the room's outline when it was made
  double floorZ = 0.0;          // the storey's FL
  double drop = 0.0;            // mm under it
  double inset = 0.0;           // from the outline to the lowered floor's edge
  bool step = true;
  double dig = 0.0;             // lane refbuild6: the foundation's bottom under it this much lower (mm); 0: not dug
  bool digSame = false;         // as much as the floor
  double ceilingAdded = 0.0;    // put on the room's ceiling height so the ceiling stays where it was
  std::optional<double> offsetBefore;
  std::string method;           // lane upperfloor1: "beams" | "hung" | "layers" on the second storey; empty on the lowest
  std::vector<ObjectId> fixtures;  // lane upperfloor1: those that went down with it
  bool upper() const { return !method.empty(); }
  double top() const { return floorZ - drop; }
};
std::optional<LoweredFloorShape> loweredFloorOf(const Document& document, const Object& marker);
std::vector<LoweredFloorShape> loweredFloorsIn(const Document& document);

// One undo step; nothing changes when it is refused. {room, drop (mm, positive), keep_ceiling? (true: the ceiling stays, the
// room's ceiling height grows by the drop), step? (true), frame? (true), foundation? (true),
// method? (lane upperfloor1, for a room of the second storey: "beams" | "hung" | "layers"; none given: {status:
// "needs_input", choices: [{method, name, text, possible, why}]} and nothing changed),
// dig? (lane refbuild6: true = the foundation's bottom goes down as much as the floor, or mm; false / 0 = not dug)}.
Result<std::string> lowerFloor(Modeler& modeler, const std::string& argsJson);
// {room}: the floor back at the FL (the frames and foundations made again without it).
Result<std::string> restoreFloor(Modeler& modeler, const std::string& argsJson);
// {lowered_floors: [{room, name, drop, top_z, area_m2, floor, girders, posts, steps, checks: [{item, status, text}],
// problems: [text]}], not_shaped: [{room, name, text}], text}.
std::string loweredFloorsJson(const Document& document);
// Lane upperfloor1: the three ways in the drawings' words ("" for another).
std::string loweredFloorWay(const std::string& method);
// Lane upperfloor1: what under and round an upper lowered floor cannot follow it: the ceiling of the room below, the beams too
// shallow to carry the lower ones, a stair, a wall or a fixture left at the old height, for 納まらない所 (SiteFit.h).
struct UpperFloorMisfit {
  std::string kind, text, todo;
  std::vector<ObjectId> ids;
  gp_Pnt at;
};
std::vector<UpperFloorMisfit> upperFloorMisfits(const Document& document);
// For the drawing set's check: one text per thing wrong or not evaluated.
std::vector<std::string> loweredFloorIssues(const Document& document);

}  // namespace sbr::doc
