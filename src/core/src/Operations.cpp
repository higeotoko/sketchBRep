#include "sbr/geom/Operations.h"
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/KernelError.h"

#include <BOPAlgo_ArgumentAnalyzer.hxx>
#include <gp_Cone.hxx>
#include <gp_Cylinder.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <GeomAPI_ProjectPointOnCurve.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepFill.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <ShapeFix_Shell.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <ShapeFix_Face.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

#include <TopoDS_Shell.hxx>

#include <TopoDS_Compound.hxx>

#include <BRepGProp.hxx>

#include <GProp_GProps.hxx>

#include <Precision.hxx>

#include <BRepBuilderAPI_Sewing.hxx>

#include <ShapeAnalysis_FreeBounds.hxx>

#include <cmath>
#include <memory>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepOffsetAPI_MakeOffset.hxx>
#include <BRepBuilderAPI_GTransform.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_MapOfShape.hxx>
#include <Geom_BSplineCurve.hxx>
#include <Geom_BSplineSurface.hxx>
#include <BRepBuilderAPI_NurbsConvert.hxx>
#include <gp_Lin.hxx>
#include <Geom2dConvert.hxx>
#include <Geom2d_BSplineCurve.hxx>
#include <Geom2d_TrimmedCurve.hxx>
#include <Geom2d_Line.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <Geom_Line.hxx>
#include <Geom_Plane.hxx>
#include <BRepLib.hxx>
#include <BRepTools_Modifier.hxx>
#include <BRepTools_GTrsfModification.hxx>
#include <BRepTools.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepGProp_Face.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRep_Tool.hxx>
#include <GeomLib_IsPlanarSurface.hxx>
#include <Geom_Surface.hxx>
#include <BRepFeat_SplitShape.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <TopoDS_Vertex.hxx>
#include <BRepOffset_MakeOffset.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <ShapeFix_Solid.hxx>
#include <GeomAPI_ProjectPointOnSurf.hxx>
#include <TopoDS_Wire.hxx>
#include <BRepAlgoAPI_Splitter.hxx>
#include <TopTools_ListOfShape.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <TopoDS_Edge.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <map>

#include "sbr/geom/Measure.h"
#include "sbr/geom/Progress.h"
#include "sbr/geom/Validation.h"

namespace sbr::geom {

bool isPlanarFace(const TopoDS_Face& face, gp_Pln* planeOut) {
  if (face.IsNull()) return false;
  TopLoc_Location location;
  const Handle(Geom_Surface) surface = BRep_Tool::Surface(face, location);
  if (surface.IsNull()) return false;
  gp_Pln plane;
  try {
    GeomLib_IsPlanarSurface test(surface, tolerance::kLinear);
    if (!test.IsPlanar()) return false;
    plane = test.Plan();
  } catch (const Standard_Failure&) {  // lane fuzz1: a face shrunk to a line has no plane; it stopped every face drawn after it
    return false;
  }
  if (planeOut) {
    // The surface is stored without the face's placement: apply it.
    if (!location.IsIdentity()) plane.Transform(location.Transformation());
    *planeOut = plane;
  }
  return true;
}

std::optional<gp_Dir> planarFaceNormal(const TopoDS_Face& face) {
  if (!isPlanarFace(face)) return std::nullopt;
  // BRepGProp_Face accounts for the face orientation.
  BRepGProp_Face prop(face);
  double u0, u1, v0, v1;
  prop.Bounds(u0, u1, v0, v1);
  gp_Pnt p;
  gp_Vec n;
  prop.Normal(0.5 * (u0 + u1), 0.5 * (v0 + v1), p, n);
  if (n.Magnitude() < 1e-12) return std::nullopt;
  return gp_Dir(n);
}

namespace {

// Pulls a single solid out of a boolean / healing result.
Result<TopoDS_Shape> singleSolid(const TopoDS_Shape& shape) {
  TopoDS_Shape solid;
  int count = 0;
  for (TopExp_Explorer it(shape, TopAbs_SOLID); it.More(); it.Next()) {
    solid = it.Current();
    ++count;
  }
  if (count == 0) return Result<TopoDS_Shape>::failure("Operation produced no solid");
  if (count > 1) return Result<TopoDS_Shape>::failure("Operation would split the solid");
  return solid;
}

Result<TopoDS_Shape> validatedSolid(const TopoDS_Shape& shape, const char* what) {
  const ValidationReport report = validateShape(shape, true, false);
  if (!report.valid) {
    return Result<TopoDS_Shape>::failure(std::string(what) + " produced an invalid solid: " +
                                         report.summary());
  }
  return shape;
}

}  // namespace

Result<TopoDS_Shape> extrudeFace(const TopoDS_Face& face, double distance) {
  if (!std::isfinite(distance) || std::abs(distance) < tolerance::kMinDimension) {
    return Result<TopoDS_Shape>::failure("Extrusion distance must be non-zero");
  }
  const auto normal = planarFaceNormal(face);
  if (!normal) return Result<TopoDS_Shape>::failure("Only planar faces can be extruded");
  try {
    BRepPrimAPI_MakePrism prism(face, gp_Vec(*normal) * distance, Standard_True, Standard_True);
    if (!prism.IsDone()) return Result<TopoDS_Shape>::failure("Extrusion failed");
    TopoDS_Shape solid = prism.Shape();
    if (roughVolume(solid) < 0) solid.Reverse();
    return validatedSolid(solid, "Extrusion");
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Extrusion failed: ") +
                                         sbr::kernelMessage(e));
  }
}

namespace {

// Edges lying on one of the segments (both ends on its line, within it).
void keepEdgesOn(ShapeUpgrade_UnifySameDomain& unify, const TopoDS_Shape& shape,
                 const std::vector<Segment>& lines) {
  if (lines.empty()) return;
  auto onSegment = [](const gp_Pnt& p, const Segment& s) {
    const gp_Vec d(s.first, s.second);
    const double len = d.Magnitude();
    if (len < 1e-9) return false;
    const gp_Vec v(s.first, p);
    const double t = v.Dot(d) / (len * len);
    if (t < -1e-6 || t > 1 + 1e-6) return false;
    return v.Crossed(d).Magnitude() / len < 1e-3;
  };
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
    if (curve.GetType() != GeomAbs_Line) continue;
    const gp_Pnt a = curve.Value(curve.FirstParameter());
    const gp_Pnt b = curve.Value(curve.LastParameter());
    for (const Segment& s : lines) {
      if (onSegment(a, s) && onSegment(b, s)) {
        unify.KeepShape(e.Current());
        break;
      }
    }
  }
}

// Edges lying along one of the curves (ends and middle on it); with
// `betweenCurved`, only those between two curved faces.
void keepEdgesAlong(ShapeUpgrade_UnifySameDomain& unify, const TopoDS_Shape& shape,
                    const std::vector<TopoDS_Edge>& curves, bool betweenCurved = false) {
  if (curves.empty()) return;
  std::vector<Bnd_Box> boxes;
  for (const TopoDS_Edge& c : curves) {
    Bnd_Box box;
    BRepBndLib::Add(c, box);
    box.Enlarge(1e-3);
    boxes.push_back(box);
  }
  auto along = [&](const gp_Pnt& p, std::size_t k) {
    if (boxes[k].IsOut(p)) return false;
    BRepExtrema_DistShapeShape d(BRepBuilderAPI_MakeVertex(p).Vertex(), curves[k]);
    return d.IsDone() && d.Value() < 1e-3;
  };
  TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
  if (betweenCurved) TopExp::MapShapesAndAncestors(shape, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    if (betweenCurved) {
      const int i = edgeFaces.FindIndex(e.Current());
      if (i == 0) continue;
      bool curved = edgeFaces(i).Extent() == 2;
      for (const TopoDS_Shape& f : edgeFaces(i)) curved = curved && isCylinderOrCone(TopoDS::Face(f));
      if (!curved) continue;
    }
    BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
    const double a = curve.FirstParameter(), b = curve.LastParameter();
    const gp_Pnt pa = curve.Value(a), pm = curve.Value(0.5 * (a + b)), pb = curve.Value(b);
    for (std::size_t k = 0; k < curves.size(); ++k) {
      if (along(pm, k) && along(pa, k) && along(pb, k)) {
        unify.KeepShape(e.Current());
        break;
      }
    }
  }
}

// Where lines were drawn into curved faces (`curves`): the outlines of the
// cylinders / cones before a push/pull, kept where curved faces meet after
// it, so a new side face is not joined across a divided surface (joined, a
// part's line can end inside the joined face: invalid, seen with OCCT 8).
void keepCurvedOutlines(ShapeUpgrade_UnifySameDomain& unify, const TopoDS_Shape& combined, const TopoDS_Shape& solid,
                        const std::vector<TopoDS_Edge>& curves) {
  if (curves.empty()) return;
  std::vector<TopoDS_Edge> out;
  TopTools_IndexedMapOfShape outlines;
  for (TopExp_Explorer f(solid, TopAbs_FACE); f.More(); f.Next()) {
    if (!isCylinderOrCone(TopoDS::Face(f.Current()))) continue;
    for (TopExp_Explorer e(f.Current(), TopAbs_EDGE); e.More(); e.Next()) {
      if (!BRep_Tool::Degenerated(TopoDS::Edge(e.Current()))) outlines.Add(e.Current());
    }
  }
  for (int i = 1; i <= outlines.Extent(); ++i) out.push_back(TopoDS::Edge(outlines(i)));
  keepEdgesAlong(unify, combined, out, true);
}

}  // namespace

bool isCylinderOrCone(const TopoDS_Face& face) {
  const GeomAbs_SurfaceType type = BRepAdaptor_Surface(face, Standard_False).GetType();
  return type == GeomAbs_Cylinder || type == GeomAbs_Cone;
}

bool sameSurface(const TopoDS_Face& a, const TopoDS_Face& b) {
  gp_Pln pa, pb;
  if (isPlanarFace(a, &pa)) {
    return isPlanarFace(b, &pb) && pa.Axis().Direction().IsParallel(pb.Axis().Direction(), 1e-6) &&
           pa.Distance(pb.Location()) < 1e-3;
  }
  const BRepAdaptor_Surface sa(a, Standard_False), sb(b, Standard_False);
  if (sa.GetType() != sb.GetType()) return false;
  auto sameAxis = [](const gp_Ax1& x, const gp_Ax1& y) {
    return x.Direction().IsParallel(y.Direction(), 1e-6) && gp_Lin(x).Distance(y.Location()) < 1e-3;
  };
  if (sa.GetType() == GeomAbs_Cylinder) {
    const gp_Cylinder ca = sa.Cylinder(), cb = sb.Cylinder();
    return sameAxis(ca.Axis(), cb.Axis()) && std::abs(ca.Radius() - cb.Radius()) < 1e-3;
  }
  if (sa.GetType() == GeomAbs_Cone) {
    const gp_Cone ca = sa.Cone(), cb = sb.Cone();
    return sameAxis(ca.Axis(), cb.Axis()) && ca.Apex().Distance(cb.Apex()) < 1e-3 &&
           std::abs(std::abs(ca.SemiAngle()) - std::abs(cb.SemiAngle())) < 1e-9;
  }
  return false;
}


namespace {

// Whether p lies on an edge of the face (any kind of face; pointOnFaceBoundary
// is for flat ones).
bool onEdgeOf(const TopoDS_Face& face, const gp_Pnt& p, double tolerance = 1e-3) {
  const TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(p);
  for (TopExp_Explorer e(face, TopAbs_EDGE); e.More(); e.Next()) {
    BRepExtrema_DistShapeShape d(v, e.Current());
    if (d.IsDone() && d.Value() < tolerance) return true;
  }
  return false;
}

}  // namespace

std::vector<TopoDS_Edge> curvePortionsAcross(const TopoDS_Face& face, const TopoDS_Shape& curve) {
  std::vector<TopoDS_Edge> out;
  try {
    // Common keeps only the exact parts on the face: a curve piercing it
    // gives a vertex, a chord inside the surface nothing.
    BRepAlgoAPI_Common common;
    TopTools_ListOfShape arguments, tools;
    arguments.Append(curve);
    tools.Append(face);
    common.SetArguments(arguments);
    common.SetTools(tools);
    common.SetNonDestructive(Standard_True);
    common.Build();
    if (!common.IsDone() || common.HasErrors()) return out;
    for (TopExp_Explorer e(common.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge edge = TopoDS::Edge(e.Current());
      BRepAdaptor_Curve c(edge);
      const gp_Pnt a = c.Value(c.FirstParameter()), b = c.Value(c.LastParameter());
      if (onEdgeOf(face, c.Value(0.5 * (c.FirstParameter() + c.LastParameter())))) continue;  // along an edge
      const bool closed = a.Distance(b) < 1e-6;
      if (!closed && (!onEdgeOf(face, a) || !onEdgeOf(face, b))) continue;  // stops on the face
      out.push_back(edge);
    }
  } catch (const Standard_Failure&) {
    out.clear();
  }
  return out;
}

Result<TopoDS_Shape> imprintEdges(const TopoDS_Shape& shape, const std::vector<TopoDS_Edge>& edges, bool anyFace) {
  using R = Result<TopoDS_Shape>;
  if (edges.empty()) return shape;
  try {
    // Only edges still lying on a cylinder or cone of the shape (a parameter
    // edited since may have moved the faces away): the others are left out,
    // never pressed onto a face.
    std::vector<std::pair<TopoDS_Face, Bnd_Box>> curved;
    for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face f = TopoDS::Face(e.Current());
      if (!anyFace && !isCylinderOrCone(f)) continue;  // lane intersect: any face
      Bnd_Box box;
      BRepBndLib::Add(f, box);
      box.Enlarge(1e-3);
      curved.emplace_back(f, box);
    }
    auto onCurvedFace = [&](const gp_Pnt& p) {
      const TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(p);
      for (const auto& [f, box] : curved) {
        if (box.IsOut(p)) continue;
        BRepExtrema_DistShapeShape d(v, f);
        if (d.IsDone() && d.Value() < 1e-4) return true;
      }
      return false;
    };
    TopTools_ListOfShape arguments, tools;
    arguments.Append(shape);
    for (const TopoDS_Edge& e : edges) {
      BRepAdaptor_Curve c(e);
      const double a = c.FirstParameter(), b = c.LastParameter();
      if (onCurvedFace(c.Value(a)) && onCurvedFace(c.Value(0.5 * (a + b))) && onCurvedFace(c.Value(b))) tools.Append(e);
    }
    if (tools.IsEmpty()) return shape;
    BRepAlgoAPI_Splitter splitter;
    splitter.SetArguments(arguments);
    splitter.SetTools(tools);
    splitter.SetNonDestructive(Standard_True);
    splitter.Build(progressRange());  // a large shape can take a while: Esc stops it
    if (cancelled()) return R::failure(kCancelledMessage);
    if (!splitter.IsDone() || splitter.HasErrors()) return R::failure("The lines could not be drawn into the faces");
    // The argument's kind back (the splitter wraps it in a compound).
    const TopAbs_ShapeEnum kind = shape.ShapeType() == TopAbs_COMPOUND ? TopAbs_SHELL : shape.ShapeType();
    TopoDS_Shape result;
    int found = 0;
    for (TopExp_Explorer e(splitter.Shape(), kind); e.More(); e.Next(), ++found) result = e.Current();
    if (anyFace && kind == TopAbs_FACE && found > 1) {
      // Lane intersect: a loose face divided - its pieces (sharing the new edges) as one open shell.
      BRep_Builder shellBuilder;
      TopoDS_Shell shell;
      shellBuilder.MakeShell(shell);
      for (TopExp_Explorer e(splitter.Shape(), TopAbs_FACE); e.More(); e.Next()) shellBuilder.Add(shell, e.Current());
      shell.Closed(Standard_False);
      result = shell;
      found = 1;
    }
    if (found != 1) return R::failure("Drawing the lines into the faces broke the shape apart");
    int before = 0, after = 0;
    for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) ++before;
    for (TopExp_Explorer e(result, TopAbs_FACE); e.More(); e.Next()) ++after;
    if (after <= before) return shape;  // nothing divided
    // Only the faces made here are checked: the others are the ones before.
    TopTools_IndexedMapOfShape kept;
    TopExp::MapShapes(shape, TopAbs_FACE, kept);
    BRep_Builder builder;
    TopoDS_Compound made;
    builder.MakeCompound(made);
    for (TopExp_Explorer e(result, TopAbs_FACE); e.More(); e.Next()) {
      if (!kept.Contains(e.Current())) builder.Add(made, e.Current());
    }
    if (!BRepCheck_Analyzer(made).IsValid()) return R::failure("Dividing the faces produced invalid geometry");
    return result;
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Dividing the faces failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> mergeFacesAcross(const TopoDS_Shape& shape, const gp_Pnt& point, const gp_Dir& direction) {
  using R = Result<TopoDS_Shape>;
  try {
    TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
    TopExp::MapShapesAndAncestors(shape, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
    int target = 0;
    for (int i = 1; i <= edgeFaces.Extent() && target == 0; ++i) {
      const TopoDS_Edge edge = TopoDS::Edge(edgeFaces.FindKey(i));
      if (BRep_Tool::Degenerated(edge)) continue;
      // The edge through the point, running along `direction` there.
      double first = 0, last = 0;
      const Handle(Geom_Curve) curve = BRep_Tool::Curve(edge, first, last);
      if (curve.IsNull()) continue;
      GeomAPI_ProjectPointOnCurve project(point, curve, first, last);
      if (project.NbPoints() == 0 || project.LowerDistance() > 1e-3) continue;
      const double t = project.LowerDistanceParameter();
      if (t <= first + 1e-9 * (last - first) || t >= last - 1e-9 * (last - first)) continue;
      gp_Pnt p;
      gp_Vec d;
      curve->D1(t, p, d);
      if (d.Magnitude() < 1e-12 || !gp_Dir(d).IsParallel(direction, 1e-6)) continue;
      // Exactly two faces beside it, on one surface.
      const TopTools_ListOfShape& beside = edgeFaces(i);
      if (beside.Extent() != 2 || !sameSurface(TopoDS::Face(beside.First()), TopoDS::Face(beside.Last()))) continue;
      target = i;
    }
    if (target == 0) return shape;
    // Every piece of the border between those two faces goes (a line
    // erased across it before leaves its point dividing the border).
    const TopTools_ListOfShape& pair = edgeFaces(target);
    auto between = [&](int i) {
      const TopTools_ListOfShape& f = edgeFaces(i);
      return f.Extent() == 2 && ((f.First().IsSame(pair.First()) && f.Last().IsSame(pair.Last())) ||
                                 (f.First().IsSame(pair.Last()) && f.Last().IsSame(pair.First())));
    };
    ShapeUpgrade_UnifySameDomain unify(shape, Standard_False, Standard_True, Standard_False);
    for (int i = 1; i <= edgeFaces.Extent(); ++i) {
      if (!between(i)) unify.KeepShape(edgeFaces.FindKey(i));
    }
    unify.Build();
    return unify.Shape();
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Erasing the line failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> pushPullFace(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance,
                                  const std::vector<Segment>& keepLines,
                                  const std::vector<TopoDS_Edge>& keepCurves) {
  if (!std::isfinite(distance) || std::abs(distance) < tolerance::kMinDimension) {
    return Result<TopoDS_Shape>::failure("Push/pull distance must be non-zero");
  }
  auto normalOpt = planarFaceNormal(face);
  if (!normalOpt) return Result<TopoDS_Shape>::failure("Only planar faces can be pushed/pulled");
  gp_Dir normal = *normalOpt;

  try {
    // Make sure the normal points out of the solid even if the input
    // orientation is unusual (e.g. a face taken from a copy).
    BRepGProp_Face prop(face);
    double u0, u1, v0, v1;
    prop.Bounds(u0, u1, v0, v1);
    gp_Pnt mid;
    gp_Vec dummy;
    prop.Normal(0.5 * (u0 + u1), 0.5 * (v0 + v1), mid, dummy);
    BRepClass3d_SolidClassifier classifier(solid, mid.Translated(gp_Vec(normal) * 1e-2),
                                           tolerance::kLinear);
    if (classifier.State() == TopAbs_IN) normal.Reverse();

    TopoDS_Face base = face;
    if (planarFaceNormal(base)->Dot(normal) < 0) base.Reverse();
    BRepPrimAPI_MakePrism prism(base, gp_Vec(normal) * distance, Standard_True, Standard_True);
    if (!prism.IsDone()) return Result<TopoDS_Shape>::failure("Push/pull prism failed");

    TopoDS_Shape combined;
    if (distance > 0) {
      KeptArguments<BRepAlgoAPI_Fuse> fuse(solid, prism.Shape(), progressRange());
      if (cancelled()) return Result<TopoDS_Shape>::failure(kCancelledMessage);
      if (!fuse.IsDone() || fuse.HasErrors()) {
        return Result<TopoDS_Shape>::failure("Push/pull: boolean union failed");
      }
      combined = fuse.Shape();
    } else {
      KeptArguments<BRepAlgoAPI_Cut> cut(solid, prism.Shape(), progressRange());
      if (cancelled()) return Result<TopoDS_Shape>::failure(kCancelledMessage);
      if (!cut.IsDone() || cut.HasErrors()) {
        return Result<TopoDS_Shape>::failure("Push/pull: boolean subtraction failed");
      }
      combined = cut.Shape();
    }

    ShapeUpgrade_UnifySameDomain unify(combined, Standard_True, Standard_True, Standard_False);
    keepEdgesOn(unify, combined, keepLines);
    keepEdgesAlong(unify, combined, keepCurves);
    keepCurvedOutlines(unify, combined, solid, keepCurves);
    unify.Build();
    const auto extracted = singleSolid(unify.Shape());
    if (!extracted) return extracted;
    return validatedSolid(extracted.value(), "Push/pull");
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Push/pull failed: ") +
                                         sbr::kernelMessage(e));
  }
}

Result<TopoDS_Face> offsetFace(const TopoDS_Face& face, double distance) {
  if (!std::isfinite(distance) || std::abs(distance) < tolerance::kMinDimension) {
    return Result<TopoDS_Face>::failure("Offset distance must be non-zero");
  }
  gp_Pln plane;
  const auto normal = planarFaceNormal(face);
  if (!normal || !isPlanarFace(face, &plane)) {
    return Result<TopoDS_Face>::failure("Only planar faces can be offset");
  }
  int wires = 0;
  for (TopExp_Explorer it(face, TopAbs_WIRE); it.More(); it.Next()) ++wires;
  if (wires != 1) return Result<TopoDS_Face>::failure("Faces with holes cannot be offset yet");

  try {
    // Work on a forward copy so that "outwards" is independent of orientation.
    TopoDS_Face forward = TopoDS::Face(workingCopy(face));
    forward.Orientation(TopAbs_FORWARD);
    BRepOffsetAPI_MakeOffset offset(forward, GeomAbs_Intersection);
    offset.Perform(distance);
    if (!offset.IsDone()) return Result<TopoDS_Face>::failure("Offset failed");

    std::vector<TopoDS_Wire> result;
    for (TopExp_Explorer it(offset.Shape(), TopAbs_WIRE); it.More(); it.Next()) {
      result.push_back(TopoDS::Wire(it.Current()));
    }
    if (result.size() != 1) {
      return Result<TopoDS_Face>::failure(result.empty() ? "Offset collapses the outline"
                                                         : "Offset splits the outline");
    }
    BRepBuilderAPI_MakeFace makeFace(plane, result.front(), Standard_True);
    if (!makeFace.IsDone()) return Result<TopoDS_Face>::failure("Offset face construction failed");
    TopoDS_Face out = makeFace.Face();
    // MakeFace may treat a clockwise wire as a hole; fix the orientation.
    BRepCheck_Analyzer check(out);
    if (!check.IsValid() || area(out) <= 0) {
      result.front().Reverse();
      out = BRepBuilderAPI_MakeFace(plane, result.front(), Standard_True).Face();
    }
    const auto n = planarFaceNormal(out);
    if (n && n->Dot(*normal) < 0) out.Reverse();
    if (!BRepCheck_Analyzer(out).IsValid() || area(out) < tolerance::kMinDimension) {
      return Result<TopoDS_Face>::failure("Offset produced an invalid face");
    }
    return out;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Face>::failure(std::string("Offset failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> booleanCombine(BooleanOp op, const std::vector<TopoDS_Shape>& shapes) {
  if (shapes.size() < 2) return Result<TopoDS_Shape>::failure("A Boolean needs at least two solids");
  for (const TopoDS_Shape& s : shapes) {
    if (s.IsNull() || !TopExp_Explorer(s, TopAbs_SOLID).More()) {
      return Result<TopoDS_Shape>::failure("Boolean operands must be solids");
    }
  }
  try {
    // Inputs are never modified (they may be shapes the document holds).
    // A union or a subtraction takes all its tools in one operation (one
    // tool at a time redid the whole growing solid for each: 200 openings
    // in a wall took most of a minute); a common is the common of each.
    auto run = [&](std::unique_ptr<BRepAlgoAPI_BooleanOperation> algo, const TopoDS_Shape& argument,
                   std::size_t firstTool, std::size_t lastTool) -> Result<TopoDS_Shape> {
      TopTools_ListOfShape arguments, tools;
      arguments.Append(argument);
      for (std::size_t i = firstTool; i < lastTool; ++i) tools.Append(shapes[i]);
      algo->SetArguments(arguments);
      algo->SetTools(tools);
      algo->SetNonDestructive(Standard_True);
      algo->Build(progressRange());
      if (cancelled()) return Result<TopoDS_Shape>::failure(kCancelledMessage);
      if (!algo->IsDone() || algo->HasErrors()) return Result<TopoDS_Shape>::failure("Boolean operation failed");
      return algo->Shape();
    };
    TopoDS_Shape current = shapes.front();
    if (op == BooleanOp::Intersect) {
      for (std::size_t i = 1; i < shapes.size(); ++i) {
        auto next = run(std::make_unique<BRepAlgoAPI_Common>(), current, i, i + 1);
        if (!next) return next;
        current = next.value();
      }
    } else {
      auto all = run(op == BooleanOp::Union ? std::unique_ptr<BRepAlgoAPI_BooleanOperation>(new BRepAlgoAPI_Fuse())
                                            : std::unique_ptr<BRepAlgoAPI_BooleanOperation>(new BRepAlgoAPI_Cut()),
                     current, 1, shapes.size());
      if (!all) return all;
      current = all.value();
    }
    ShapeUpgrade_UnifySameDomain unify(current, Standard_True, Standard_True, Standard_False);
    unify.Build();
    TopoDS_Shape result = unify.Shape();
    if (!TopExp_Explorer(result, TopAbs_SOLID).More()) {
      return Result<TopoDS_Shape>::failure("Boolean result is empty");
    }
    // A single solid is returned bare so that push/pull keeps working on it.
    const auto single = singleSolid(result);
    if (single) result = single.value();
    const ValidationReport report = validateShape(result, false);
    if (!report.valid || report.volume <= 0) {
      return Result<TopoDS_Shape>::failure("Boolean produced an invalid shape: " + report.summary());
    }
    return result;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Boolean failed: ") + sbr::kernelMessage(e));
  }
}

bool pointOnFace(const TopoDS_Face& face, const gp_Pnt& p, double tolerance) {
  gp_Pln plane;
  if (!isPlanarFace(face, &plane) || plane.Distance(p) > tolerance) return false;
  BRepClass_FaceClassifier classifier(face, p, tolerance);
  return classifier.State() == TopAbs_IN || classifier.State() == TopAbs_ON;
}

bool pointOnFaceBoundary(const TopoDS_Face& face, const gp_Pnt& p, double tolerance) {
  if (!pointOnFace(face, p, tolerance)) return false;
  const TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(p);
  for (TopExp_Explorer e(face, TopAbs_EDGE); e.More(); e.Next()) {
    BRepExtrema_DistShapeShape dist(v, e.Current());
    if (dist.IsDone() && dist.Value() <= tolerance) return true;
  }
  return false;
}

namespace {

Result<TopoDS_Wire> splitWire(const TopoDS_Face& face, const std::vector<gp_Pnt>& polyline) {
  if (polyline.size() < 2) return Result<TopoDS_Wire>::failure("Split needs a line");
  for (const gp_Pnt& p : polyline) {
    if (!pointOnFace(face, p)) return Result<TopoDS_Wire>::failure("The line leaves the face");
  }
  if (!pointOnFaceBoundary(face, polyline.front()) || !pointOnFaceBoundary(face, polyline.back())) {
    return Result<TopoDS_Wire>::failure("The line must run from edge to edge of the face");
  }
  BRepBuilderAPI_MakeWire wire;
  for (std::size_t i = 1; i < polyline.size(); ++i) {
    if (polyline[i - 1].Distance(polyline[i]) < tolerance::kMinDimension) continue;
    wire.Add(BRepBuilderAPI_MakeEdge(polyline[i - 1], polyline[i]).Edge());
  }
  if (!wire.IsDone()) return Result<TopoDS_Wire>::failure("Invalid split line");
  return wire.Wire();
}

}  // namespace

Result<TopoDS_Shape> splitFaceWithCurve(const TopoDS_Shape& shape, const TopoDS_Face& face,
                                      const TopoDS_Shape& curve) {
  using R=Result<TopoDS_Shape>;
  if (!isPlanarFace(face)) return R::failure("Only planar faces can be split");
  try {
    // Common keeps only exact portions on the face. A curve merely piercing
    // the plane gives vertices, never an edge; no projection or extension.
    BRepAlgoAPI_Common common;
    TopTools_ListOfShape arguments,tools;arguments.Append(curve);tools.Append(face);
    common.SetArguments(arguments);common.SetTools(tools);common.SetNonDestructive(Standard_True);common.Build();
    if (!common.IsDone() || common.HasErrors()) return R::failure("Curve does not lie on the face");
    BRepFeat_SplitShape split(shape);
    bool added=false;
    for (TopExp_Explorer e(common.Shape(),TopAbs_EDGE);e.More();e.Next()) {
      const auto edge=TopoDS::Edge(e.Current());
      BRepAdaptor_Curve c(edge);
      const auto a=c.Value(c.FirstParameter()), b=c.Value(c.LastParameter());
      const auto mid=c.Value((c.FirstParameter()+c.LastParameter())/2);
      if (pointOnFaceBoundary(face,mid)) continue;
      if (a.Distance(b)>1e-6 && (!pointOnFaceBoundary(face,a) || !pointOnFaceBoundary(face,b))) continue;
      split.Add(edge,face);added=true;
    }
    if (!added) return R::failure("The curve does not divide the face");
    split.Build();
    if (!split.IsDone()) return R::failure("The face could not be split");
    const auto result=split.Shape();int before=0,after=0;
    for(TopExp_Explorer e(shape,TopAbs_FACE);e.More();e.Next())++before;
    for(TopExp_Explorer e(result,TopAbs_FACE);e.More();e.Next())++after;
    if(after<=before)return R::failure("The curve does not divide the face");
    if(!BRepCheck_Analyzer(result).IsValid())return R::failure("Split produced invalid geometry");
    return result;
  } catch(const Standard_Failure& e){return R::failure(std::string("Split failed: ")+sbr::kernelMessage(e));}
}

Result<std::vector<TopoDS_Face>> splitPlanarFaceWithCurve(const TopoDS_Face& face,
                                                        const TopoDS_Shape& curve) {
  auto result=splitFaceWithCurve(face,face,curve);
  if(!result)return Result<std::vector<TopoDS_Face>>::failure(result.error());
  std::vector<TopoDS_Face> parts;
  for(TopExp_Explorer e(*result,TopAbs_FACE);e.More();e.Next())parts.push_back(TopoDS::Face(e.Current()));
  return parts;
}

Result<std::vector<TopoDS_Face>> splitPlanarFace(const TopoDS_Face& face, const std::vector<gp_Pnt>& polyline) {
  if (!isPlanarFace(face)) return Result<std::vector<TopoDS_Face>>::failure("Only planar faces can be split");
  auto wire = splitWire(face, polyline);
  if (!wire) return Result<std::vector<TopoDS_Face>>::failure(wire.error());
  try {
    BRepFeat_SplitShape split(face);
    split.Add(wire.value(), face);
    split.Build();
    if (!split.IsDone()) return Result<std::vector<TopoDS_Face>>::failure("The face could not be split");
    std::vector<TopoDS_Face> parts;
    for (TopExp_Explorer e(split.Shape(), TopAbs_FACE); e.More(); e.Next()) {
      TopoDS_Face part = TopoDS::Face(e.Current());
      if (BRepCheck_Analyzer(part).IsValid()) parts.push_back(part);
    }
    if (parts.size() < 2) return Result<std::vector<TopoDS_Face>>::failure("The line does not divide the face");
    return parts;
  } catch (const Standard_Failure& e) {
    return Result<std::vector<TopoDS_Face>>::failure(std::string("Split failed: ") + sbr::kernelMessage(e));
  }
}

Result<std::vector<TopoDS_Face>> splitPlanarFaceExtended(const TopoDS_Face& face,
                                                         const std::vector<gp_Pnt>& polyline) {
  if (polyline.size() < 2) return Result<std::vector<TopoDS_Face>>::failure("Split needs a line");
  const Bnd_Box box = exactBounds(face);
  const double reach = 2.0 * std::sqrt(box.SquareExtent()) + 1.0;
  std::vector<gp_Pnt> line = polyline;
  const gp_Vec first(line[1], line[0]);
  const gp_Vec last(line[line.size() - 2], line.back());
  if (first.Magnitude() < 1e-9 || last.Magnitude() < 1e-9) {
    return Result<std::vector<TopoDS_Face>>::failure("Invalid split line");
  }
  line.front().Translate(first.Normalized() * reach);
  line.back().Translate(last.Normalized() * reach);
  try {
    TopTools_ListOfShape arguments, tools;
    arguments.Append(face);
    for (std::size_t i = 1; i < line.size(); ++i) tools.Append(BRepBuilderAPI_MakeEdge(line[i - 1], line[i]).Edge());
    BRepAlgoAPI_Splitter splitter;
    splitter.SetArguments(arguments);
    splitter.SetTools(tools);
    splitter.SetNonDestructive(Standard_True);  // lane fuzz1
    splitter.Build();
    if (!splitter.IsDone()) return Result<std::vector<TopoDS_Face>>::failure("The face could not be split");
    std::vector<TopoDS_Face> parts;
    for (TopExp_Explorer e(splitter.Shape(), TopAbs_FACE); e.More(); e.Next()) parts.push_back(TopoDS::Face(e.Current()));
    if (parts.size() < 2) return Result<std::vector<TopoDS_Face>>::failure("The line does not divide the face");
    return parts;
  } catch (const Standard_Failure& e) {
    return Result<std::vector<TopoDS_Face>>::failure(std::string("Split failed: ") + sbr::kernelMessage(e));
  }
}

gp_GTrsf stretchTransform(const gp_Pnt& center, const gp_Dir& xDir, const gp_Dir& yDir, double fx, double fy,
                          double fz) {
  const gp_Dir zDir = xDir.Crossed(yDir);
  const gp_Dir y = zDir.Crossed(xDir);  // made exactly perpendicular
  // M = R diag(f) R^T with R's columns the frame's axes.
  const gp_Mat r(xDir.XYZ(), y.XYZ(), zDir.XYZ());
  gp_Mat d;
  d.SetDiagonal(fx, fy, fz);
  const gp_Mat m = r * d * r.Transposed();
  gp_GTrsf t;
  t.SetVectorialPart(m);
  t.SetTranslationPart(center.XYZ() - m * center.XYZ());
  return t;
}

namespace {

// OCCT's general transform works on NURBS only: the shape is converted to
// NURBS first, transformed, and what an affine map keeps flat or straight
// comes back as an exact plane / line (flat faces stay flat for push/pull,
// snapping and reshaping); the rest (circles -> ellipses, cylinders,
// splines) stays exact NURBS. Lines on curved faces stay NURBS too, so that
// their parameters keep matching those faces' curves.
class StretchModification : public BRepTools_GTrsfModification {
 public:
  StretchModification(const gp_GTrsf& g, const TopoDS_Shape& nurbs) : BRepTools_GTrsfModification(g), g_(g) {
    TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
    TopExp::MapShapesAndAncestors(nurbs, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
    for (int i = 1; i <= edgeFaces.Extent(); ++i) {
      for (const TopoDS_Shape& f : edgeFaces(i)) {
        if (!planeFrame(TopoDS::Face(f))) onCurved_.Add(edgeFaces.FindKey(i));
      }
    }
  }

  Standard_Boolean NewSurface(const TopoDS_Face& F, Handle(Geom_Surface)& S, TopLoc_Location& L, Standard_Real& Tol,
                              Standard_Boolean& RevWires, Standard_Boolean& RevFace) override {
    const auto frame = planeFrame(F);
    if (!frame) return BRepTools_GTrsfModification::NewSurface(F, S, L, Tol, RevWires, RevFace);
    S = new Geom_Plane(mapped(*frame));
    L = TopLoc_Location();
    Tol = BRep_Tool::Tolerance(F);
    RevWires = Standard_False;
    RevFace = Standard_False;
    return Standard_True;
  }

  Standard_Boolean NewCurve(const TopoDS_Edge& E, Handle(Geom_Curve)& C, TopLoc_Location& L,
                            Standard_Real& Tol) override {
    const auto line = lineOf(E);
    if (!line) return BRepTools_GTrsfModification::NewCurve(E, C, L, Tol);
    gp_XYZ origin = line->first.XYZ();
    g_.Transforms(origin);
    C = new Geom_Line(gp_Pnt(origin), gp_Dir(g_.VectorialPart() * line->second));
    L = TopLoc_Location();
    Tol = BRep_Tool::Tolerance(E);
    return Standard_True;
  }

  Standard_Boolean NewParameter(const TopoDS_Vertex& V, const TopoDS_Edge& E, Standard_Real& P,
                                Standard_Real& Tol) override {
    const auto line = lineOf(E);
    if (!line) return BRepTools_GTrsfModification::NewParameter(V, E, P, Tol);
    // p(t) = a + t d becomes G(a) + t M d: unit speed again on the new line.
    P = BRep_Tool::Parameter(V, E) * (g_.VectorialPart() * line->second).Modulus();
    Tol = BRep_Tool::Tolerance(V);
    return Standard_True;
  }

  Standard_Boolean NewCurve2d(const TopoDS_Edge& E, const TopoDS_Face& F, const TopoDS_Edge& NewE,
                              const TopoDS_Face& NewF, Handle(Geom2d_Curve)& C, Standard_Real& Tol) override {
    const auto frame = planeFrame(F);
    if (!frame) return BRepTools_GTrsfModification::NewCurve2d(E, F, NewE, NewF, C, Tol);
    const gp_Ax3 to = mapped(*frame);
    // Plane coordinates map linearly: (u, v) -> A (u, v).
    const gp_Mat& m = g_.VectorialPart();
    const gp_XYZ mx = m * frame->xu, my = m * frame->yv;
    const gp_XYZ X = to.XDirection().XYZ(), Y = to.YDirection().XYZ();
    const double a11 = mx.Dot(X), a12 = my.Dot(X), a21 = mx.Dot(Y), a22 = my.Dot(Y);
    auto map = [&](const gp_XY& uv) { return gp_XY(a11 * uv.X() + a12 * uv.Y(), a21 * uv.X() + a22 * uv.Y()); };
    double f = 0, l = 0;
    const Handle(Geom2d_Curve) old = BRep_Tool::CurveOnSurface(E, F, f, l);
    if (old.IsNull()) return Standard_False;
    Handle(Geom2d_BSplineCurve) spline = Handle(Geom2d_BSplineCurve)::DownCast(old);
    if (spline.IsNull()) spline = Geom2dConvert::CurveToBSplineCurve(old);
    if (lineOf(E) && spline->Degree() == 1 && spline->NbPoles() == 2) {
      // The edge became a line (unit speed): so does its pcurve.
      const double k0 = spline->Knot(1), k1 = spline->Knot(spline->NbKnots());
      const gp_XY d = (spline->Pole(2).XY() - spline->Pole(1).XY()) / (k1 - k0);
      const gp_XY a = spline->Pole(1).XY() - k0 * d;
      C = new Geom2d_Line(gp_Pnt2d(map(a)), gp_Dir2d(map(d)));
    } else {
      spline = Handle(Geom2d_BSplineCurve)::DownCast(spline->Copy());
      for (int i = 1; i <= spline->NbPoles(); ++i) spline->SetPole(i, gp_Pnt2d(map(spline->Pole(i).XY())));
      C = spline;
    }
    Tol = BRep_Tool::Tolerance(E);
    return Standard_True;
  }

 private:
  // A flat face's surface as o + u xu + v yv (NURBS planes are bilinear).
  struct Frame {
    gp_XYZ o, xu, yv;
  };
  static std::optional<Frame> planeFrame(const TopoDS_Face& F) {
    TopLoc_Location loc;
    const Handle(Geom_Surface) s = BRep_Tool::Surface(F, loc);
    if (s.IsNull()) return std::nullopt;
    const Handle(Geom_BSplineSurface) b = Handle(Geom_BSplineSurface)::DownCast(s);
    if (b.IsNull() || b->UDegree() != 1 || b->VDegree() != 1 || b->NbUPoles() != 2 || b->NbVPoles() != 2 ||
        b->IsURational() || b->IsVRational()) {
      return std::nullopt;
    }
    if (!GeomLib_IsPlanarSurface(b, 1e-9).IsPlanar()) return std::nullopt;
    double u0, u1, v0, v1;
    b->Bounds(u0, u1, v0, v1);
    gp_Pnt p;
    gp_Vec du, dv;
    b->D1(u0, v0, p, du, dv);
    if (!loc.IsIdentity()) {
      p.Transform(loc.Transformation());
      du.Transform(loc.Transformation());
      dv.Transform(loc.Transformation());
    }
    return Frame{p.XYZ() - u0 * du.XYZ() - v0 * dv.XYZ(), du.XYZ(), dv.XYZ()};
  }

  gp_Ax3 mapped(const Frame& f) const {
    gp_XYZ o = f.o;
    g_.Transforms(o);
    const gp_Mat& m = g_.VectorialPart();
    const gp_XYZ x = m * f.xu, y = m * f.yv;
    return gp_Ax3(gp_Pnt(o), gp_Dir(x.Crossed(y)), gp_Dir(x));
  }

  // A straight edge on flat faces only: p(t) = a + t d.
  std::optional<std::pair<gp_Pnt, gp_XYZ>> lineOf(const TopoDS_Edge& E) const {
    if (BRep_Tool::Degenerated(E) || onCurved_.Contains(E)) return std::nullopt;
    TopLoc_Location loc;
    double f = 0, l = 0;
    const Handle(Geom_BSplineCurve) b = Handle(Geom_BSplineCurve)::DownCast(BRep_Tool::Curve(E, loc, f, l));
    if (b.IsNull() || b->Degree() != 1 || b->NbPoles() != 2 || b->IsRational()) return std::nullopt;
    const double k0 = b->Knot(1), k1 = b->Knot(b->NbKnots());
    gp_Pnt p0 = b->Pole(1), p1 = b->Pole(2);
    if (!loc.IsIdentity()) {
      p0.Transform(loc.Transformation());
      p1.Transform(loc.Transformation());
    }
    const gp_XYZ d = (p1.XYZ() - p0.XYZ()) / (k1 - k0);
    return std::make_pair(gp_Pnt(p0.XYZ() - k0 * d), d);
  }

  gp_GTrsf g_;
  TopTools_MapOfShape onCurved_;
};

}  // namespace

Result<TopoDS_Shape> stretchShape(const TopoDS_Shape& shape, const gp_GTrsf& transform) {
  try {
    BRepBuilderAPI_NurbsConvert nurbs(shape, Standard_True);
    if (!nurbs.IsDone()) return Result<TopoDS_Shape>::failure("The shape could not be stretched");
    const TopoDS_Shape converted = nurbs.Shape();
    Handle(StretchModification) modification = new StretchModification(transform, converted);
    BRepTools_Modifier modifier(converted, modification);
    if (!modifier.IsDone()) return Result<TopoDS_Shape>::failure("The shape could not be stretched");
    TopoDS_Shape result = modifier.ModifiedShape(converted);
    BRepLib::SameParameter(result, 1e-6, Standard_True);
    return result;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Stretch failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> imprintOffset(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance) {
  if (!(distance < 0.0)) {
    return Result<TopoDS_Shape>::failure("On a face of a solid the offset goes inwards (outwards it would leave the face)");
  }
  auto inner = offsetFace(face, distance);
  if (!inner) return Result<TopoDS_Shape>::failure(inner.error());
  try {
    const TopoDS_Wire loop = BRepTools::OuterWire(inner.value());
    BRepFeat_SplitShape split(solid);
    split.Add(loop, face);
    split.Build();
    if (!split.IsDone()) return Result<TopoDS_Shape>::failure("The offset could not be drawn on the face");
    const TopoDS_Shape result = split.Shape();
    int before = 0, after = 0;
    for (TopExp_Explorer e(solid, TopAbs_FACE); e.More(); e.Next()) ++before;
    for (TopExp_Explorer e(result, TopAbs_FACE); e.More(); e.Next()) ++after;
    if (after != before + 1) return Result<TopoDS_Shape>::failure("The offset does not divide the face");
    const ValidationReport report = validateShape(result, true);
    if (!report.valid) return Result<TopoDS_Shape>::failure("The offset made an invalid solid");
    return result;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Offset failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> splitFace(const TopoDS_Shape& solid, const TopoDS_Face& face,
                               const std::vector<gp_Pnt>& polyline) {
  auto wire = splitWire(face, polyline);
  if (!wire) return Result<TopoDS_Shape>::failure(wire.error());
  try {
    BRepFeat_SplitShape split(solid);
    split.Add(wire.value(), face);
    split.Build();
    if (!split.IsDone()) return Result<TopoDS_Shape>::failure("The face could not be split");
    const TopoDS_Shape result = split.Shape();
    int before = 0, after = 0;
    for (TopExp_Explorer e(solid, TopAbs_FACE); e.More(); e.Next()) ++before;
    for (TopExp_Explorer e(result, TopAbs_FACE); e.More(); e.Next()) ++after;
    if (after <= before) return Result<TopoDS_Shape>::failure("The line does not divide the face");
    const ValidationReport report = validateShape(result, true);
    if (!report.valid) return Result<TopoDS_Shape>::failure("Split produced an invalid solid");
    return result;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Split failed: ") + sbr::kernelMessage(e));
  }
}

std::optional<gp_Dir> faceNormalAt(const TopoDS_Face& face, const gp_Pnt& p) {
  try {
    const Handle(Geom_Surface) surface = BRep_Tool::Surface(face);
    if (surface.IsNull()) return std::nullopt;
    GeomAPI_ProjectPointOnSurf project(p, surface);
    if (project.NbPoints() < 1) return std::nullopt;
    double u = 0, v = 0;
    project.LowerDistanceParameters(u, v);
    BRepGProp_Face prop(face);  // takes the face orientation into account
    gp_Pnt at;
    gp_Vec n;
    prop.Normal(u, v, at, n);
    if (n.Magnitude() < 1e-12) return std::nullopt;
    return gp_Dir(n);
  } catch (const Standard_Failure&) {
    return std::nullopt;
  }
}

namespace {
Result<TopoDS_Shape> offsetSolidFaceDirect(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance) {
  if (std::abs(distance) < tolerance::kMinDimension) return Result<TopoDS_Shape>::failure("Distance must be non-zero");
  try {
    BRepOffset_MakeOffset maker;
    maker.Initialize(solid, 0.0, 1e-4, BRepOffset_Skin, Standard_False, Standard_False, GeomAbs_Intersection,
                     Standard_False);
    maker.SetOffsetOnFace(face, distance);
    maker.MakeOffsetShape(progressRange());
    if (cancelled()) return Result<TopoDS_Shape>::failure(kCancelledMessage);
    if (!maker.IsDone()) return Result<TopoDS_Shape>::failure("The face could not be moved");
    TopoDS_Shape result = maker.Shape();
    // "Done" with nothing made happens on freeform faces: refused, not
    // looked into (that crashed the program).
    if (result.IsNull()) return Result<TopoDS_Shape>::failure("This curved face cannot be moved this way");
    if (result.ShapeType() == TopAbs_SHELL) {
      BRepBuilderAPI_MakeSolid makeSolid(TopoDS::Shell(result));
      if (!makeSolid.IsDone()) return Result<TopoDS_Shape>::failure("The result is not closed");
      result = makeSolid.Solid();
      ShapeFix_Solid fix(TopoDS::Solid(result));
      fix.Perform();
      result = fix.Solid();
    } else if (result.ShapeType() == TopAbs_COMPOUND) {
      TopExp_Explorer only(result, TopAbs_SOLID);
      if (!only.More()) return Result<TopoDS_Shape>::failure("The result is not a solid");
      result = only.Current();
    }
    const ValidationReport report = validateShape(result, true);
    if (!report.valid) return Result<TopoDS_Shape>::failure("Moving the face gives an invalid solid");
    return result;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Shape>::failure(std::string("Offset failed: ") + sbr::kernelMessage(e));
  }
}
}  // namespace

Result<TopoDS_Shape> offsetSolidFace(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance) {
  auto direct = offsetSolidFaceDirect(solid, face, distance);
  if (direct || direct.error() == kCancelledMessage) return direct;
  // The neighbours could not follow (e.g. a cone of a loft): the layer
  // between the face and its offset added or taken away instead.
  auto layered = pushPullCurvedPart(solid, face, distance, {}, {});
  return layered ? layered : direct;
}

Result<TopoDS_Shape> pushPullCurvedPart(const TopoDS_Shape& solid, const TopoDS_Face& face, double distance,
                                        const std::vector<Segment>& keepLines,
                                        const std::vector<TopoDS_Edge>& keepCurves) {
  using R = Result<TopoDS_Shape>;
  if (!std::isfinite(distance) || std::abs(distance) < tolerance::kMinDimension) {
    return R::failure("Push/pull distance must be non-zero");
  }
  try {
    // The layer between the face and its offset (outwards: added, inwards:
    // taken away), the face as it lies in the solid facing out.
    BRepOffset_MakeOffset thick;
    thick.Initialize(face, distance, 1e-4, BRepOffset_Skin, Standard_False, Standard_False, GeomAbs_Intersection,
                     Standard_True);
    thick.MakeOffsetShape(progressRange());
    if (cancelled()) return R::failure(kCancelledMessage);
    if (!thick.IsDone() || thick.Shape().IsNull()) return R::failure("The face could not be moved");
    TopExp_Explorer layerSolid(thick.Shape(), TopAbs_SOLID);
    if (!layerSolid.More()) return R::failure("The face could not be moved");
    const TopoDS_Shape layer = layerSolid.Current();
    TopoDS_Shape combined;
    if (distance > 0) {
      KeptArguments<BRepAlgoAPI_Fuse> fuse(solid, layer, progressRange());
      if (cancelled()) return R::failure(kCancelledMessage);
      if (!fuse.IsDone() || fuse.HasErrors()) return R::failure("Push/pull: boolean union failed");
      combined = fuse.Shape();
    } else {
      KeptArguments<BRepAlgoAPI_Cut> cut(solid, layer, progressRange());
      if (cancelled()) return R::failure(kCancelledMessage);
      if (!cut.IsDone() || cut.HasErrors()) return R::failure("Push/pull: boolean subtraction failed");
      combined = cut.Shape();
    }
    ShapeUpgrade_UnifySameDomain unify(combined, Standard_True, Standard_True, Standard_False);
    keepEdgesOn(unify, combined, keepLines);
    keepEdgesAlong(unify, combined, keepCurves);
    keepCurvedOutlines(unify, combined, solid, keepCurves);
    unify.Build();
    const auto extracted = singleSolid(unify.Shape());
    if (!extracted) return extracted;
    return validatedSolid(extracted.value(), "Push/pull");
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Push/pull failed: ") + sbr::kernelMessage(e));
  }
}

bool faceInsideFace(const TopoDS_Face& inner, const TopoDS_Face& outer) {
  gp_Pln a, b;
  if (!isPlanarFace(inner, &a) || !isPlanarFace(outer, &b)) return false;
  if (!a.Axis().Direction().IsParallel(b.Axis().Direction(), 1e-9) || b.Distance(a.Location()) > 1e-3) {
    return false;
  }
  // Every vertex and edge midpoint strictly inside (not touching the boundary).
  for (TopExp_Explorer e(inner, TopAbs_EDGE); e.More(); e.Next()) {
    BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
    for (double t : {0.0, 0.25, 0.5, 0.75, 1.0}) {
      const gp_Pnt p = curve.Value(curve.FirstParameter() + t * (curve.LastParameter() - curve.FirstParameter()));
      BRepClass_FaceClassifier classifier(outer, p, 1e-4);
      if (classifier.State() != TopAbs_IN || pointOnFaceBoundary(outer, p)) return false;
    }
  }
  return true;
}

Result<TopoDS_Face> cutHole(const TopoDS_Face& face, const TopoDS_Face& hole) {
  try {
    KeptArguments<BRepAlgoAPI_Cut> cut(face, hole);
    if (!cut.IsDone()) return Result<TopoDS_Face>::failure("The hole could not be cut");
    TopExp_Explorer only(cut.Shape(), TopAbs_FACE);
    if (!only.More()) return Result<TopoDS_Face>::failure("The hole removes the whole face");
    TopoDS_Face result = TopoDS::Face(only.Current());
    only.Next();
    if (only.More()) return Result<TopoDS_Face>::failure("The hole splits the face");
    if (!BRepCheck_Analyzer(result).IsValid()) return Result<TopoDS_Face>::failure("Invalid face with hole");
    // Keep the profile's orientation.
    const auto n0 = planarFaceNormal(face);
    const auto n1 = planarFaceNormal(result);
    if (n0 && n1 && n0->Dot(*n1) < 0) result.Reverse();
    return result;
  } catch (const Standard_Failure& e) {
    return Result<TopoDS_Face>::failure(std::string("Hole failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> capHoles(const TopoDS_Shape& given) {
  const TopoDS_Shape shell = workingCopy(given);
  using R = Result<TopoDS_Shape>;
  ShapeAnalysis_FreeBounds bounds(shell, Precision::Confusion() * 10, Standard_False, Standard_False);
  const TopoDS_Compound wires = bounds.GetClosedWires();
  BRepBuilderAPI_Sewing sewing(1e-6);
  for (TopExp_Explorer f(shell, TopAbs_FACE); f.More(); f.Next()) sewing.Add(f.Current());
  int holes = 0;
  for (TopExp_Explorer w(wires, TopAbs_WIRE); w.More(); w.Next()) {
    BRepBuilderAPI_MakeFace cap(TopoDS::Wire(w.Current()), Standard_True);
    if (!cap.IsDone()) return R::failure("A hole is not flat; it cannot be filled with one face");
    sewing.Add(cap.Face());
    ++holes;
  }
  if (holes == 0) return R::failure("There are no holes to fill");
  sewing.Perform();
  const TopoDS_Shape sewn = sewing.SewedShape();
  for (TopExp_Explorer s(sewn, TopAbs_SHELL); s.More(); s.Next()) {
    const TopoDS_Shell closed = TopoDS::Shell(s.Current());
    if (!BRep_Tool::IsClosed(closed)) continue;
    BRepBuilderAPI_MakeSolid make(closed);
    if (!make.IsDone()) continue;
    ShapeFix_Solid fix(make.Solid());
    fix.Perform();
    TopoDS_Shape solid = fix.Solid();
    // Outward: a negative volume means the shell came out inside out.
    GProp_GProps props;
    BRepGProp::VolumeProperties(solid, props);
    if (props.Mass() < 0) solid.Reverse();
    return solid;
  }
  return sewn;  // still open somewhere
}

namespace {

// The pieces' faces sewn (non-manifold: three faces on an edge stay visible
// as such); `faces` counts them.
TopoDS_Shape sewPieces(const std::vector<TopoDS_Shape>& pieces, double tolerance, int& faces) {
  BRepBuilderAPI_Sewing sewing(tolerance);
  sewing.SetNonManifoldMode(Standard_True);
  faces = 0;
  for (const TopoDS_Shape& piece : pieces) {
    for (TopExp_Explorer f(piece, TopAbs_FACE); f.More(); f.Next(), ++faces) sewing.Add(f.Current());
  }
  if (faces == 0) return {};
  sewing.Perform();
  return sewing.SewedShape();
}

// The sewn faces as a valid solid, if they close one.
Result<TopoDS_Shape> solidOf(const TopoDS_Shape& sewn, int faces) {
  using R = Result<TopoDS_Shape>;
  TopoDS_Shell shell;
  int shells = 0;
  for (TopExp_Explorer s(sewn, TopAbs_SHELL); s.More(); s.Next(), ++shells) shell = TopoDS::Shell(s.Current());
  if (shells != 1) return R::failure("The faces do not join into one piece");
  TopTools_IndexedMapOfShape inShell;
  TopExp::MapShapes(shell, TopAbs_FACE, inShell);
  if (inShell.Extent() != faces) return R::failure("Some faces do not join the others");
  TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
  TopExp::MapShapesAndAncestors(shell, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
  for (int i = 1; i <= edgeFaces.Extent(); ++i) {
    if (BRep_Tool::Degenerated(TopoDS::Edge(edgeFaces.FindKey(i)))) continue;
    const int n = edgeFaces(i).Extent();
    if (n < 2) return R::failure("There is a gap: an edge has a face on one side only");
    if (n > 2) return R::failure("An edge is shared by more than two faces");
  }
  BRepBuilderAPI_MakeSolid make(shell);
  if (!make.IsDone()) return R::failure("The faces do not close a volume");
  ShapeFix_Solid fix(make.Solid());
  fix.Perform();
  TopoDS_Shape solid = fix.Solid();
  GProp_GProps props;
  BRepGProp::VolumeProperties(solid, props);
  if (std::abs(props.Mass()) < 1e-6) return R::failure("The faces close no volume");
  if (props.Mass() < 0) solid.Reverse();
  if (!BRepCheck_Analyzer(solid).IsValid()) return R::failure("The faces do not make a valid solid");
  BOPAlgo_ArgumentAnalyzer analyzer;
  analyzer.SetShape1(solid);
  analyzer.SelfInterMode() = Standard_True;
  analyzer.Perform();
  if (analyzer.HasFaulty()) return R::failure("Faces pass through each other");
  return solid;
}

// The sewn faces as an open shape (a shell put in order).
TopoDS_Shape openOf(TopoDS_Shape sewn) {
  if (sewn.ShapeType() == TopAbs_SHELL) {
    ShapeFix_Shell fix(TopoDS::Shell(sewn));
    fix.Perform();
    sewn = fix.Shell();
  }
  return sewn;
}

}  // namespace

Result<TopoDS_Shape> sewIntoSolid(const std::vector<TopoDS_Shape>& pieces, double tolerance) {
  using R = Result<TopoDS_Shape>;
  try {
    int faces = 0;
    for (const TopoDS_Shape& piece : pieces) {
      for (TopExp_Explorer f(piece, TopAbs_FACE); f.More(); f.Next()) ++faces;
    }
    if (faces < 4) return R::failure("Too few faces to close a volume");
    return solidOf(sewPieces(pieces, tolerance, faces), faces);
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Joining the faces failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> sewOpen(const std::vector<TopoDS_Shape>& pieces, double tolerance) {
  using R = Result<TopoDS_Shape>;
  try {
    int faces = 0;
    const TopoDS_Shape sewn = sewPieces(pieces, tolerance, faces);
    if (faces == 0) return R::failure("No faces");
    return openOf(sewn);
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Joining the faces failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> sewFaces(const std::vector<TopoDS_Shape>& pieces, double tolerance) {
  // Sewn once: a solid when that closes one, else the open shape from the
  // same sewing (an open shape growing face by face sewed everything twice
  // on each new face).
  using R = Result<TopoDS_Shape>;
  try {
    int faces = 0;
    const TopoDS_Shape sewn = sewPieces(pieces, tolerance, faces);
    if (faces == 0) return R::failure("No faces");
    if (faces >= 4) {
      try {
        if (auto solid = solidOf(sewn, faces)) return solid;
      } catch (const Standard_Failure&) {
      }
    }
    return openOf(sewn);
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Joining the faces failed: ") + sbr::kernelMessage(e));
  }
}

Result<TopoDS_Shape> pushPullOpenFace(const TopoDS_Shape& given, const TopoDS_Face& picked, double distance) {
  using R = Result<TopoDS_Shape>;
  // On a copy: the side faces write their curves into the edges they are drawn from.
  TopTools_IndexedMapOfShape inGiven;
  TopExp::MapShapes(given, TopAbs_FACE, inGiven);
  if (!inGiven.Contains(picked)) return R::failure("The face is not one of this shape");
  BRepBuilderAPI_Copy copy(given, Standard_True, Standard_False);
  const TopoDS_Shape shape = copy.Shape();
  const TopoDS_Face face = TopoDS::Face(copy.ModifiedShape(picked).Oriented(picked.Orientation()));
  const auto normal = planarFaceNormal(face);
  if (!normal) return R::failure("Curved faces of open shapes cannot be pushed/pulled (only flat ones)");
  if (std::abs(distance) < Precision::Confusion()) return R::failure("Distance must be non-zero");
  try {
    const gp_Vec shift = gp_Vec(*normal) * distance;
    gp_Trsf move;
    move.SetTranslation(shift);
    // The other faces, each possibly extended or divided below.
    TopTools_IndexedMapOfShape all;
    TopExp::MapShapes(shape, TopAbs_FACE, all);
    std::vector<TopoDS_Face> original;
    std::vector<std::vector<TopoDS_Face>> now;
    for (int i = 1; i <= all.Extent(); ++i) {
      if (all(i).IsSame(face)) continue;
      original.push_back(TopoDS::Face(all(i)));
      now.push_back({TopoDS::Face(all(i))});
    }
    TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
    TopExp::MapShapesAndAncestors(shape, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
    std::vector<TopoDS_Shape> added{BRepBuilderAPI_Transform(face, move, Standard_True).Shape()};
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(face, TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
      const TopoDS_Edge edge = TopoDS::Edge(edges(i));
      if (BRep_Tool::Degenerated(edge)) continue;
      const TopoDS_Edge moved = TopoDS::Edge(BRepBuilderAPI_Transform(edge, move, Standard_True).Shape());
      const TopoDS_Face side = BRepFill::Face(edge, moved);
      if (side.IsNull()) return R::failure("A side face could not be made");
      // The face beyond this edge, when the side face lies on its plane.
      std::optional<std::size_t> beyond;
      if (const int k = edgeFaces.FindIndex(edge); k > 0) {
        for (TopTools_ListOfShape::Iterator it(edgeFaces(k)); it.More(); it.Next()) {
          if (it.Value().IsSame(face)) continue;
          for (std::size_t j = 0; j < original.size(); ++j) {
            if (!original[j].IsSame(it.Value()) || now[j].size() != 1) continue;
            gp_Pln plane;
            if (isPlanarFace(now[j].front(), &plane) && std::abs(plane.Axis().Direction().XYZ().Dot(shift.XYZ())) <
                                                             1e-9 * shift.Magnitude()) {
              beyond = j;
            }
          }
        }
      }
      if (!beyond) {
        added.push_back(side);
        continue;
      }
      TopoDS_Face& there = now[*beyond].front();
      BRepAdaptor_Curve c(edge);
      const gp_Pnt mid = c.Value(0.5 * (c.FirstParameter() + c.LastParameter()));
      const gp_Pnt probe = mid.Translated(shift.Normalized() * std::min(0.5 * std::abs(distance), 1.0));
      if (pointOnFace(there, probe) && !pointOnFaceBoundary(there, probe)) {
        // Pushed along into it: it is divided at the new edge.
        std::vector<gp_Pnt> line;
        if (c.GetType() == GeomAbs_Line) {
          line = {BRep_Tool::Pnt(TopExp::FirstVertex(moved)), BRep_Tool::Pnt(TopExp::LastVertex(moved))};
        }
        if (line.empty()) {
          added.push_back(side);
          continue;
        }
        auto parts = splitPlanarFace(there, line);
        if (parts && parts->size() > 1) now[*beyond] = *parts;
        continue;
      }
      // Pulled away from it: it grows by the side face.
      KeptArguments<BRepAlgoAPI_Fuse> fuse(there, side);
      fuse.SetFuzzyValue(1e-6);
      fuse.Build();
      if (fuse.IsDone() && !fuse.HasErrors()) {
        ShapeUpgrade_UnifySameDomain unify(fuse.Shape(), Standard_True, Standard_True, Standard_False);
        unify.Build();
        TopTools_IndexedMapOfShape grown;
        TopExp::MapShapes(unify.Shape(), TopAbs_FACE, grown);
        if (grown.Extent() == 1) {
          there = TopoDS::Face(grown(1));
          continue;
        }
      }
      added.push_back(side);
    }
    std::vector<TopoDS_Shape> pieces = added;
    for (const auto& list : now) pieces.insert(pieces.end(), list.begin(), list.end());
    return sewFaces(pieces);
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("Push/pull failed: ") + sbr::kernelMessage(e));
  }
}

namespace {

// Newell's normal of a closed polygon (not normalised; zero when degenerate).
gp_Vec newellNormal(const std::vector<gp_Pnt>& loop) {
  gp_Vec n;
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const gp_Pnt& a = loop[i];
    const gp_Pnt& b = loop[(i + 1) % loop.size()];
    n += gp_Vec((a.Y() - b.Y()) * (a.Z() + b.Z()), (a.Z() - b.Z()) * (a.X() + b.X()),
                (a.X() - b.X()) * (a.Y() + b.Y()));
  }
  return n * 0.5;
}

}  // namespace

Result<TopoDS_Shape> moveVertices(const TopoDS_Shape& shape, const std::vector<gp_Pnt>& points, const gp_Vec& delta,
                                  bool autofold) {
  using R = Result<TopoDS_Shape>;
  if (shape.IsNull()) return R::failure("Nothing to reshape");
  if (points.empty()) return R::failure("No points to move");
  constexpr double kMatch = 1e-3;  // mm: points come snapped from the shape itself
  constexpr double kFlat = 1e-3;   // mm: how far a corner may sit off its face's plane

  TopTools_IndexedMapOfShape vertices;
  TopExp::MapShapes(shape, TopAbs_VERTEX, vertices);
  TopTools_IndexedMapOfShape edgeMap;
  TopExp::MapShapes(shape, TopAbs_EDGE, edgeMap);
  // Lane trimedit (G-D): points inside a straight edge, per edge.
  std::map<int, std::vector<gp_Pnt>> inserts;
  std::vector<bool> moved(vertices.Extent() + 1, false);
  for (const gp_Pnt& p : points) {
    bool found = false;
    for (int i = 1; i <= vertices.Extent(); ++i) {
      if (BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))).Distance(p) < kMatch) {
        moved[i] = true;
        found = true;
      }
    }
    if (found) continue;
    for (int i = 1; i <= edgeMap.Extent(); ++i) {
      const TopoDS_Edge edge = TopoDS::Edge(edgeMap(i));
      if (BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) continue;
      const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
      const gp_Vec ab(a, b);
      if (ab.Magnitude() < kMatch) continue;
      const double t = gp_Vec(a, p).Dot(ab) / ab.SquareMagnitude();
      if (t <= 0 || t >= 1) continue;
      if (a.Translated(ab * t).Distance(p) >= kMatch) continue;
      auto& list = inserts[i];
      if (std::none_of(list.begin(), list.end(), [&](const gp_Pnt& q) { return q.Distance(p) < kMatch; })) list.push_back(p);
      found = true;
    }
    if (!found) return R::failure("The point to move is not a corner of the shape (any more), nor on one of its straight edges");
  }
  if (delta.Magnitude() < Precision::Confusion() && inserts.empty()) return R::failure("Distance must be non-zero");
  auto position = [&](const TopoDS_Vertex& v) {
    const gp_Pnt p = BRep_Tool::Pnt(v);
    return moved[vertices.FindIndex(v)] ? p.Translated(delta) : p;
  };

  bool solid = false;
  for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) solid = true;
  bool loneFace = shape.ShapeType() == TopAbs_FACE;

  std::vector<TopoDS_Face> rebuilt;
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    if (!isPlanarFace(face)) return R::failure("Only shapes with flat faces can be reshaped by moving corners");
    for (TopExp_Explorer ed(face, TopAbs_EDGE); ed.More(); ed.Next()) {
      if (BRepAdaptor_Curve(TopoDS::Edge(ed.Current())).GetType() != GeomAbs_Line) {
        return R::failure("Only shapes with straight edges can be reshaped by moving corners");
      }
    }
    // Loops in order: the outer one first.
    const TopoDS_Wire outer = BRepTools::OuterWire(face);
    std::vector<TopoDS_Wire> wires{outer};
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      if (!w.Current().IsSame(outer)) wires.push_back(TopoDS::Wire(w.Current()));
    }
    std::vector<std::vector<gp_Pnt>> before, after;
    for (const TopoDS_Wire& wire : wires) {
      std::vector<gp_Pnt> b, a;
      for (BRepTools_WireExplorer x(wire, face); x.More(); x.Next()) {
        const gp_Pnt from = BRep_Tool::Pnt(x.CurrentVertex());
        b.push_back(from);
        a.push_back(position(x.CurrentVertex()));
        // Lane trimedit: new corners inside this edge, in the order walked.
        const auto in = inserts.find(edgeMap.FindIndex(x.Current()));
        if (in == inserts.end()) continue;
        std::vector<gp_Pnt> extra = in->second;
        std::sort(extra.begin(), extra.end(),
                  [&](const gp_Pnt& p, const gp_Pnt& q) { return from.Distance(p) < from.Distance(q); });
        for (const gp_Pnt& p : extra) {
          b.push_back(p);
          a.push_back(p.Translated(delta));
        }
      }
      if (a.size() < 3) return R::failure("Only shapes with straight edges can be reshaped by moving corners");
      for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].Distance(a[(i + 1) % a.size()]) < kMatch) return R::failure("Two corners would meet; an edge would vanish");
      }
      before.push_back(std::move(b));
      after.push_back(std::move(a));
    }
    const gp_Vec n0 = newellNormal(before.front());
    const gp_Vec n1 = newellNormal(after.front());
    auto polygon = [](const std::vector<gp_Pnt>& loop) {
      BRepBuilderAPI_MakePolygon make;
      for (const gp_Pnt& p : loop) make.Add(p);
      make.Close();
      return make.Wire();
    };
    auto flat = [&](const std::vector<gp_Pnt>& loop, gp_Pln* out) {
      const gp_Vec n = newellNormal(loop);
      if (n.Magnitude() < 1e-9) return false;
      gp_XYZ c;
      for (const gp_Pnt& p : loop) c += p.XYZ();
      c /= static_cast<double>(loop.size());
      const gp_Pln pln{gp_Pnt(c), gp_Dir(n)};
      for (const gp_Pnt& p : loop) {
        if (pln.Distance(p) > kFlat) return false;
      }
      if (out) *out = pln;
      return true;
    };
    gp_Pln plane;
    bool isFlat = true;
    if (n1.Magnitude() < 1e-9) {
      isFlat = false;  // collapsed as a whole: only folding could still make sense of it
    } else {
      gp_XYZ c;
      for (const gp_Pnt& p : after.front()) c += p.XYZ();
      c /= static_cast<double>(after.front().size());
      plane = gp_Pln{gp_Pnt(c), gp_Dir(n1)};
      for (const auto& loop : after) {
        for (const gp_Pnt& p : loop) isFlat = isFlat && plane.Distance(p) <= kFlat;
      }
    }
    if (isFlat && n0.Dot(n1) <= 0) return R::failure("A face would fold over (turn inside out)");
    if (!isFlat && !autofold && n1.Magnitude() < 1e-9) return R::failure("A face would collapse");
    if (!isFlat) {
      if (!autofold) {
        return R::failure("A face would no longer be flat; move a whole edge or face, or split the face first");
      }
      // Autofold: divide this face into flat pieces.
      if (after.size() > 1) return R::failure("A face with holes would have to be folded; split it first");
      const std::vector<gp_Pnt>& b = before.front();
      const std::vector<gp_Pnt>& a = after.front();
      const std::size_t n = a.size();
      for (std::size_t i = 0; i < n; ++i) {
        const gp_Vec turn = gp_Vec(b[i], b[(i + 1) % n]).Crossed(gp_Vec(b[(i + 1) % n], b[(i + 2) % n]));
        if (turn.Magnitude() > 1e-9 && turn.Dot(n0) < 0) {
          return R::failure("A concave face would have to be folded; split it first");
        }
      }
      std::vector<std::size_t> still;
      for (std::size_t i = 0; i < n; ++i) {
        if (a[i].Distance(b[i]) < kMatch) still.push_back(i);
      }
      std::vector<std::vector<gp_Pnt>> pieces;
      // Triangles of a fan from `loop.front()`, joined while they stay flat.
      auto fold = [&](const std::vector<gp_Pnt>& loop) {
        std::vector<gp_Pnt> piece{loop[0], loop[1]};
        for (std::size_t k = 2; k < loop.size(); ++k) {
          std::vector<gp_Pnt> grown = piece;
          grown.push_back(loop[k]);
          if (piece.size() < 3 || flat(grown, nullptr)) {
            piece = std::move(grown);
            continue;
          }
          pieces.push_back(piece);
          piece = {loop[0], loop[k - 1], loop[k]};
        }
        pieces.push_back(piece);
      };
      std::vector<gp_Pnt> core;
      for (std::size_t i : still) core.push_back(a[i]);
      auto coreFold = [&]() {
        pieces.clear();
        if (still.size() >= 3 && newellNormal(core).Magnitude() > 1e-9) {
          // The corners that stay put keep their face on the old plane; each
          // run of moved corners between two of them becomes its own pieces.
          pieces.push_back(core);
          for (std::size_t k = 0; k < still.size(); ++k) {
            const std::size_t from = still[k], to = still[(k + 1) % still.size()];
            if ((from + 1) % n == to) continue;
            std::vector<gp_Pnt> run;
            for (std::size_t i = from;; i = (i + 1) % n) {
              run.push_back(a[i]);
              if (i == to) break;
            }
            fold(run);
          }
        } else {
          fold(a);
        }
      };
      // Lane trimedit (G-D): a piece standing square to the face (a run of
      // moved corners that went straight out of it, e.g. the middle of a
      // box's top edge lifted) would lie on the side face beyond that edge:
      // the solid would have no thickness there. Then the face is folded
      // otherwise: in two along a line between two moved corners (a ridge),
      // or as a fan from a moved corner (a tent).
      auto upright = [&]() {
        for (const auto& piece : pieces) {
          const gp_Vec pn = newellNormal(piece);
          if (piece.size() < 3 || pn.Magnitude() < 1e-9) return true;
          if (std::abs(pn.Normalized().Dot(gp_Vec(n0).Normalized())) < 1e-6) return true;
          if (!flat(piece, nullptr)) return true;
        }
        return false;
      };
      coreFold();
      if (upright()) {
        bool found = false;
        auto movedAt = [&](std::size_t i) { return a[i].Distance(b[i]) >= kMatch; };
        for (std::size_t i = 0; i < n && !found; ++i) {
          for (std::size_t j = i + 2; j < n && !found; ++j) {
            if ((j + 1) % n == i || !movedAt(i) || !movedAt(j)) continue;
            std::vector<gp_Pnt> h1(a.begin() + static_cast<std::ptrdiff_t>(i), a.begin() + static_cast<std::ptrdiff_t>(j) + 1);
            std::vector<gp_Pnt> h2(a.begin() + static_cast<std::ptrdiff_t>(j), a.end());
            h2.insert(h2.end(), a.begin(), a.begin() + static_cast<std::ptrdiff_t>(i) + 1);
            pieces = {h1, h2};
            found = !upright();
          }
        }
        // A fan from a moved corner first, then from one that stays (other points on the same edge as the
        // moved one would make a fan from it lie on that edge's side face).
        for (int pass = 0; pass < 2 && !found; ++pass) {
          for (std::size_t i = 0; i < n && !found; ++i) {
            if (movedAt(i) != (pass == 0)) continue;
            std::vector<gp_Pnt> turned(a.begin() + static_cast<std::ptrdiff_t>(i), a.end());
            turned.insert(turned.end(), a.begin(), a.begin() + static_cast<std::ptrdiff_t>(i));
            pieces.clear();
            fold(turned);
            found = !upright();
          }
        }
        if (!found) coreFold();  // as before: refused below if it cannot stand
      }
      for (const auto& piece : pieces) {
        gp_Pln pln;
        if (piece.size() < 3 || !flat(piece, &pln)) return R::failure("A face could not be folded into flat pieces");
        // A piece may lean past upright (an overhang); turned right round
        // it would lie folded back onto the face. Solids are checked as a
        // whole below (valid, not crossing itself, with volume).
        if (gp_Dir(newellNormal(piece)).Dot(gp_Dir(n0)) < -0.99) {
          return R::failure("A face would fold over (turn inside out)");
        }
        BRepBuilderAPI_MakeFace make(pln, polygon(piece), Standard_True);
        if (!make.IsDone()) return R::failure("A folded face could not be built");
        ShapeFix_Face fix(make.Face());
        fix.FixOrientation();
        fix.Perform();
        rebuilt.push_back(TopoDS::Face(fix.Face()));
      }
      loneFace = false;  // a folded lone face is an open shell
      continue;
    }
    BRepBuilderAPI_MakeFace make(plane, polygon(after.front()), Standard_True);
    for (std::size_t i = 1; i < after.size(); ++i) make.Add(polygon(after[i]));
    if (!make.IsDone()) return R::failure("A face could not be rebuilt");
    ShapeFix_Face fix(make.Face());
    fix.FixOrientation();
    fix.Perform();
    rebuilt.push_back(TopoDS::Face(fix.Face()));
  }
  if (loneFace) return TopoDS_Shape(rebuilt.front());

  BRepBuilderAPI_Sewing sewing(1e-6);
  for (const TopoDS_Face& f : rebuilt) sewing.Add(f);
  sewing.Perform();
  const TopoDS_Shape sewn = sewing.SewedShape();
  if (!solid) return sewn;
  TopoDS_Shell shell;
  int shells = 0;
  for (TopExp_Explorer s(sewn, TopAbs_SHELL); s.More(); s.Next(), ++shells) shell = TopoDS::Shell(s.Current());
  if (shells != 1 || !BRep_Tool::IsClosed(shell)) return R::failure("The solid would come apart");
  BRepBuilderAPI_MakeSolid makeSolid(shell);
  if (!makeSolid.IsDone()) return R::failure("The solid would come apart");
  ShapeFix_Solid fixSolid(makeSolid.Solid());
  fixSolid.Perform();
  TopoDS_Shape result = fixSolid.Solid();
  GProp_GProps props;
  BRepGProp::VolumeProperties(result, props);
  if (props.Mass() < 0) result.Reverse();
  if (std::abs(props.Mass()) < 1e-6) return R::failure("The solid would have no volume");
  if (!BRepCheck_Analyzer(result).IsValid()) return R::failure("The moved shape would not be a valid solid");
  // Faces passing through each other are not caught by the checker.
  BOPAlgo_ArgumentAnalyzer analyzer;
  analyzer.SetShape1(result);
  analyzer.SelfInterMode() = Standard_True;
  analyzer.Perform();
  if (analyzer.HasFaulty()) return R::failure("The solid would cross itself");
  return result;
}

bool onStraightEdge(const TopoDS_Shape& shape, const gp_Pnt& p, double tolerance) {
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    const TopoDS_Edge edge = TopoDS::Edge(e.Current());
    if (BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) continue;
    const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
    const gp_Vec ab(a, b);
    if (ab.Magnitude() < tolerance) continue;
    if (a.Distance(p) < tolerance || b.Distance(p) < tolerance) continue;
    const double t = gp_Vec(a, p).Dot(ab) / ab.SquareMagnitude();
    if (t > 0 && t < 1 && a.Translated(ab * t).Distance(p) < tolerance) return true;
  }
  return false;
}

}  // namespace sbr::geom
