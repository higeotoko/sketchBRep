#pragma once
// Solid modelling operations used by the direct-modelling tools.

#include <vector>

#include <gp_GTrsf.hxx>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>

#include "sbr/Types.h"

namespace sbr::geom {

// Fills every free boundary (hole) of an open shell that is a flat loop with
// a face and sews them in; a shell closed that way becomes a solid. Holes
// that are not flat are refused.
Result<TopoDS_Shape> capHoles(const TopoDS_Shape& shell);
// The two faces on either side of the edge through `point` along
// `direction` (its tangent there) made one, when they lie on one surface
// (one plane, or one cylinder / cone); every other edge stays. No such edge
// (it went with an earlier change): the shape unchanged.
Result<TopoDS_Shape> mergeFacesAcross(const TopoDS_Shape& shape, const gp_Pnt& point, const gp_Dir& direction);
// Whether two faces lie on one surface: one plane, or one cylinder or cone
// (same axis and size). Faces of other kinds never do here.
bool sameSurface(const TopoDS_Face& a, const TopoDS_Face& b);

// Cylindrical and conical faces: the curved faces lines and arcs divide.
bool isCylinderOrCone(const TopoDS_Face& face);
// The parts of `curve` lying exactly on `face` (never projected, never a
// chord through it) that run across it from boundary to boundary, or are
// closed on it. Their parameters are those of the source curve.
std::vector<TopoDS_Edge> curvePortionsAcross(const TopoDS_Face& face, const TopoDS_Shape& curve);
// The edges drawn into the faces of `shape` they lie on, dividing them
// (exact; a solid stays one valid solid). Edges dividing nothing: the shape
// unchanged.
// Lane intersect (G-C): with `anyFace`, edges lying on any face (flat ones too) are drawn in - the lines where
// other things meet this shape (Intersect Faces). A single face divided becomes an open shell of its pieces.
Result<TopoDS_Shape> imprintEdges(const TopoDS_Shape& shape, const std::vector<TopoDS_Edge>& edges,
                                  bool anyFace = false);

// Faces (and open shells) meeting edge to edge round a volume, joined into
// one closed solid facing outwards. Refused - with the reason - when there
// is a gap (an edge with one face), an edge shared by three faces or more
// (a face twice, a fin), more than one piece, faces passing through each
// other or no volume. `tolerance` is how far apart matching edges may be:
// kept tiny, so a gap meant to be there is never closed.
constexpr double kSewTolerance = 1e-4;  // mm
Result<TopoDS_Shape> sewIntoSolid(const std::vector<TopoDS_Shape>& pieces, double tolerance = kSewTolerance);
// The same faces joined where their edges meet, left open (a shell, or a
// compound of shells and faces where they do not all meet).
Result<TopoDS_Shape> sewOpen(const std::vector<TopoDS_Shape>& pieces, double tolerance = kSewTolerance);
// Closed into a solid when they close a volume (sewIntoSolid), else open.
Result<TopoDS_Shape> sewFaces(const std::vector<TopoDS_Shape>& pieces, double tolerance = kSewTolerance);

// Push/pull of a flat face of an open shape, as SketchUp does on a surface:
// the face moves `distance` along its normal and every edge of it gets a
// side face back to where it was. A side face on the plane of the face
// beyond that edge extends that face (pulled away from it) or divides it
// at the new edge (pushed along into it) instead of lying on top of it.
// Closed by it: a solid.
Result<TopoDS_Shape> pushPullOpenFace(const TopoDS_Shape& shape, const TopoDS_Face& face, double distance);

// Moves the vertices of a polyhedral shape (flat faces, straight edges) found
// at `points` by `delta`, keeping every face flat (SketchUp's move of an
// edge or corner). A face that would bend is refused, or with `autofold`
// divided into flat pieces along new edges (SketchUp's Autofold): the part
// whose corners stay put remains one face on its old plane and the moved
// part is cut into as few flat pieces as possible (triangles where
// needed); faces that stay flat are not divided. Only convex faces without
// holes are folded (others are refused with the reason). Refused anyway
// when a face would fold over, collapse, or the solid would cross itself.
// Lane trimedit (G-D): a point that is not a corner but lies inside a
// straight edge becomes a new corner there first (the edge is divided, in
// every face it bounds) and moves with the others; with only such points a
// zero `delta` just adds them (the shape keeps its form).
Result<TopoDS_Shape> moveVertices(const TopoDS_Shape& shape, const std::vector<gp_Pnt>& points, const gp_Vec& delta,
                                  bool autofold = false);
// Lane trimedit: whether `p` lies inside a straight edge of `shape` (not at
// its ends), within `tolerance`.
bool onStraightEdge(const TopoDS_Shape& shape, const gp_Pnt& p, double tolerance = 1e-3);

// True if the face lies on a plane; optionally returns the plane.
bool isPlanarFace(const TopoDS_Face& face, gp_Pln* planeOut = nullptr);

// Normal of a planar face taking the face orientation into account, i.e. the
// outward normal when the face belongs to a correctly oriented solid.
std::optional<gp_Dir> planarFaceNormal(const TopoDS_Face& face);

// Sweeps a planar face along `direction * distance` into a solid. The distance
// is signed relative to the face normal. The result is validated.
Result<TopoDS_Shape> extrudeFace(const TopoDS_Face& face, double distance);

// SketchUp-style push/pull of a planar face of a solid: the face is moved by
// `distance` along its outward normal by fusing (distance > 0) or cutting
// (distance < 0) a prism. Coplanar faces are merged afterwards. Fails without
// side effects if the result is not a single valid solid.
// keepLines: segments of lines that split faces earlier (SplitOp); edges on
// them are kept, so coplanar parts are not merged back together. keepCurves:
// edges drawn into curved faces earlier (ImprintOp), kept the same way.
using Segment = std::pair<gp_Pnt, gp_Pnt>;
Result<TopoDS_Shape> pushPullFace(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance,
                                  const std::vector<Segment>& keepLines = {},
                                  const std::vector<TopoDS_Edge>& keepCurves = {});

// Offsets the outer boundary of a planar face within its plane (positive =
// outwards, sharp corners as in architectural plans). Inner holes are not
// supported yet. The face normal is preserved.
Result<TopoDS_Face> offsetFace(const TopoDS_Face& face, double distance);

// SketchUp-style "draw a line across a face": splits a planar face of a
// solid with a polyline whose ends lie on the face boundary. The solid keeps
// its volume; the face becomes two (or more) faces that can be pushed/pulled
// separately. Fails if the line does not cut the face.
// The non-uniform scale of StretchOp: p -> center + M (p - center), with M
// scaling by fx / fy / fz along xDir / yDir / xDir x yDir.
gp_GTrsf stretchTransform(const gp_Pnt& center, const gp_Dir& xDir, const gp_Dir& yDir, double fx, double fy,
                          double fz);
// Applies it to a shape (exact geometry; curves and surfaces that do not
// keep their kind become NURBS).
Result<TopoDS_Shape> stretchShape(const TopoDS_Shape& shape, const gp_GTrsf& transform);

// Draws `face`'s outline offset by `distance` (negative: inwards; outwards
// would leave the face and is refused) onto the face of `solid`, dividing
// it into a frame and the inner face. The solid stays valid and closed.
Result<TopoDS_Shape> imprintOffset(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance);

Result<TopoDS_Shape> splitFace(const TopoDS_Shape& solid, const TopoDS_Face& face,
                               const std::vector<gp_Pnt>& polyline);

// Exact curved edges on a planar face. Does not project or tessellate curves.
Result<TopoDS_Shape> splitFaceWithCurve(const TopoDS_Shape& shape, const TopoDS_Face& face,
                                      const TopoDS_Shape& curve);
Result<std::vector<TopoDS_Face>> splitPlanarFaceWithCurve(const TopoDS_Face& face,
                                                        const TopoDS_Shape& curve);

// Same for a single planar face (a profile): returns the parts.
Result<std::vector<TopoDS_Face>> splitPlanarFace(const TopoDS_Face& face, const std::vector<gp_Pnt>& polyline);

// Like splitPlanarFace, but the line's first and last segments are extended
// until they cross the boundary (used when the face grew after the split).
Result<std::vector<TopoDS_Face>> splitPlanarFaceExtended(const TopoDS_Face& face,
                                                         const std::vector<gp_Pnt>& polyline);

// True if p lies on the face (inside or on its boundary) within tolerance.
bool pointOnFace(const TopoDS_Face& face, const gp_Pnt& p, double tolerance = 1e-3);
// True if p lies on the face boundary.
bool pointOnFaceBoundary(const TopoDS_Face& face, const gp_Pnt& p, double tolerance = 1e-3);

// Outward normal of a (possibly curved) face at the point nearest to p.
std::optional<gp_Dir> faceNormalAt(const TopoDS_Face& face, const gp_Pnt& p);

// Push/pull of a curved face (cylinder side, swept or lofted surface): the
// face is offset by 'distance' along its normal and the neighbouring faces
// are extended or trimmed to meet it. Fails without side effects.
Result<TopoDS_Shape> offsetSolidFace(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance);
// Push/pull of one part of a divided cylinder or cone (a line drawn across
// it, see imprintEdges): only that part moves out (or in) along its normal,
// as SketchUp, with a step to the parts beside it; the rest of the surface
// stays where it is. The lines drawn earlier are kept as in pushPullFace.
Result<TopoDS_Shape> pushPullCurvedPart(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance,
                                        const std::vector<Segment>& keepLines = {},
                                        const std::vector<TopoDS_Edge>& keepCurves = {});

// Face with 'hole' (a face strictly inside it, same plane) cut out.
Result<TopoDS_Face> cutHole(const TopoDS_Face& face, const TopoDS_Face& hole);
// True if 'inner' lies in the plane of 'outer' and strictly inside it.
bool faceInsideFace(const TopoDS_Face& inner, const TopoDS_Face& outer);

enum class BooleanOp { Union, Subtract, Intersect };

// Combines solids: Union/Intersect over all shapes, Subtract removes
// shapes[1..] from shapes[0]. Coplanar faces are merged. The result may
// contain several solids (e.g. a wall cut in two) but must not be empty.
Result<TopoDS_Shape> booleanCombine(BooleanOp op, const std::vector<TopoDS_Shape>& shapes);

}  // namespace sbr::geom
