#include "sbr/display/DisplayMesh.h"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Tool.hxx>
#include <GCPnts_TangentialDeflection.hxx>
#include <Poly_Triangulation.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>

namespace sbr::display {

int smoothAcrossSoftEdges(const TopoDS_Shape& display, const std::vector<int>& softEdges, const DisplayQuality& quality) {
  if (display.IsNull() || softEdges.empty()) return 0;
  TopTools_IndexedMapOfShape edges, faces;
  TopExp::MapShapes(display, TopAbs_EDGE, edges);
  TopExp::MapShapes(display, TopAbs_FACE, faces);
  TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
  TopExp::MapShapesAndAncestors(display, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
  // Faces joined across soft edges: one smooth group each.
  std::vector<int> group(faces.Extent() + 1);
  for (int i = 0; i <= faces.Extent(); ++i) group[i] = i;
  const std::function<int(int)> root = [&](int i) { return group[i] == i ? i : group[i] = root(group[i]); };
  std::vector<bool> smooth(faces.Extent() + 1, false);
  for (int e : softEdges) {
    if (e < 1 || e > edges.Extent()) continue;
    const int k = edgeFaces.FindIndex(edges(e));
    if (k == 0) continue;
    int first = 0;
    for (const TopoDS_Shape& f : edgeFaces(k)) {
      const int i = faces.FindIndex(f);
      if (i == 0) continue;
      smooth[i] = true;
      if (first == 0) first = i;
      else group[root(i)] = root(first);
    }
  }
  BRepMesh_IncrementalMesh mesher(display, quality.linearDeflection, Standard_False, quality.angularDeflection,
                                  Standard_True);
  // The faces' outward normals at their nodes, summed per group where they meet (one per face at a point).
  using Key = std::tuple<long long, long long, long long>;
  const auto keyOf = [](const gp_Pnt& p) {
    return Key{std::llround(p.X() * 100), std::llround(p.Y() * 100), std::llround(p.Z() * 100)};
  };
  struct Node {
    std::vector<gp_Dir> normals;  // outward, world
    std::vector<Key> keys;
  };
  std::map<int, Node> nodes;  // by face
  std::map<std::pair<int, Key>, gp_Vec> sums;
  for (int i = 1; i <= faces.Extent(); ++i) {
    if (!smooth[i]) continue;
    const TopoDS_Face face = TopoDS::Face(faces(i));
    TopLoc_Location location;
    const Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, location);
    if (tri.IsNull() || tri->NbNodes() == 0) continue;
    const gp_Trsf trsf = location.Transformation();
    BRepAdaptor_Surface surface(face, Standard_False);
    // Per node: the surface's normal (outward), else the triangles'.
    std::vector<gp_Vec> fromTriangles(tri->NbNodes() + 1, gp_Vec(0, 0, 0));
    for (int t = 1; t <= tri->NbTriangles(); ++t) {
      int a, b, c;
      tri->Triangle(t).Get(a, b, c);
      const gp_Pnt pa = tri->Node(a), pb = tri->Node(b), pc = tri->Node(c);
      const gp_Vec n = gp_Vec(pa, pb).Crossed(gp_Vec(pa, pc));
      fromTriangles[a] += n;
      fromTriangles[b] += n;
      fromTriangles[c] += n;
    }
    Node node;
    std::set<Key> mine;
    for (int n = 1; n <= tri->NbNodes(); ++n) {
      gp_Vec normal(0, 0, 0);
      if (tri->HasUVNodes()) {
        const gp_Pnt2d uv = tri->UVNode(n);
        gp_Pnt p;
        gp_Vec du, dv;
        surface.D1(uv.X(), uv.Y(), p, du, dv);
        normal = du.Crossed(dv);  // the surface's own way, in the face's frame (without its location)
        if (normal.Magnitude() > 1e-12 && face.Orientation() == TopAbs_REVERSED) normal.Reverse();
        if (normal.Magnitude() > 1e-12) normal.Transform(trsf);
      }
      if (normal.Magnitude() < 1e-12) {
        normal = fromTriangles[n];
        if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
        normal.Transform(trsf);
      }
      if (normal.Magnitude() < 1e-12) normal = gp_Vec(0, 0, 1);
      const gp_Dir outward(normal);
      const Key key = keyOf(tri->Node(n).Transformed(trsf));
      node.normals.push_back(outward);
      node.keys.push_back(key);
      if (mine.insert(key).second) sums[{root(i), key}] += gp_Vec(outward);
    }
    nodes[i] = std::move(node);
  }
  int done = 0;
  for (auto& [i, node] : nodes) {
    const TopoDS_Face face = TopoDS::Face(faces(i));
    TopLoc_Location location;
    const Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, location);
    const gp_Trsf back = location.Transformation().Inverted();
    tri->AddNormals();
    for (int n = 1; n <= tri->NbNodes(); ++n) {
      gp_Vec v = sums[{root(i), node.keys[n - 1]}];
      if (v.Magnitude() < 1e-12) v = gp_Vec(node.normals[n - 1]);
      // Stored the surface's own way in the triangulation's frame: the viewer turns reversed faces' round.
      if (face.Orientation() == TopAbs_REVERSED) v.Reverse();
      v.Transform(back);
      tri->SetNormal(n, gp_Dir(v));
    }
    ++done;
  }
  return done;
}

TopoDS_Shape makeDisplayCopy(const TopoDS_Shape& canonical) {
  if (canonical.IsNull()) return canonical;
  BRepBuilderAPI_Copy copier(canonical, Standard_True, Standard_False);
  return copier.Shape();
}

DisplayMesh buildDisplayMesh(const TopoDS_Shape& canonical, const DisplayQuality& quality) {
  DisplayMesh mesh;
  if (canonical.IsNull()) return mesh;

  const TopoDS_Shape shape = makeDisplayCopy(canonical);
  BRepMesh_IncrementalMesh mesher(shape, quality.linearDeflection, Standard_False,
                                  quality.angularDeflection, Standard_True);

  for (TopExp_Explorer it(shape, TopAbs_FACE); it.More(); it.Next()) {
    const TopoDS_Face face = TopoDS::Face(it.Current());
    TopLoc_Location location;
    const Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, location);
    if (tri.IsNull()) continue;
    const gp_Trsf trsf = location.Transformation();
    const bool reversed = face.Orientation() == TopAbs_REVERSED;

    const auto base = static_cast<std::uint32_t>(mesh.vertexCount());
    std::vector<gp_Vec> accum(tri->NbNodes(), gp_Vec(0, 0, 0));
    for (int i = 1; i <= tri->NbNodes(); ++i) {
      const gp_Pnt p = tri->Node(i).Transformed(trsf);
      mesh.positions.insert(mesh.positions.end(), {static_cast<float>(p.X()),
                                                   static_cast<float>(p.Y()),
                                                   static_cast<float>(p.Z())});
    }
    for (int t = 1; t <= tri->NbTriangles(); ++t) {
      int a, b, c;
      tri->Triangle(t).Get(a, b, c);
      if (reversed) std::swap(b, c);
      const gp_Pnt pa = tri->Node(a).Transformed(trsf);
      const gp_Pnt pb = tri->Node(b).Transformed(trsf);
      const gp_Pnt pc = tri->Node(c).Transformed(trsf);
      const gp_Vec n = gp_Vec(pa, pb).Crossed(gp_Vec(pa, pc));
      accum[a - 1] += n;
      accum[b - 1] += n;
      accum[c - 1] += n;
      mesh.triangles.insert(mesh.triangles.end(),
                            {base + static_cast<std::uint32_t>(a - 1),
                             base + static_cast<std::uint32_t>(b - 1),
                             base + static_cast<std::uint32_t>(c - 1)});
    }
    for (gp_Vec n : accum) {
      if (n.Magnitude() > 1e-12) n.Normalize();
      mesh.normals.insert(mesh.normals.end(), {static_cast<float>(n.X()),
                                               static_cast<float>(n.Y()),
                                               static_cast<float>(n.Z())});
    }
  }

  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(shape, TopAbs_EDGE, edges);
  for (int i = 1; i <= edges.Extent(); ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edges(i));
    if (BRep_Tool::Degenerated(edge)) continue;
    BRepAdaptor_Curve curve(edge);
    GCPnts_TangentialDeflection sampler(curve, quality.angularDeflection,
                                        quality.linearDeflection);
    std::vector<float> polyline;
    for (int k = 1; k <= sampler.NbPoints(); ++k) {
      const gp_Pnt p = sampler.Value(k);
      polyline.insert(polyline.end(), {static_cast<float>(p.X()), static_cast<float>(p.Y()),
                                       static_cast<float>(p.Z())});
    }
    mesh.edgePolylines.push_back(std::move(polyline));
  }
  return mesh;
}

}  // namespace sbr::display
