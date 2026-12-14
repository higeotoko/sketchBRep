#pragma once
// Document layer object.

#include <array>
#include <map>
#include <string>

#include <optional>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Shape.hxx>

#include "sbr/doc/Material.h"
#include "sbr/doc/Recipe.h"

namespace sbr::doc {

using ObjectId = std::string;

// Generates a random 128-bit identifier in canonical UUID text form.
ObjectId generateObjectId();


// Shell: an open surface of several faces (a solid with faces deleted, an
// open loft). Drawn on, painted and filled again, but not pushed/pulled or
// combined with Booleans until it is closed.
enum class ObjectKind { Empty, Curve, Face, Solid, Shell, Group, Instance, Annotation, Guide, Image, Other };
const char* toString(ObjectKind kind);

// An edge drawn without its line (SketchUp's hidden edge): the faces on
// both sides stay split, only the line is not shown. Found again by a point
// on the edge and its direction there (local coordinates), so it survives
// regeneration and an edge that grew along its line.
struct EdgeMark {
  gp_Pnt point;
  gp_Dir direction;
  // Lane intersect (G-C): softened (Soften Edges) - hidden and shaded smooth across, as SketchUp's soft edge.
  bool soft = false;
};
std::optional<EdgeMark> edgeMark(const TopoDS_Edge& localEdge);

// Following another object (docs/42): set only when someone asks for it.
// When the host moves this object keeps `offset` to it (pose only: the
// host's own shape changes move nothing); moved by hand, it keeps
// following from where it was put. The host gone: the object stays where
// it is (suspended, worked out each time, never stored).
struct Follow {
  ObjectId host;
  gp_Trsf offset;       // inverse(host world) * this world
  bool rebase = false;  // moved while the host was gone: offset taken again from the poses
};

// A member pinned to crossings of a grid (docs/43): its start at the
// crossing of x line `startX` and y line `startY` (axis ids), its end at
// `endX`/`endY` (a column: the same crossing). When the grid changes or
// moves, each end moves by as much as its crossing did (heights and any
// offset set by hand are kept). The grid or an axis gone: it stays put.
struct GridPin {
  ObjectId grid;
  std::string startX, startY, endX, endY;
  // Levels the ends stand on (docs/45; empty: none): when a level's
  // height changes, that end moves up or down by as much.
  std::string startLevel, endLevel;
};

struct Object {
  ObjectId id;
  ObjectId parent;  // empty: top level; otherwise a Group object
  std::string name;
  std::string layer = "Default";  // tag
  bool visible = true;
  // Locked: cannot be picked, moved or erased (still drawn and snapped to);
  // e.g. an image traced over. Unlock from the object list.
  bool locked = false;
  Color color;  // legacy colour, shown only where no material applies
  // Material of the whole object ("" = inherit from the container), and
  // faces painted on their own (these win).
  std::string material;
  std::vector<FaceMaterial> faceMaterials;
  std::vector<EdgeMark> hiddenEdges;
  gp_Trsf transform;  // local -> parent placement
  // Optional meaning ("kind": "wall", "level": "2F", "grid": "X3"), set by
  // people or agents and used to find objects. Geometry never depends on it.
  std::map<std::string, std::string> attributes;
  std::optional<Follow> follow;
  std::optional<GridPin> gridPin;

  Recipe recipe;
  TopoDS_Shape shape;  // canonical shape in local coordinates (cached result of recipe)

  // Box around the world shape as last asked (Document::worldBounds) and
  // what it was for; a cache, never saved.
  mutable TopoDS_Shape boundsShape;
  mutable std::array<double, 12> boundsPlacement{};
  mutable Bnd_Box bounds;
  // Faces painted on their own as last resolved (resolveFaceMaterials) and
  // what for (the shape, the assignments); a cache, never saved.
  mutable TopoDS_Shape faceMaterialsShape;
  mutable std::string faceMaterialsKey;
  mutable std::vector<std::pair<int, std::string>> faceMaterialsFaces;
  mutable std::size_t faceMaterialsUnresolved = 0;
  // The same for hidden edges (hiddenEdgeIndices).
  mutable TopoDS_Shape hiddenEdgesShape;
  mutable std::vector<double> hiddenEdgesKey;
  mutable std::vector<int> hiddenEdgesFound;

  ObjectKind kind() const;
  bool isContainer() const { return kind() == ObjectKind::Group; }
};

// Regenerates `object.shape` from `object.recipe`.
Status rebuild(Object& object, const RegenContext& context = {});

// After `object.shape` changed: finds each painted face again on the new
// shape and re-identifies it there (pieces of a split face each keep the
// material). Assignments whose face cannot be told stay unapplied rather
// than move to another face.
void reanchorFaceMaterials(Object& object);
// Faces painted on their own: 1-based index in TopExp::MapShapes(shape,
// FACE) order -> material id; `unresolved` counts assignments applied to
// no face.
struct FaceMaterialMap {
  std::vector<std::pair<int, std::string>> faces;
  std::size_t unresolved = 0;
};
FaceMaterialMap resolveFaceMaterials(const Object& object);
// Hidden edges of the current shape: 1-based indices in
// TopExp::MapShapes(shape, EDGE) order.
std::vector<int> hiddenEdgeIndices(const Object& object);
// Lane intersect (G-C): those of them softened (EdgeMark::soft), the same numbering.
std::vector<int> softEdgeIndices(const Object& object);
// Lane intersect (G-C): the hidden edges (by hand or softened) as world polylines, for drawings to leave out -
// except those that are the outline seen from `towardViewer` (one face beside it turned to the viewer, the other
// away): an outline is drawn even where its edge is hidden. `toWorld`: the object's placement.
std::vector<std::vector<gp_Pnt>> hiddenEdgeLines(const Object& object, const gp_Trsf& toWorld,
                                                 const gp_Dir& towardViewer);

}  // namespace sbr::doc
