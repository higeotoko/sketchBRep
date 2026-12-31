#pragma once

// Lane sashmodel1 (docs/lanes/sashmodel1.md): the triangles of plain solids made straight from their corners.

#include <TopoDS_Shape.hxx>

namespace sbr::geom {
// Gives every face of `solid` its triangles (and every edge its place on them), as BRepMesh_IncrementalMesh would, when each
// face is flat between straight edges and arcs, or part of a cylinder between two arcs and two lines along it: the members of
// a sash, boards, plates with round corners, pins. The general mesher took most of the time of opening a house for these.
// An arc is never farther than `linear` from its chords, nor turns more than `angular` (radians) in one. The geometry stays
// as it is. False: a face of another kind (or already meshed in part): nothing was changed; for the general mesher.
bool meshStraight(const TopoDS_Shape& solid, double linear, double angular);
}  // namespace sbr::geom
