#pragma once
// Lane doma (docs/428 P0', docs/lanes/doma.md): an earth floor (土間: a 玄関's) as a shape.
//
// A room, or a part of a room (a 玄関 that is one room with its ホール), is made an earth floor: its floor is lower than
// the storey's FL by a step. What that is in the model:
// - the room's marker keeps what was asked (attribute "earth_floor_shape": the outline, the floor's height from the FL,
//   the concrete's thickness), so everything else can be made again and the drawings and the envelope's inputs read it;
// - the floors made by the slab tool are opened over it (Modeler::setEarthFloorOpenings);
// - the timber frames whose grid it lies on are made again with inputs.earth_floors (no girders, joists, boards or
//   floor posts in it; a sill on each of its sides), and the foundations made from those frames are made again with
//   inputs.earth_floors (the 土間コンクリート between the stems, the fill under it): the stems under the sills stand
//   all round the earth floor;
// - a step (上がり框) where the raised floor meets it: along a side inside the room, and across each door of an inner
//   wall on its outline.
// Sizes with no source in a law (the concrete's thickness, the step's section) are inputs with a default for drawing,
// told as such in the result; nothing here is a check of the structure.

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
class Modeler;

struct EarthFloorShape {
  ObjectId room;
  std::string name;              // the room's name
  bool whole = true;             // the whole room (its outline as the walls were when it was made)
  std::vector<gp_Pnt> outline;   // world, plan (z = 0), counter-clockwise
  double floorOffset = 0.0;      // the earth floor's top from the storey's FL (mm, 0 or less)
  double floorZ = 0.0;           // the storey's FL (the room marker's height)
  double thickness = 150.0;      // the concrete
  bool fill = true, step = true;
  // Lane housefix2: the finish of an earth floor that is a part of its room (the room's own finish is the raised floor's): the
  // 仕上げ表's row. The whole room's is the room's.
  std::string finish = {}, skirting = {};
  double top() const { return floorZ + floorOffset; }
};
// The earth floor kept on a room's marker; none when the marker has none (or it cannot be read).
std::optional<EarthFloorShape> earthFloorOf(const Document& document, const Object& marker);
std::vector<EarthFloorShape> earthFloorsIn(const Document& document);

// One undo step; nothing changes when it is refused. `argsJson`:
// {room, outline?: [[x, y], ...] (a part of the room; absent: the whole room), floor_offset? (mm from the FL, 0 or less;
//  absent: the one kept, else the room's 床の高さ), thickness? (default 150), fill? (true), step? (true),
//  finish? (lane refcompare5: the finish of a part, one line; with {room, finish} alone the kept part only gets its words),
//  frame? (true: make the frames again), foundation? (true: make the foundations again)}.
// The result (JSON) says what was done and what was left with the reason.
Result<std::string> makeEarthFloor(Modeler& modeler, const std::string& argsJson);
// {room}: the earth floor taken away (the floors closed, the frames and foundations made again without it, the steps
// gone). The room's 床の高さ stays as it is.
Result<std::string> removeEarthFloor(Modeler& modeler, const std::string& argsJson);
// Lane housefix2: {room, finish?, skirting?}: the words of a part's finish and 巾木 ("" takes one away). One undo step; the
// shapes stay as they are.
Result<std::string> setEarthFloorFinish(Modeler& modeler, const std::string& argsJson);
// The name of its row in the schedules: 「玄関・ホール（土間）」.
std::string earthFloorRowName(const EarthFloorShape& floor);
// What there is now: {earth_floors: [{room, name, whole, outline, floor_offset, top_z, thickness, floors_opened,
// floor_framing_inside, concrete (the foundation's part or null), steps, problems: [text]}], candidates: [{room, name,
// why}] (rooms of the lowest storey whose floor is under the FL, or 玄関 by kind, with no earth floor), text}.
std::string earthFloorsJson(const Document& document);
// For the drawing set's check: one text per thing wrong (an earth floor not made into a shape, or out of date).
std::vector<std::string> earthFloorIssues(const Document& document);

}  // namespace sbr::doc
