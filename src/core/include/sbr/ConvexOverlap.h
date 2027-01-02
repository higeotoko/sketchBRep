#pragma once
// Lane frame238b: the shared solid of two convex, planar-faced solids (the frame's members: boxes, or boxes with
// sloped end cuts), computed by clipping one by the other's face planes instead of a general Boolean. COM-01 uses it
// for each pair of members whose oriented boxes overlap; a shape that is not one convex planar solid gets no
// ConvexSolid and goes to the Boolean as before.

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>
#include <optional>
#include <vector>

namespace sbr::construction {

struct ConvexFace {
  gp_Vec normal;  // outward, unit
  double offset;  // normal · x = offset on the face
  std::vector<gp_Pnt> polygon;
};
struct ConvexSolid {
  std::vector<ConvexFace> faces;
};
struct ConvexOverlap {
  double volume = 0;            // mm3
  std::vector<gp_Pnt> points;   // the shared solid's vertices (none when it is empty)
};

// The shape as a convex solid: exactly one solid, every face planar with one wire of straight edges, and every vertex
// on the inner side of every face's plane. Otherwise none.
std::optional<ConvexSolid> convexSolid(const TopoDS_Shape& shape);
// The intersection of two convex solids: its volume and vertices.
ConvexOverlap convexOverlap(const ConvexSolid& a, const ConvexSolid& b);

}  // namespace sbr::construction
