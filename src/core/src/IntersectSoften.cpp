// Lane intersect (G-C, docs/lanes/intersect.md): Intersect Faces and Soften Edges.
//
// Intersect Faces draws the lines where objects meet into their faces (exact: BRepAlgoAPI_Section gives the
// lines, geom::imprintEdges divides the faces with them). The form never changes; the lines are kept in the recipe
// as an ImprintOp (anyFace), so the pieces stay apart when earlier parameters change and through later
// push/pulls. Building elements, whose form their parameters make, are never divided (intersectRefusal).
//
// Soften Edges marks the edges where the faces meet at a shallow angle as soft (EdgeMark::soft): hidden, shaded
// smooth across in the window (Viewport) and left out of drawings unless they are the outline there (Drawing.cpp).

#include <algorithm>
#include <cmath>
#include <set>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <Geom2d_Curve.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>

#include "sbr/KernelError.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Operations.h"

namespace sbr::doc {
namespace {

int faceCount(const TopoDS_Shape& shape) {
  TopTools_IndexedMapOfShape faces;
  if (!shape.IsNull()) TopExp::MapShapes(shape, TopAbs_FACE, faces);
  return faces.Extent();
}

bool divisible(ObjectKind kind) {
  return kind == ObjectKind::Solid || kind == ObjectKind::Face || kind == ObjectKind::Shell;
}

// Objects whose form their parameters make (lane intersect §決めたこと): walls, floors, roofs, members, ...
const std::set<std::string>& buildingKinds() {
  static const std::set<std::string> kinds{
      "wall",      "slab",        "floor",      "roof",         "roof_flashing", "ceiling",    "column",
      "beam",      "brace",       "member",     "stair",        "balcony",       "canopy",     "porch",
      "bay_window", "furnishing", "earth_floor", "foundation", "foundation_stem", "footing",    "fixture",    "device",
      "unit_bath", "room",        "opening",    "fence",        "sill",          "rafter",     "joist",
      "roof_gutter", "downspout", "snow_guard", "skylight", "ridge_vent"};  // docs/lanes/roofparts1.md
  return kinds;
}

// The outward normal of `face` where `edge` runs, at the middle of the edge.
std::optional<gp_Dir> normalAlong(const TopoDS_Face& face, const TopoDS_Edge& edge) {
  double a = 0, b = 0;
  const Handle(Geom2d_Curve) pc = BRep_Tool::CurveOnSurface(edge, face, a, b);
  if (pc.IsNull()) return std::nullopt;
  const gp_Pnt2d uv = pc->Value(0.5 * (a + b));
  BRepAdaptor_Surface surface(face, Standard_False);
  gp_Pnt p;
  gp_Vec du, dv;
  surface.D1(uv.X(), uv.Y(), p, du, dv);
  gp_Vec n = du.Crossed(dv);
  if (n.Magnitude() < 1e-12) return std::nullopt;
  if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
  return gp_Dir(n);
}

bool planar(const TopoDS_Face& face) { return BRepAdaptor_Surface(face, Standard_False).GetType() == GeomAbs_Plane; }

}  // namespace

std::string Modeler::intersectRefusal(const ObjectId& id) const {
  const Object* o = document_.find(id);
  if (!o) return "見つかりません";
  if (o->locked) return "ロックされています（物の一覧でロックを外してから）";
  if (o->kind() == ObjectKind::Instance)
    return "コンポーネントは定義を共有しているので分けません（固有にする、または開いて中の物を選びます）";
  const auto kind = o->attributes.find("kind");
  const bool building = (kind != o->attributes.end() && buildingKinds().count(kind->second)) ||
                        std::holds_alternative<LinearMember>(o->recipe.base) || memberInfo(id).ok();
  if (building)
    return "建築の物（壁・床・屋根・部材など）は、長さ・高さ・厚さのパラメータで形が決まるので、交差で面を分けません"
           "（分けた面は、次にパラメータを変えた時に保てません）。相手の物を分ける線としては使います";
  if (!divisible(o->kind())) return "面・立体ではありません";
  return {};
}

Result<Modeler::IntersectOutcome> Modeler::intersectFaces(const std::vector<ObjectId>& ids, bool withModel,
                                                         bool preview) {
  using R = Result<IntersectOutcome>;
  if (ids.empty()) return R::failure("交差させる物を選びます");
  // What was chosen, groups opened up to what they hold (visible things only).
  std::vector<ObjectId> chosen;
  for (const ObjectId& id : ids) {
    if (!document_.find(id)) return R::failure("Object not found: " + id);
    for (const ObjectId& leaf : document_.subtree(id)) {
      const Object* o = document_.find(leaf);
      if (!o || o->shape.IsNull() || !document_.isVisible(leaf)) continue;
      const ObjectKind k = o->kind();
      if (!divisible(k) && k != ObjectKind::Instance) continue;
      if (std::find(chosen.begin(), chosen.end(), leaf) == chosen.end()) chosen.push_back(leaf);
    }
  }
  if (chosen.empty()) return R::failure("選んだ物に面・立体がありません");
  std::vector<ObjectId> cutters = chosen;
  if (withModel) {
    for (const Object& o : document_.objects()) {
      if (o.shape.IsNull() || !document_.isVisible(o.id)) continue;
      const ObjectKind k = o.kind();
      if (!divisible(k) && k != ObjectKind::Instance) continue;
      if (std::find(cutters.begin(), cutters.end(), o.id) == cutters.end()) cutters.push_back(o.id);
    }
  }
  if (!withModel && cutters.size() < 2) return R::failure("選んだ物どうしの交差には、2 つ以上の物を選びます");

  // World shapes (copies: the section must not touch the model's shared shapes) and boxes, once.
  struct World {
    TopoDS_Shape shape;
    Bnd_Box box;
  };
  std::map<ObjectId, World> worlds;
  try {
    for (const ObjectId& id : cutters) {
      World w;
      w.shape = BRepBuilderAPI_Copy(document_.worldShape(id), true, false).Shape();
      BRepBndLib::Add(w.shape, w.box);
      w.box.Enlarge(1e-3);
      worlds.emplace(id, std::move(w));
    }
  } catch (const Standard_Failure& e) {
    return R::failure(std::string("形を読めませんでした: ") + kernelMessage(e));
  }

  IntersectOutcome outcome;
  std::vector<ObjectDelta> deltas;
  for (const ObjectId& id : chosen) {
    if (std::string why = intersectRefusal(id); !why.empty()) {
      outcome.skipped.emplace_back(id, std::move(why));
      continue;
    }
    const Object& before = *document_.find(id);
    const World& mine = worlds.at(id);
    // The lines where the others meet it.
    BRep_Builder builder;
    TopoDS_Compound lines;
    builder.MakeCompound(lines);
    int count = 0;
    try {
      for (const ObjectId& other : cutters) {
        if (other == id) continue;
        const World& theirs = worlds.at(other);
        if (mine.box.IsOut(theirs.box)) continue;
        BRepAlgoAPI_Section section(mine.shape, theirs.shape, Standard_False);
        section.Approximation(Standard_True);
        section.SetNonDestructive(Standard_True);
        section.Build();
        if (!section.IsDone() || section.HasErrors()) continue;
        for (TopExp_Explorer e(section.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
          builder.Add(lines, e.Current());
          ++count;
        }
      }
    } catch (const Standard_Failure& e) {
      return R::failure("'" + before.name + "' との交線を求められませんでした: " + kernelMessage(e));
    }
    if (count == 0) continue;
    // Into the object's own coordinates, as a shape of its own (kept in the recipe).
    const gp_Trsf toLocal = document_.worldTransform(before).Inverted();
    const TopoDS_Shape local = BRepBuilderAPI_Copy(lines.Moved(TopLoc_Location(toLocal)), true, false).Shape();
    std::vector<TopoDS_Edge> edges;
    for (TopExp_Explorer e(local, TopAbs_EDGE); e.More(); e.Next()) edges.push_back(TopoDS::Edge(e.Current()));
    auto next = geom::imprintEdges(before.shape, edges, true);
    if (!next) return R::failure("'" + before.name + "' の面を分けられませんでした: " + next.error());
    const int facesBefore = faceCount(before.shape), facesAfter = faceCount(*next);
    if (facesAfter <= facesBefore) continue;  // the lines lie along its edges only
    Recipe drawn;
    drawn.base = ImportedShape{local, "Intersection lines"};
    Object after = before;
    after.recipe.modifiers.push_back(
        ImprintOp{BooleanOperand{std::make_shared<const Recipe>(drawn), gp_Trsf(), "Intersect"}, true});
    after.shape = *next;
    reanchorFaceMaterials(after);
    outcome.divided.push_back({id, facesBefore, facesAfter, count});
    deltas.push_back(ObjectDelta{id, before, after, document_.indexOf(id)});
  }
  if (deltas.empty()) {
    std::string why = "交わる所がありません（面を分ける線ができませんでした）";
    for (const auto& [id, reason] : outcome.skipped) {
      const Object* o = document_.find(id);
      why += "。'" + (o ? o->name : id) + "'：" + reason;
    }
    return R::failure(why);
  }
  if (!preview) history_.execute(Command{"Intersect Faces", std::move(deltas), {}});
  return outcome;
}

Result<Modeler::SoftenOutcome> Modeler::softenEdges(const std::vector<ObjectId>& ids, double angleDegrees) {
  using R = Result<SoftenOutcome>;
  if (ids.empty()) return R::failure("柔らかくする物を選びます");
  if (!std::isfinite(angleDegrees) || angleDegrees > 180.0) return R::failure("角度は 0〜180 度です");
  const double limit = angleDegrees * 3.14159265358979323846 / 180.0 + 1e-9;
  SoftenOutcome outcome;
  std::vector<ObjectDelta> deltas;
  std::set<ObjectId> seen;
  for (const ObjectId& root : ids) {
    if (!document_.find(root)) return R::failure("Object not found: " + root);
    for (const ObjectId& id : document_.subtree(root)) {
      if (!seen.insert(id).second) continue;
      const Object* current = document_.find(id);
      if (!current || current->shape.IsNull()) continue;
      if (current->kind() == ObjectKind::Instance) {
        outcome.skipped.emplace_back(id, "コンポーネントは定義を共有しているので、開いて中の物を選びます");
        continue;
      }
      if (!divisible(current->kind())) continue;
      Object o = *current;
      // Edges hidden by hand stay as they are; the soft ones are worked out again.
      std::vector<EdgeMark> marks;
      for (const EdgeMark& m : o.hiddenEdges)
        if (!m.soft) marks.push_back(m);
      const Object handOnly = [&] {
        Object probe;
        probe.shape = o.shape;
        probe.hiddenEdges = marks;
        return probe;
      }();
      const std::vector<int> byHand = hiddenEdgeIndices(handOnly);
      int soft = 0;
      if (angleDegrees > 0) {
        try {
          TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
          TopExp::MapShapesAndAncestors(o.shape, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
          TopTools_IndexedMapOfShape edges;
          TopExp::MapShapes(o.shape, TopAbs_EDGE, edges);
          for (int i = 1; i <= edges.Extent(); ++i) {
            const TopoDS_Edge edge = TopoDS::Edge(edges(i));
            if (BRep_Tool::Degenerated(edge)) continue;
            if (std::find(byHand.begin(), byHand.end(), i) != byHand.end()) continue;
            const int k = edgeFaces.FindIndex(edge);
            if (k == 0) continue;
            std::vector<TopoDS_Face> faces;
            for (const TopoDS_Shape& f : edgeFaces(k)) {
              bool again = false;
              for (const TopoDS_Face& g : faces) again = again || g.IsSame(f);
              if (!again) faces.push_back(TopoDS::Face(f));
            }
            bool softHere = false;
            if (faces.size() == 1) {
              // A seam: the face meets itself (a cylinder's): smooth across.
              softHere = BRep_Tool::IsClosed(edge, faces.front());
            } else if (faces.size() == 2) {
              const auto n1 = normalAlong(faces[0], edge), n2 = normalAlong(faces[1], edge);
              if (!n1 || !n2) continue;
              const double angle = n1->Angle(*n2);
              // A line dividing a flat face (one plane both sides) is a line drawn on purpose: it stays.
              const bool dividing = angle < 1e-6 && planar(faces[0]) && planar(faces[1]);
              softHere = !dividing && angle <= limit;
            }
            if (!softHere) continue;
            auto mark = edgeMark(edge);
            if (!mark) continue;
            mark->soft = true;
            marks.push_back(*mark);
            ++soft;
          }
        } catch (const Standard_Failure& e) {
          return R::failure("'" + o.name + "' の辺の角度を読めませんでした: " + kernelMessage(e));
        }
      }
      outcome.softened += soft;
      // Unchanged (the same soft edges as before): no change to record.
      const std::vector<int> softBefore = softEdgeIndices(*current);
      o.hiddenEdges = std::move(marks);
      if (softEdgeIndices(o) == softBefore && o.hiddenEdges.size() == current->hiddenEdges.size()) continue;
      outcome.objects.push_back(id);
      deltas.push_back(ObjectDelta{id, *current, o, document_.indexOf(id)});
    }
  }
  if (!deltas.empty())
    history_.execute(Command{angleDegrees > 0 ? "Soften Edges" : "Unsoften Edges", std::move(deltas), {}});
  return outcome;
}

Result<Modeler::SoftenOutcome> Modeler::unsoftenEdges(const std::vector<ObjectId>& ids) {
  return softenEdges(ids, 0.0);
}

std::vector<std::vector<gp_Pnt>> hiddenEdgeLines(const Object& object, const gp_Trsf& toWorld,
                                                 const gp_Dir& towardViewer) {
  std::vector<std::vector<gp_Pnt>> out;
  if (object.hiddenEdges.empty() || object.shape.IsNull()) return out;
  try {
    const std::vector<int> hidden = hiddenEdgeIndices(object);
    if (hidden.empty()) return out;
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(object.shape, TopAbs_EDGE, edges);
    TopTools_IndexedDataMapOfShapeListOfShape edgeFaces;
    TopExp::MapShapesAndAncestors(object.shape, TopAbs_EDGE, TopAbs_FACE, edgeFaces);
    for (int i : hidden) {
      if (i < 1 || i > edges.Extent()) continue;
      const TopoDS_Edge edge = TopoDS::Edge(edges(i));
      if (BRep_Tool::Degenerated(edge)) continue;
      // Its faces turned to the viewer or away: one each way (or one edge-on) makes it the outline here.
      const int k = edgeFaces.FindIndex(edge);
      bool toward = false, away = false;
      if (k != 0) {
        for (const TopoDS_Shape& f : edgeFaces(k)) {
          const auto n = normalAlong(TopoDS::Face(f), edge);
          if (!n) continue;
          const double d = n->Transformed(toWorld).Dot(towardViewer);
          if (d > 1e-9) toward = true;
          else if (d < -1e-9) away = true;
          else toward = away = true;
        }
      }
      if (toward && away) continue;
      BRepAdaptor_Curve curve(edge);
      const double a = curve.FirstParameter(), b = curve.LastParameter();
      const int steps = curve.GetType() == GeomAbs_Line ? 1 : 64;
      std::vector<gp_Pnt> line;
      for (int s = 0; s <= steps; ++s) line.push_back(curve.Value(a + (b - a) * s / steps).Transformed(toWorld));
      out.push_back(std::move(line));
    }
  } catch (const Standard_Failure&) {
    out.clear();  // drawn as before (with the lines) rather than not at all
  }
  return out;
}

}  // namespace sbr::doc
