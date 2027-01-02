#pragma once
// C9-1 (docs/406 §7, docs/lanes/ux4.md): the plan's drawing grid and work axis, kept with the project
// (DocumentSettings::workGrid, JSON).
//   - The grid: a square grid of `pitch` mm (910, its half 455, or any pitch the person types) that free points
//     in the plan snap to while `snap` is on.
//   - The work axis: the red / green drawing directions turned by `axisAngle` degrees (counter-clockwise from the
//     model's X) about (originX, originY), for drawing along a site that is not square to the model. The grid
//     turns with it. The model's axes, true north and every drawing stay as they are: only where the pointer
//     snaps and which way the arrow-key locks point change.
// Changing it is one undo step through the Modeler, from the screen and from the AI alike (docs/90 B-09).
#include <string>

#include <gp_Ax3.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"

namespace sbr::doc {

class Document;
class Modeler;

struct WorkGrid {
  bool snap = false;       // free points in the plan snap to the grid
  double pitch = 455.0;    // mm
  double axisAngle = 0.0;  // degrees, counter-clockwise from the model's X
  double originX = 0.0;    // mm: the work axis' origin (a grid node)
  double originY = 0.0;

  bool rotated() const;  // the work axis is not the model's
  bool operator==(const WorkGrid& o) const {
    return snap == o.snap && pitch == o.pitch && axisAngle == o.axisAngle && originX == o.originX && originY == o.originY;
  }
  bool operator!=(const WorkGrid& o) const { return !(*this == o); }
};

constexpr double kWorkGridMinPitch = 10.0;      // mm
constexpr double kWorkGridMaxPitch = 100000.0;  // mm

WorkGrid workGridOf(const Document& document);
// JSON with the keys that differ from the defaults ("{}" for the defaults).
std::string workGridJson(const WorkGrid& grid);
// Reads the JSON (missing keys keep their defaults); throws on a value out of range.
WorkGrid parseWorkGrid(const std::string& json);
// Empty when the values are usable, otherwise what is wrong (Japanese, for the person).
std::string workGridProblem(const WorkGrid& grid);
// One undo step ("Work Grid"); nothing when unchanged.
Status setWorkGrid(Modeler& modeler, const WorkGrid& grid);

// The AI's commands (CommandApi "work_grid" / "set_work_grid"): the grid as JSON {snap, pitch, axis_angle, origin,
// presets}; the args applied (keys not given stay; one undo step), returning the report. Throws std::invalid_argument.
std::string workGridReport(const Document& document);
std::string applyWorkGridArgs(Modeler& modeler, const std::string& argsJson);

// The work axis as a frame on the plane z: origin, Z up, X along the turned red axis.
gp_Ax3 workAxisFrame(const WorkGrid& grid, double z = 0.0);
// The grid node nearest to `p` (in the frame of the work axis, at p's height).
gp_Pnt nearestGridNode(const WorkGrid& grid, const gp_Pnt& p);

}  // namespace sbr::doc
