// Lane frame-roof (roadmap C2-5, docs/lanes/frame-roof.md): the roofs standing in the model (Modeler::createRoof:
// 切妻・寄棟・片流れ, an L with its valley, cut by the upper storey, with sides against walls) read as what a roof frame
// has to follow: the planes of their undersides (the faces of the solid that look down), each with the parts of the
// plan it roofs, and the lines where two planes meet (棟・隅棟・谷). Read from the solid as it stands, so whatever
// way the roof was worked out (rectangles, the moving sides of docs/164, cuts) gives the same thing.
// Geometry only: no member, no size. ConstructionFrame.cpp makes the 小屋組 from it.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/doc/Document.h"

namespace sbr::construction {

struct RoofFitPoint {
  double x = 0.0, y = 0.0;
};
using RoofFitLoop = std::vector<RoofFitPoint>;

// One plane of a roof's underside: z = a x + b y + c over the faces (plan polygons: every loop of every face, a
// point is in a face when it is inside an odd number of its loops).
struct RoofFitPlane {
  double a = 0.0, b = 0.0, c = 0.0;
  std::vector<std::vector<RoofFitLoop>> faces;
  double z(double x, double y) const { return a * x + b * y + c; }
  double slope() const;                     // rise per unit of run
  bool covers(double x, double y) const;    // in plan
  double planArea() const;                  // mm2
  // The stretches of the line p + t d (plan) that lie on the plane's faces, as sorted [t0, t1] pairs, stretches
  // that touch joined.
  std::vector<std::pair<double, double>> clip(double px, double py, double dx, double dy) const;
};

// Where two planes of one roof meet.
struct RoofFitLine {
  enum class Kind { Ridge, Hip, Valley };  // 棟（水平）・隅棟（下り、出隅）・谷
  Kind kind = Kind::Ridge;
  gp_Pnt from, to;  // the lower end first for a hip or a valley
  int planes[2] = {0, 0};
};

struct RoofFit {
  doc::ObjectId id;
  std::string name, kind;       // the roof's name; gable | hip | shed
  double bearing = 0.0;         // z the roof bears at (its underside over its outline: the top of the plates)
  RoofFitLoop outline;          // the lines it bears on, in plan
  bool joined = false;          // joined to other roofs (Modeler::joinRoofs): the valleys between them are not read
  std::vector<RoofFitPlane> planes;
  std::vector<RoofFitLine> lines;
  // The plane over a plan point, or -1.
  int planeAt(double x, double y) const;
};

// Every roof made by the roof tool that can still be read (not reshaped by hand, not tilted), in the coordinates of
// a frame: plan through `toFrame` (the inverse of the grid's world placement: horizontal, unscaled), z as in the world.
std::vector<RoofFit> roofsToFit(const doc::Document& document, const gp_Trsf& toFrame);

}  // namespace sbr::construction
