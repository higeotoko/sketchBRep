#pragma once
// Lane calcspeed1 (docs/lanes/calcspeed1.md): how far a point is from a solid of flat faces with straight edges (a timber, a
// board, with its notches and holes), and whether it is inside, by plain arithmetic. OCCT's classifier and its distance make
// their tools anew for every point. Only a clear answer is given: at the edge of the question (kUnsure) none, and the caller asks
// OCCT as before.
#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>
#include <optional>
#include <vector>

namespace sbr::construction {
class FlatSolids {
 public:
  static constexpr double kUnsure = 2e-3;  // mm
  // Every solid of the shape; none when a face is not flat, an edge not straight, a solid not closed or inside out, or a face
  // belongs to no solid.
  static std::optional<FlatSolids> of(const TopoDS_Shape& shape);
  // Is the point in a solid or within `tol` of one? No value: too near the limit to say.
  std::optional<bool> within(const gp_Pnt& p, double tol) const;
  // The distance to the nearest face (a point inside: to its skin).
  double toSkin(const gp_Pnt& p) const;
  // Farther apart than `gap`, seen along the normal of a face of one of them. False: perhaps not.
  bool clearOf(const FlatSolids& other, double gap) const;

 private:
  struct Face {
    gp_Vec normal;  // outward, unit
    double offset = 0;
    std::vector<std::vector<gp_Pnt>> loops;  // the first is the outer one, counter-clockwise about the normal; the holes clockwise
  };
  struct Solid {
    std::vector<Face> faces;
    double lo[3], hi[3];
  };
  static double toFace(const Face& f, const gp_Pnt& p);
  static double toSolid(const Solid& s, const gp_Pnt& p);
  std::vector<Solid> solids_;
};
}  // namespace sbr::construction
