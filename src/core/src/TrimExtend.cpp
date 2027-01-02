// Lane trimedit (G-D, docs/lanes/trimedit.md): trim and extend.
//
// A straight line, a wall drawn by the wall tool, or a linear member is cut back to, or made to
// reach, other things (lines, edges, faces, walls, members). Lines move their points; walls and
// members change their length through the same edits as the properties (a wall: change_member
// {length, fixed_end}; a member: its end point), so the rules of each (wall joints, openings,
// edits made since) still hold. Where they would break, nothing changes and the reason is given.

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Lin.hxx>

#include "TrimWall.h"
#include "sbr/Types.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {

constexpr double kTol = 1e-3;     // mm
constexpr double kReach = 1.0e6;  // mm: how far a line is followed (1 km)

struct Crossing {
  double t = 0.0;  // along the line
  ObjectId id;
};

// Where the infinite line p0 + u t meets `shape` (its faces and its edges).
void crossShape(const TopoDS_Shape& shape, const gp_Pnt& p0, const gp_Dir& u, const ObjectId& id,
                std::vector<Crossing>& out) {
  const gp_Lin line(p0, u);
  bool faces = false;
  for (TopExp_Explorer f(shape, TopAbs_FACE); f.More() && !faces; f.Next()) faces = true;
  if (faces) {
    IntCurvesFace_ShapeIntersector hit;
    hit.Load(shape, kTol);
    hit.Perform(line, -kReach, kReach);
    if (hit.IsDone())
      for (int i = 1; i <= hit.NbPnt(); ++i) out.push_back({hit.WParameter(i), id});
  }
  // Edges (lines drawn, the edges of a face lying in the line's plane).
  const TopoDS_Edge longEdge =
      BRepBuilderAPI_MakeEdge(p0.Translated(gp_Vec(u) * -kReach), p0.Translated(gp_Vec(u) * kReach)).Edge();
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    BRepExtrema_DistShapeShape d(longEdge, e.Current());
    if (!d.IsDone() || d.NbSolution() == 0 || d.Value() > kTol) continue;
    for (int i = 1; i <= d.NbSolution(); ++i) out.push_back({gp_Vec(p0, d.PointOnShape1(i)).Dot(gp_Vec(u)), id});
  }
}

std::vector<Crossing> crossings(const Document& document, const gp_Pnt& p0, const gp_Dir& u,
                                const std::vector<Modeler::TrimBoundary>& boundaries, const ObjectId& self,
                                const ObjectId& context) {
  std::vector<Crossing> out;
  const gp_Lin line(p0, u);
  auto usable = [&](const Object& o) {
    const ObjectKind k = o.kind();
    return k == ObjectKind::Curve || k == ObjectKind::Face || k == ObjectKind::Solid || k == ObjectKind::Shell ||
           k == ObjectKind::Instance;
  };
  if (boundaries.empty()) {
    for (const Object& o : document.objects()) {
      if (o.id == self || o.shape.IsNull() || !usable(o) || !document.isVisible(o.id)) continue;
      (void)context;
      Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      box.Enlarge(1.0);
      if (box.IsOut(line)) continue;
      crossShape(document.worldShape(o), p0, u, o.id, out);
    }
  } else {
    for (const Modeler::TrimBoundary& b : boundaries) {
      if (b.id == self && !b.part) continue;
      const Object* o = document.find(b.id);
      if (!o || o->shape.IsNull()) continue;
      crossShape(b.part ? *b.part : document.worldShape(*o), p0, u, b.id, out);
    }
  }
  std::sort(out.begin(), out.end(), [](const Crossing& a, const Crossing& b) { return a.t < b.t; });
  std::vector<Crossing> unique;
  for (const Crossing& c : out)
    if (unique.empty() || c.t - unique.back().t > kTol || c.id != unique.back().id) unique.push_back(c);
  return unique;
}

std::string attributeOr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

[[maybe_unused]] std::string nameOf(const Document& document, const ObjectId& id) {
  const Object* o = document.find(id);
  return o ? o->name : id;
}

// The target read as a straight run from `a` (t = 0) to `b` (t = length), world.
struct Run {
  std::string target;  // line, wall, member
  gp_Pnt a, b;
  gp_Dir u;
  double length = 0.0;
  gp_Pnt lineA;  // where the crossings are looked for (a wall: at mid-height)
  std::vector<gp_Pnt> points;  // a line's points (world)
  std::size_t segment = 0;
  std::optional<TrimWallInfo> wall;
  const Object* object = nullptr;
};

Result<Run> readRun(const Document& document, const Modeler::TrimRequest& r) {
  using R = Result<Run>;
  const Object* o = document.find(r.id);
  if (!o || o->shape.IsNull()) return R::failure("Nothing to trim or extend: the object is not there");
  if (o->locked) return R::failure("'" + o->name + "' is locked");
  Run run;
  run.object = o;
  if (const auto* line = std::get_if<PolylineCurve>(&o->recipe.base)) {
    if (!o->recipe.modifiers.empty()) return R::failure("Only lines as drawn can be trimmed or extended (this one was edited since)");
    if (line->points.size() < 2) return R::failure("A line needs two points");
    const gp_Trsf w = document.worldTransform(*o);
    for (const gp_Pnt& q : line->points) run.points.push_back(q.Transformed(w));
    if (run.points.front().Distance(run.points.back()) < kTol)
      return R::failure("A closed outline is not trimmed or extended here (erase a piece of it instead)");
    std::size_t seg = 0;
    if (r.segment) {
      if (*r.segment + 1 >= run.points.size()) return R::failure("No such piece of the line");
      seg = *r.segment;
    } else {
      double best = std::numeric_limits<double>::max();
      for (std::size_t i = 0; i + 1 < run.points.size(); ++i) {
        const gp_Vec ab(run.points[i], run.points[i + 1]);
        const double t = std::clamp(gp_Vec(run.points[i], r.clicked).Dot(ab) / std::max(ab.SquareMagnitude(), 1e-12), 0.0, 1.0);
        const double d = run.points[i].Translated(ab * t).Distance(r.clicked);
        if (d < best) best = d, seg = i;
      }
    }
    run.target = "line";
    run.segment = seg;
    run.a = run.lineA = run.points[seg];
    run.b = run.points[seg + 1];
  } else if (auto wall = trimWallInfo(document, r.id)) {
    run.target = "wall";
    run.a = wall->start;
    run.b = wall->start.Translated(gp_Vec(wall->dir) * wall->length);
    const double mid = (wall->z0 + wall->z1) / 2;
    run.lineA = gp_Pnt(run.a.X(), run.a.Y(), mid);
    run.wall = std::move(wall);
  } else if (const auto* m = std::get_if<LinearMember>(&o->recipe.base)) {
    run.target = "member";
    const gp_Trsf w = document.worldTransform(*o);
    run.a = run.lineA = m->start.Transformed(w);
    run.b = m->end.Transformed(w);
  } else if (attributeOr(*o, "kind") == "wall") {
    return R::failure("This wall is no longer the wall its tool made (its shape was edited): its length cannot be "
                      "changed by trim or extend");
  } else {
    return R::failure("Trim and extend work on straight lines, walls and members (beams, columns, braces); move the "
                      "corners of other shapes instead (move_vertices)");
  }
  run.length = run.a.Distance(run.b);
  if (run.length < kTol) return R::failure("It has no length");
  run.u = gp_Dir(gp_Vec(run.a, run.b));
  return run;
}

}  // namespace

Result<Modeler::TrimPlan> Modeler::planTrim(const TrimRequest& request) const {
  using R = Result<TrimPlan>;
  auto read = readRun(document_, request);
  if (!read) return R::failure(read.error());
  const Run& run = *read;
  const std::vector<Crossing> all = crossings(document_, run.lineA, run.u, request.boundaries, request.id, activeGroup_);
  // Along the run, where it was clicked.
  const double c = gp_Vec(run.a, request.clicked).Dot(gp_Vec(run.u));
  TrimPlan plan;
  plan.target = run.target;
  // A line of several pieces: only its free ends lengthen or shorten.
  const bool firstSeg = run.segment == 0, lastSeg = run.target != "line" || run.segment + 2 == run.points.size();
  auto joinedEnd = [&](std::size_t end) -> std::optional<std::string> {
    if (!run.wall || run.wall->joined[end].empty()) return std::nullopt;
    return "That end of the wall is joined to '" + run.wall->joined[end] +
           "' (a corner or a T): moving it would part the joint or carry that wall along. Change the length in the "
           "properties (change_member {length, fixed_end}) to carry the corner along";
  };
  if (request.extend) {
    const bool atEnd = c > run.length / 2;
    if (const auto why = joinedEnd(atEnd ? 1 : 0)) return R::failure(*why);
    if (run.target == "line" && !(atEnd ? lastSeg : firstSeg))
      return R::failure("A line is extended at a free end only (this corner joins more of the line): click near its end");
    const Crossing* best = nullptr;
    for (const Crossing& x : all) {
      const double beyond = atEnd ? x.t - run.length : -x.t;
      if (beyond <= kTol) continue;
      if (!best || beyond < (atEnd ? best->t - run.length : -best->t)) best = &x;
    }
    if (!best) return R::failure("Nothing to extend to: no boundary lies on the line beyond that end");
    plan.action = "lengthen";
    plan.end = atEnd ? "end" : "start";
    plan.from = atEnd ? run.b : run.a;
    plan.to = run.a.Translated(gp_Vec(run.u) * best->t);
    if (run.target == "wall") plan.to.SetZ(plan.from.Z());
    plan.boundary = best->id;
    plan.change = atEnd ? best->t - run.length : -best->t;
  } else {
    const Crossing* lo = nullptr;
    const Crossing* hi = nullptr;
    for (const Crossing& x : all) {
      if (x.t <= kTol || x.t >= run.length - kTol) continue;
      if (x.t < c - kTol && (!lo || x.t > lo->t)) lo = &x;
      if (x.t > c + kTol && (!hi || x.t < hi->t)) hi = &x;
    }
    if (!lo && !hi) return R::failure("Nothing to trim against: no boundary crosses it on either side of the point clicked");
    double tLo = lo ? lo->t : 0.0, tHi = hi ? hi->t : run.length;
    // A wall or member stops at the face of what it is cut against on the side kept (not inside it).
    if (run.target != "line") {
      for (const Crossing& x : all) {
        if (lo && x.id == lo->id && x.t > kTol && x.t < c) tLo = std::min(tLo, x.t);
        if (hi && x.id == hi->id && x.t < run.length - kTol && x.t > c) tHi = std::max(tHi, x.t);
      }
    }
    if (lo && hi) {
      if (run.target != "line")
        return R::failure("The part clicked lies between two boundaries: taking it away would part the " + run.target +
                          " in two. Trim a " + run.target + " at its ends only (click beyond the last boundary)");
      plan.action = "split";
      plan.from = run.a.Translated(gp_Vec(run.u) * tLo);
      plan.to = run.a.Translated(gp_Vec(run.u) * tHi);
      plan.boundary = lo->id;
      plan.change = -(tHi - tLo);
    } else if (lo) {
      if (run.target == "line" && !lastSeg)
        return R::failure("The rest of the line beyond this piece would go too; trim the end pieces of a line, or erase");
      plan.action = "shorten";
      plan.end = "end";
      plan.from = run.b;
      plan.to = run.a.Translated(gp_Vec(run.u) * tLo);
      plan.boundary = lo->id;
      plan.change = -(run.length - tLo);
    } else {
      if (run.target == "line" && !firstSeg)
        return R::failure("The rest of the line before this piece would go too; trim the end pieces of a line, or erase");
      plan.action = "shorten";
      plan.end = "start";
      plan.from = run.a;
      plan.to = run.a.Translated(gp_Vec(run.u) * tHi);
      plan.boundary = hi->id;
      plan.change = -tHi;
    }
  }
  // Walls: the joints (docs/90 B-04) stay as they are.
  if (run.wall) {
    if (run.wall->pinned)
      return R::failure("The wall is pinned to the grid (its ends follow the grid's crossings): unpin it first "
                        "(unpin_from_grid), or change the grid");
    if (plan.action != "split") {
      if (const auto why = joinedEnd(plan.end == "start" ? 0 : 1)) return R::failure(*why);
      const double newStart = plan.end == "start" ? gp_Vec(run.a, plan.to).Dot(gp_Vec(run.u)) : 0.0;
      const double newEnd = plan.end == "end" ? gp_Vec(run.a, plan.to).Dot(gp_Vec(run.u)) : run.length;
      for (const auto& [name, along] : run.wall->joinedHere) {
        if (along < newStart - 1.0 || along > newEnd + 1.0)
          return R::failure("'" + name + "' is joined to the part of the wall that would go: trimming it would leave "
                            "that wall standing free. Trim '" + name + "' first, or trim less");
      }
    }
  }
  // Members: an end pinned to a grid crossing or a level stays there.
  if (run.target == "member" && run.object->gridPin) {
    const GridPin& pin = *run.object->gridPin;
    const bool startPinned = !pin.startX.empty() || !pin.startY.empty() || !pin.startLevel.empty();
    const bool endPinned = !pin.endX.empty() || !pin.endY.empty() || !pin.endLevel.empty();
    if ((plan.end == "start" && startPinned) || (plan.end == "end" && endPinned))
      return R::failure("That end of the member is pinned to the grid or a level: unpin it first (unpin_from_grid)");
  }
  if (run.target != "line" && run.length + plan.change < tolerance::kMinDimension)
    return R::failure("It would have no length left");
  return plan;
}

Result<Modeler::TrimResult> Modeler::trim(const TrimRequest& request) {
  using R = Result<TrimResult>;
  auto planned = planTrim(request);
  if (!planned) return R::failure(planned.error());
  TrimResult result{*planned, std::nullopt};
  const TrimPlan& plan = result.plan;
  auto read = readRun(document_, request);
  if (!read) return R::failure(read.error());
  const Run run = *read;
  const std::string name = request.extend ? "Extend" : "Trim";
  if (run.target == "wall") {
    MemberChange change;
    change.length = run.length + plan.change;
    change.fixedEnd = plan.end == "end" ? "start" : "end";  // the other end stays
    auto changed = changeMember(request.id, change);
    if (!changed) return R::failure(changed.error());
    return result;
  }
  if (run.target == "member") {
    Object object = *run.object;
    auto& m = std::get<LinearMember>(object.recipe.base);
    const gp_Trsf toLocal = document_.worldTransform(object).Inverted();
    (plan.end == "start" ? m.start : m.end) = plan.to.Transformed(toLocal);
    if (const Status s = commitModified(std::move(object), name); !s)
      return R::failure("The member could not be made " + std::string(request.extend ? "longer" : "shorter") + ": " +
                        s.message() + " (nothing was changed)");
    return result;
  }
  // A line.
  const gp_Trsf toLocal = document_.worldTransform(*run.object).Inverted();
  auto commitPoints = [&](Object object, const std::vector<gp_Pnt>& world) -> Status {
    std::vector<gp_Pnt> local;
    for (const gp_Pnt& q : world) local.push_back(q.Transformed(toLocal));
    object.recipe.base = PolylineCurve{local};
    return commitModified(std::move(object), name);
  };
  const std::vector<gp_Pnt>& pts = run.points;
  const std::size_t k = run.segment;
  if (plan.action == "split") {
    std::vector<gp_Pnt> head(pts.begin(), pts.begin() + static_cast<std::ptrdiff_t>(k) + 1);
    head.push_back(plan.from);
    std::vector<gp_Pnt> tail{plan.to};
    tail.insert(tail.end(), pts.begin() + static_cast<std::ptrdiff_t>(k) + 1, pts.end());
    history_.beginGroup(name);
    if (const Status s = commitPoints(*run.object, head); !s) {
      history_.abortGroup();
      return R::failure(s.message());
    }
    const Object* placed = document_.find(request.id);
    std::vector<gp_Pnt> tailLocal;
    for (const gp_Pnt& q : tail) tailLocal.push_back(q.Transformed(toLocal));
    Object part;
    part.name = uniqueName(placed ? placed->name : "Line");
    part.parent = placed ? placed->parent : ObjectId{};
    part.layer = placed ? placed->layer : "Default";
    part.transform = placed ? placed->transform : gp_Trsf();
    part.recipe.base = PolylineCurve{tailLocal};
    auto made = addObject(std::move(part), name);
    if (!made) {
      history_.abortGroup();
      return R::failure(made.error());
    }
    history_.endGroup();
    result.made = *made;
    return result;
  }
  std::vector<gp_Pnt> world = pts;
  if (plan.action == "lengthen") {
    world[plan.end == "end" ? world.size() - 1 : 0] = plan.to;
  } else if (plan.end == "end") {
    world.assign(pts.begin(), pts.begin() + static_cast<std::ptrdiff_t>(k) + 1);
    world.push_back(plan.to);
  } else {
    world.assign({plan.to});
    world.insert(world.end(), pts.begin() + static_cast<std::ptrdiff_t>(k) + 1, pts.end());
  }
  if (const Status s = commitPoints(*run.object, world); !s) return R::failure(s.message());
  return result;
}

}  // namespace sbr::doc
