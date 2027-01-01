#pragma once
// Snapping and inference evaluated on canonical B-rep geometry.
//
// Candidates come from exact vertices, edge curves and faces rather than from
// display mesh nodes. Screen-space tolerances are applied through a projector
// supplied by the viewport, which keeps this module independent from the GUI.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gp_Ax3.hxx>
#include <gp_Dir.hxx>
#include <gp_Lin.hxx>
#include <gp_Pln.hxx>
#include <gp_Pnt.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>

namespace sbr::snap {

enum class SnapKind {
  None,
  Endpoint,
  Midpoint,
  OnEdge,
  OnFace,
  Origin,
  AxisX,
  AxisY,
  AxisZ,
  Locked,
  Parallel,       // parallel to a tracked edge, from the anchor
  Perpendicular,  // perpendicular to a tracked edge, from the anchor
  FromPoint,      // on an axis line through a tracked point
  WorkPlane,
  Intersection,   // where a guide crosses another guide or an edge
  GridPoint,      // a node of the drawing grid (C9-1, docs/lanes/ux4.md)
  // Lane snaps (docs/lanes/snaps.md):
  Center,                // the centre of a circle / arc / ellipse
  ApparentIntersection,  // two edges that cross on the screen only (one in front of the other): on the nearer one
  Extension,             // on the line of a straight edge, beyond its end (the end paused on: referencePoint)
  PerpendicularFoot,     // the foot of the perpendicular from the anchor onto a straight edge
  Tangent,               // where a line from the anchor touches a circle / arc
};
const char* toString(SnapKind kind);

// Lane snaps: the kinds of inference a person (or the AI) can turn on and off, as AutoCAD's object snaps.
// Several SnapKinds may fall under one switch (Axis: the red / green / blue axes and "from point";
// Intersection: real and apparent ones); guides (their lines and crossings) have a switch of their own.
enum class SnapToggle : int {
  Endpoint, Midpoint, Center, Intersection, Extension, PerpendicularFoot, Tangent, OnEdge, OnFace,
  Axis, Parallel, Perpendicular, Guide, Grid, Origin,
  Count
};
constexpr int kSnapToggleCount = static_cast<int>(SnapToggle::Count);
// A stable id for settings and the AI ("endpoint", "midpoint", "center", "intersection", "extension",
// "perpendicular_foot", "tangent", "on_edge", "on_face", "axis", "parallel", "perpendicular", "guide", "grid",
// "origin"), and back.
const char* toggleId(SnapToggle toggle);
std::optional<SnapToggle> toggleFromId(const std::string& id);

struct SnapFilter {
  bool enabled = true;      // the master switch: off = no inference at all (the work plane only)
  std::uint32_t off = 0;    // kinds turned off (bit = SnapToggle)
  bool on(SnapToggle t) const { return enabled && !(off & (1u << static_cast<int>(t))); }
  void set(SnapToggle t, bool on) {
    const std::uint32_t bit = 1u << static_cast<int>(t);
    off = on ? (off & ~bit) : (off | bit);
  }
  bool operator==(const SnapFilter& o) const { return enabled == o.enabled && off == o.off; }
};

struct Ray {
  gp_Pnt origin;
  gp_Dir direction;
};

struct ScreenPoint {
  double x = 0.0;
  double y = 0.0;
};

using Projector = std::function<ScreenPoint(const gp_Pnt&)>;

struct SnapQuery {
  Ray ray;
  ScreenPoint cursor;
  Projector project;
  double pixelTolerance = 10.0;
  // Camera looking direction. With a perspective projector it must be given
  // so that shapes can be culled by screen position (points behind the
  // camera plane do not project); without it the ray direction is used,
  // which is exact for orthographic views.
  std::optional<gp_Dir> viewDirection;
  std::optional<gp_Pnt> anchor;          // enables axis inference
  std::optional<gp_Dir> lockedDirection; // Shift lock: result constrained to anchor + t*dir
  gp_Pln workPlane{gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1)};
  bool snapToGeometry = true;
  // SketchUp-style tracking: points/edges the cursor recently paused on.
  std::vector<gp_Pnt> trackedPoints;      // enables "from point" axis inference
  std::vector<gp_Dir> trackedDirections;  // enables parallel/perpendicular inference
  // Hysteresis: the point snapped last time stays the result while the
  // cursor is within 1.5x the tolerance of it, so nearby candidates do not
  // flicker (spec 07 §5.1).
  std::optional<gp_Pnt> stickyPoint;
  // C9-1 (docs/lanes/ux4.md):
  // The red and green axes (the work axis; the model's X and Y unless turned). Blue stays Z.
  gp_Dir axisX{1, 0, 0};
  gp_Dir axisY{0, 1, 0};
  // A drawing grid on `frame`'s XY plane: a point not on anything (the plane, a face) goes to the nearest node,
  // and a point on the red / green axis from the anchor keeps to the grid's steps.
  struct Grid {
    gp_Ax3 frame;
    double pitch = 0.0;
  };
  std::optional<Grid> grid;
  // Guides (grid lines) snap where faces hide them too: in the plan the walls stand on the grid lines.
  bool guidesSeeThrough = false;
  // Lane snaps: the kinds turned off are not offered (the person's / the AI's choice, docs/lanes/snaps.md).
  SnapFilter filter;
};

struct SnapResult {
  SnapKind kind = SnapKind::None;
  gp_Pnt point;
  std::optional<gp_Dir> faceNormal;  // OnFace: outward normal at the point
  std::optional<gp_Dir> axis;        // Axis*/Locked/Parallel/...: inferred direction
  std::optional<gp_Pnt> referencePoint;  // FromPoint (and axis intersections): tracked point
  std::optional<gp_Dir> edgeDirection;   // OnEdge on a straight edge: its direction
  int shapeIndex = -1;               // index into the shapes passed to setShapes
  TopoDS_Face face;                  // OnFace: the hit face

  bool valid() const { return kind != SnapKind::None; }
};

// Lane snaps: which switch a result falls under (none for the work plane and the Shift lock, always there).
std::optional<SnapToggle> toggleOf(const SnapResult& result);

class InferenceEngine {
 public:
  // All shapes at once (shapeIndex = position), replacing any keyed ones.
  void setShapes(const std::vector<TopoDS_Shape>& shapes);
  // Incremental updates: one entry per key (e.g. object id). Only the given
  // shape is (re)indexed, so a small edit does not rebuild the whole model.
  void setShape(const std::string& key, const TopoDS_Shape& shape);
  void removeShape(const std::string& key);
  std::size_t shapeCount() const;
  // Guides: infinite construction lines. They snap along their whole length
  // (no end or mid points) and where they cross each other or an edge.
  void setGuides(const std::vector<gp_Lin>& guides);
  SnapResult snap(const SnapQuery& query) const;
  // False when a face lies between the viewer and the point, or the point
  // is cut away by the section plane.
  bool isVisible(const gp_Pnt& point, const Ray& ray) const;
  // X-ray: faces no longer hide points behind them.
  void setSeeThrough(bool on) { seeThrough_ = on; }
  // Section plane: geometry on the side its normal points to is ignored.
  void setClip(const std::optional<gp_Pln>& removedSide) { clip_ = removedSide; }
  bool isClipped(const gp_Pnt& point) const;

 private:
  struct EdgeEntry;
  struct Slot;
  struct Cache;
  void rebuildGuidePoints() const;
  // Lane snaps (docs/lanes/snaps.md): crossings / perpendicular feet / tangents near the cursor, and extensions.
  void addEdgePoints(const SnapQuery& q, const std::vector<std::reference_wrapper<const Slot>>& nearby,
                     std::vector<std::pair<double, SnapResult>>& out) const;
  std::optional<SnapResult> extensionSnap(const SnapQuery& q) const;
  static const std::vector<EdgeEntry>& noEdges();
  std::shared_ptr<Cache> cache_;
  std::vector<gp_Lin> guides_;
  mutable std::vector<gp_Pnt> guidePoints_;
  mutable std::vector<gp_Pnt> guideCrossings_;  // those of guidePoints_ where two guides cross
  mutable bool guidePointsDirty_ = false;
  std::optional<gp_Pln> clip_;
  bool seeThrough_ = false;
};

// Closest point on the infinite line (p, dir) to the ray.
gp_Pnt closestPointOnLineToRay(const gp_Pnt& p, const gp_Dir& dir, const Ray& ray);

}  // namespace sbr::snap
