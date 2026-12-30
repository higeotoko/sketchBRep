// Lane stretch (G-F, docs/lanes/stretch.md): stretch by a region (AutoCAD's STRETCH, SketchUp's move
// of the corners picked by a window).
//
// The points inside a region move by one vector; the rest stay. What lies wholly inside moves; what
// the region cuts across grows or shrinks the way its own tool would change it: a line moves its
// points, a solid or face its corners (moveVertices, Autofold), a wall its length (change_member
// {length, fixed_end}) or height, a member its end, a slab its outline corners, a dimension its end.
// Wall joints are kept as trim / extend keeps them (docs/lanes/trimedit.md): where a joint would
// part, nothing changes and the reason is given. Things whose sizes their own tool keeps (roofs,
// stairs, balconies, ...) are refused when the region cuts across them.

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>

#include "TrimWall.h"
#include "sbr/Types.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

// Modeler.cpp (lane stretch): every wall drawn by the wall tool, read once (joined: the walls' ids).
std::map<ObjectId, TrimWallInfo> stretchWallInfos(const Document& document);
const Recipe* stretchSlabCore(const Recipe& recipe);
void stretchSetSlabCore(Recipe& recipe, Recipe core);

namespace {

constexpr double kTol = 1e-3;  // mm

bool inPolygon(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const double xi = poly[i].X(), yi = poly[i].Y(), xj = poly[j].X(), yj = poly[j].Y();
    if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}

std::string kindOf(const Object& o) {
  const auto it = o.attributes.find("kind");
  return it == o.attributes.end() ? std::string() : it->second;
}

// The points of an object (world): the corners of its shapes, the points of its notes and
// dimensions; a group's contents.
std::vector<gp_Pnt> pointsOf(const Document& d, const Object& root) {
  std::vector<gp_Pnt> out;
  for (const ObjectId& id : d.subtree(root.id)) {
    const Object* o = d.find(id);
    if (!o || o->isContainer()) continue;
    const gp_Trsf w = d.worldTransform(*o);
    if (const auto* note = std::get_if<TextNote>(&o->recipe.base)) {
      out.push_back(note->position.Transformed(w));
      continue;
    }
    if (const auto* dim = std::get_if<LinearDimension>(&o->recipe.base)) {
      out.push_back(dim->start.Transformed(w));
      out.push_back(dim->end.Transformed(w));
      continue;
    }
    if (std::holds_alternative<GuideLine>(o->recipe.base) || o->shape.IsNull()) continue;
    TopTools_IndexedMapOfShape vertices;
    TopExp::MapShapes(d.worldShape(*o), TopAbs_VERTEX, vertices);
    for (int i = 1; i <= vertices.Extent(); ++i) out.push_back(BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))));
  }
  return out;
}

// A world vector in an object's own coordinates.
gp_Vec localVector(const Document& d, const Object& o, const gp_Vec& world) {
  return world.Transformed(d.worldTransform(o).Inverted());
}

// What happens to one object (besides moving whole).
struct Step {
  Modeler::StretchItem item;
  // A wall: its length (from the end kept) or height, and the openings moving with the delta.
  std::optional<double> length, height;
  std::string fixedEnd;
  std::vector<std::size_t> openingIndices;
  // A member, line, curve, dimension or slab as it will be.
  std::optional<Object> changed;
  // A solid / face / shell: its corners (world) that move.
  std::vector<gp_Pnt> corners;
};

struct WallMotion {
  bool whole = false;
  std::array<bool, 2> end{false, false};
  bool changes() const { return whole || end[0] || end[1]; }
};

struct Planned {
  Modeler::StretchPlan plan;
  std::vector<Step> steps;
  std::vector<ObjectId> whole;
};

std::string quoted(const Object& o) { return "'" + o.name + "'"; }

Planned planIn(const Document& d, const Modeler::StretchRequest& r, const std::vector<ObjectId>& candidates) {
  Planned out;
  const gp_Vec& delta = r.delta;
  const auto walls = stretchWallInfos(d);
  std::map<ObjectId, WallMotion> wallMoves;
  auto refuse = [&](const Object& o, const std::string& why) { out.plan.refused.emplace_back(o.id, quoted(o) + " " + why); };
  auto wholeItem = [&](const Object& o, const std::string& target, int points) {
    Modeler::StretchItem item;
    item.id = o.id;
    item.name = o.name;
    item.target = target;
    item.action = "move";
    item.points = points;
    out.plan.items.push_back(item);
    out.whole.push_back(o.id);
  };
  const bool level = std::abs(delta.Z()) < kTol;

  for (const ObjectId& id : candidates) {
    const Object* found = d.find(id);
    if (!found) continue;
    const Object& o = *found;
    if (!d.isVisible(o.id)) continue;
    const std::string kind = kindOf(o);
    const std::vector<gp_Pnt> pts = pointsOf(d, o);
    int n = 0;
    for (const gp_Pnt& p : pts) n += r.region.contains(p) ? 1 : 0;
    if (n == 0) continue;
    const bool all = n == static_cast<int>(pts.size());
    // Set out by their own settings, or not model geometry: left as they are.
    if (o.attributes.count("grid_axis") || o.attributes.count("grid_part") ||
        std::holds_alternative<ImageUnderlay>(o.recipe.base) || std::holds_alternative<GuideLine>(o.recipe.base)) {
      out.plan.left.push_back(o.id);
      continue;
    }
    if (o.locked) {
      refuse(o, "is locked");
      continue;
    }

    // ---- a wall drawn by the wall tool
    if (kind == "wall") {
      const auto info = walls.find(o.id);
      if (info == walls.end()) {
        if (all) wholeItem(o, "wall", n);
        else refuse(o, "is no longer the wall its tool made (its shape was edited): its length cannot be stretched");
        continue;
      }
      const TrimWallInfo& w = info->second;
      auto endPoint = [&](int k, double z) {
        const gp_Pnt p = w.start.Translated(gp_Vec(w.dir) * (k == 1 ? w.length : 0.0));
        return gp_Pnt(p.X(), p.Y(), z);
      };
      bool in[2], top[2], foot[2];
      for (int k = 0; k < 2; ++k) {
        foot[k] = r.region.contains(endPoint(k, w.z0));
        in[k] = foot[k] || r.region.contains(endPoint(k, (w.z0 + w.z1) / 2));
        top[k] = r.region.contains(endPoint(k, w.z1));
      }
      if (in[0] && in[1]) {
        if (w.pinned) {
          refuse(o, "is pinned to the grid (it follows its grid lines): unpin it first (unpin_from_grid)");
          continue;
        }
        wholeItem(o, "wall", n);
        wallMoves[o.id].whole = true;
        continue;
      }
      Step step;
      step.item.id = o.id;
      step.item.name = o.name;
      step.item.target = "wall";
      step.item.points = n;
      if (const auto openings = Modeler::openingsIn(d, o.id)) {
        for (const Modeler::OpeningInfo& op : *openings) {
          if (!r.region.contains(op.center)) continue;
          step.openingIndices.push_back(op.index);
          step.item.openings.push_back(op.id);
        }
      }
      if (in[0] || in[1]) {
        const int k = in[1] ? 1 : 0;
        const double along = delta.Dot(gp_Vec(w.dir));
        if ((delta - gp_Vec(w.dir) * along).Magnitude() > kTol) {
          refuse(o, "has one end in the region, but the move is not along the wall's line: the wall would turn. Stretch "
                    "along the wall, or take the whole wall into the region to move it");
          continue;
        }
        if (w.pinned) {
          refuse(o, "is pinned to the grid (its ends follow the grid's crossings): unpin it first (unpin_from_grid)");
          continue;
        }
        const double change = k == 1 ? along : -along;
        if (w.length + change < tolerance::kMinDimension) {
          refuse(o, "would have no length left");
          continue;
        }
        step.length = w.length + change;
        step.fixedEnd = k == 1 ? "start" : "end";
        step.item.action = "length";
        step.item.end = k == 1 ? "end" : "start";
        step.item.change = change;
        wallMoves[o.id].end[k] = true;
      } else if (top[0] && top[1] && !foot[0] && !foot[1]) {
        if (std::hypot(delta.X(), delta.Y()) > kTol) {
          refuse(o, "has its top in the region: only a move straight up or down changes a wall's height");
          continue;
        }
        const double height = (w.z1 - w.z0) + delta.Z();
        if (height < tolerance::kMinDimension) {
          refuse(o, "would have no height left");
          continue;
        }
        step.height = height;
        step.item.action = "height";
        step.item.change = delta.Z();
      } else if (!step.openingIndices.empty()) {
        step.item.action = "openings";
      } else {
        continue;  // cut across, no end inside: it stays as it is
      }
      out.steps.push_back(std::move(step));
      continue;
    }

    if (all) {
      const std::string target = kind == "slab" ? "slab"
                                 : std::holds_alternative<LinearMember>(o.recipe.base) ? "member"
                                 : std::holds_alternative<PolylineCurve>(o.recipe.base) ? "line"
                                                                                       : "object";
      wholeItem(o, target, n);
      continue;
    }

    // ---- cut across by the region
    Step step;
    step.item.id = o.id;
    step.item.name = o.name;
    step.item.points = n;
    if (std::holds_alternative<GroupNode>(o.recipe.base) || std::holds_alternative<ComponentInstance>(o.recipe.base)) {
      refuse(o, std::string("is a ") + (std::holds_alternative<GroupNode>(o.recipe.base) ? "group" : "component") +
                    " cut across by the region: open it (double-click) and stretch its contents, or take all of it in");
      continue;
    }
    if (const auto* member = std::get_if<LinearMember>(&o.recipe.base)) {
      const gp_Trsf w = d.worldTransform(o);
      const bool inA = r.region.contains(member->start.Transformed(w)), inB = r.region.contains(member->end.Transformed(w));
      if (inA == inB) continue;  // both ends out (only a side of it inside): it stays
      if (o.gridPin) {
        const GridPin& pin = *o.gridPin;
        const bool pinned = inA ? (!pin.startX.empty() || !pin.startY.empty() || !pin.startLevel.empty())
                                : (!pin.endX.empty() || !pin.endY.empty() || !pin.endLevel.empty());
        if (pinned) {
          refuse(o, "has the end in the region pinned to the grid or a level: unpin it first (unpin_from_grid)");
          continue;
        }
      }
      Object changed = o;
      auto& m = std::get<LinearMember>(changed.recipe.base);
      const double before = m.start.Distance(m.end);
      (inA ? m.start : m.end).Translate(localVector(d, o, delta));
      const double after = m.start.Distance(m.end);
      if (after < tolerance::kMinDimension) {
        refuse(o, "would have no length left");
        continue;
      }
      step.item.target = "member";
      step.item.action = "length";
      step.item.end = inA ? "start" : "end";
      step.item.change = after - before;
      step.changed = std::move(changed);
      out.steps.push_back(std::move(step));
      continue;
    }
    if (kind == "slab") {
      const Recipe* core = stretchSlabCore(o.recipe);
      const auto* polygon = core ? std::get_if<PolygonProfile>(&core->base) : nullptr;
      if (!polygon) {
        refuse(o, "is no longer the slab its tool made: its outline cannot be stretched");
        continue;
      }
      double thick = 0.0;
      if (!core->modifiers.empty())
        if (const auto* push = std::get_if<ExtrudeOp>(&core->modifiers.front())) thick = push->distance;
      const gp_Trsf w = d.worldTransform(o);
      Recipe moved = *core;
      int count = 0;
      const gp_Vec local = localVector(d, o, delta);
      for (gp_Pnt& q : std::get<PolygonProfile>(moved.base).points) {
        const gp_Pnt p = q.Transformed(w);
        if (!r.region.contains(p) && !r.region.contains(p.Translated(gp_Vec(0, 0, thick)))) continue;
        q.Translate(local);
        ++count;
      }
      if (count == 0) continue;
      if (!level) {
        refuse(o, "has part of its outline in the region: a slab's corners move level only (the slab would tilt)");
        continue;
      }
      Object changed = o;
      stretchSetSlabCore(changed.recipe, std::move(moved));
      changed.faceMaterials.clear();
      changed.hiddenEdges.clear();
      step.item.target = "slab";
      step.item.action = "points";
      step.item.points = count;
      step.changed = std::move(changed);
      out.steps.push_back(std::move(step));
      continue;
    }
    if (const auto* dim = std::get_if<LinearDimension>(&o.recipe.base)) {
      const gp_Trsf w = d.worldTransform(o);
      Object changed = o;
      auto& c = std::get<LinearDimension>(changed.recipe.base);
      const gp_Vec local = localVector(d, o, delta);
      if (r.region.contains(dim->start.Transformed(w))) c.start.Translate(local);
      if (r.region.contains(dim->end.Transformed(w))) c.end.Translate(local);
      step.item.target = "dimension";
      step.item.action = "points";
      step.item.points = 1;
      step.changed = std::move(changed);
      out.steps.push_back(std::move(step));
      continue;
    }
    if (std::holds_alternative<PolylineCurve>(o.recipe.base) || std::holds_alternative<InterpolatedCurve>(o.recipe.base)) {
      if (!o.recipe.modifiers.empty()) {
        refuse(o, "was edited after it was drawn: only lines as drawn are stretched (move it whole)");
        continue;
      }
      const gp_Trsf w = d.worldTransform(o);
      Object changed = o;
      std::vector<gp_Pnt>& points = std::holds_alternative<PolylineCurve>(changed.recipe.base)
                                        ? std::get<PolylineCurve>(changed.recipe.base).points
                                        : std::get<InterpolatedCurve>(changed.recipe.base).points;
      const gp_Vec local = localVector(d, o, delta);
      int count = 0;
      for (gp_Pnt& q : points) {
        if (!r.region.contains(q.Transformed(w))) continue;
        q.Translate(local);
        ++count;
      }
      if (count == 0) continue;
      step.item.target = std::holds_alternative<PolylineCurve>(o.recipe.base) ? "line" : "curve";
      step.item.action = "points";
      step.item.points = count;
      step.changed = std::move(changed);
      out.steps.push_back(std::move(step));
      continue;
    }
    if (std::holds_alternative<ArcCurve>(o.recipe.base)) {
      refuse(o, "is an arc: an arc is moved whole, not stretched (its bulge would no longer be read)");
      continue;
    }
    if (std::holds_alternative<TextNote>(o.recipe.base)) continue;  // its point is outside
    if (!kind.empty() && kind != "unclassified") {
      refuse(o, "is a " + kind + " cut across by the region: its sizes are kept by its own tool and a stretch would break "
                "them (roofs, stairs, balconies, foundations...). Take all of it into the region to move it, or change it "
                "with its own tool");
      continue;
    }
    // A solid, face or shell: the corners inside move.
    for (const gp_Pnt& p : pts)
      if (r.region.contains(p)) step.corners.push_back(p);
    step.item.target = "shape";
    step.item.action = "points";
    step.item.points = static_cast<int>(step.corners.size());
    out.steps.push_back(std::move(step));
  }

  for (const Step& s : out.steps) out.plan.items.push_back(s.item);

  // ---- wall joints (docs/90 B-04): every moving end's partner moves with it.
  std::map<ObjectId, const Step*> wallSteps;
  for (const Step& s : out.steps)
    if (s.item.target == "wall") wallSteps[s.item.id] = &s;
  auto nameOf = [&](const ObjectId& id) {
    const Object* o = d.find(id);
    return o ? o->name : id;
  };
  auto changes = [&](const ObjectId& id) {
    const auto it = wallMoves.find(id);
    return it != wallMoves.end() && it->second.changes();
  };
  auto alongLine = [&](const TrimWallInfo& w) {
    return (delta - gp_Vec(w.dir) * delta.Dot(gp_Vec(w.dir))).Magnitude() < kTol;
  };
  for (const auto& [id, motion] : wallMoves) {
    const TrimWallInfo& w = walls.at(id);
    const Object& o = *d.find(id);
    std::string why;
    for (int k = 0; k < 2 && why.empty(); ++k) {
      if (!(motion.whole || motion.end[k]) || w.joined[k].empty() || changes(w.joined[k])) continue;
      // Moved whole along the wall it butts against: its end stays on that wall's face.
      const auto partner = walls.find(w.joined[k]);
      if (motion.whole && partner != walls.end() && alongLine(partner->second)) continue;
      why = "has its " + std::string(k == 0 ? "start" : "end") + " joined to '" + nameOf(w.joined[k]) +
            "', which the region leaves where it is: the joint would part. Take that wall's end into the region too";
    }
    if (why.empty()) {
      double lo = 0.0, hi = w.length;
      if (motion.end[1]) hi = w.length + wallSteps.at(id)->item.change;
      if (motion.end[0]) lo = -wallSteps.at(id)->item.change;
      if (motion.whole) {
        const double a = delta.Dot(gp_Vec(w.dir));
        lo = alongLine(w) ? a : 1.0e12;  // moved off its line: nothing joined to it stays joined
        hi = alongLine(w) ? w.length + a : -1.0e12;
      }
      for (const auto& [other, along] : w.joinedHere) {
        // The walls at its corners are checked from its ends (above).
        if (changes(other) || other == w.joined[0] || other == w.joined[1]) continue;
        if (along < lo - 1.0 || along > hi + 1.0) {
          why = "has '" + nameOf(other) + "' joined to it where the wall would no longer be: take that wall's end into the "
                "region too, or stretch less";
          break;
        }
      }
    }
    if (!why.empty()) {
      out.plan.refused.emplace_back(id, quoted(o) + " " + why);
    }
  }
  return out;
}

}  // namespace

bool Modeler::StretchRegion::contains(const gp_Pnt& p) const {
  if (test) return test(p);
  if (box) {
    const gp_Pnt& a = box->first;
    const gp_Pnt& b = box->second;
    return p.X() >= std::min(a.X(), b.X()) - kTol && p.X() <= std::max(a.X(), b.X()) + kTol &&
           p.Y() >= std::min(a.Y(), b.Y()) - kTol && p.Y() <= std::max(a.Y(), b.Y()) + kTol &&
           p.Z() >= std::min(a.Z(), b.Z()) - kTol && p.Z() <= std::max(a.Z(), b.Z()) + kTol;
  }
  if (outline.size() >= 3) return p.Z() >= zMin - kTol && p.Z() <= zMax + kTol && inPolygon(outline, p.X(), p.Y());
  return false;
}

Result<Modeler::StretchPlan> Modeler::planStretch(const StretchRequest& request) const {
  using R = Result<StretchPlan>;
  if (!std::isfinite(request.delta.X()) || !std::isfinite(request.delta.Y()) || !std::isfinite(request.delta.Z()))
    return R::failure("The move must be finite");
  if (request.delta.Magnitude() < kTol) return R::failure("The move has no length: give where the points go");
  if (!request.region.test && !request.region.box && request.region.outline.size() < 3)
    return R::failure("Give the region: a box (min, max) or an outline of three points or more");
  std::vector<ObjectId> candidates;
  if (request.ids.empty()) {
    for (const Object& o : document_.objects())
      if (o.parent == activeGroup_) candidates.push_back(o.id);
  } else {
    for (const ObjectId& id : request.ids)
      if (!document_.find(id)) return R::failure("Object not found: " + id);
    candidates = topmost(request.ids);
  }
  Planned planned = planIn(document_, request, candidates);
  if (planned.plan.items.empty() && planned.plan.refused.empty())
    return R::failure("Nothing to stretch: no point of anything that can be stretched lies inside the region");
  return planned.plan;
}

Result<Modeler::StretchPlan> Modeler::stretchRegion(const StretchRequest& request) {
  using R = Result<StretchPlan>;
  auto checked = planStretch(request);
  if (!checked) return checked;
  if (!checked->refused.empty()) {
    std::string why = checked->refused.front().second;
    if (checked->refused.size() > 1) why += " (and " + std::to_string(checked->refused.size() - 1) + " more)";
    return R::failure(why + "; nothing was changed");
  }
  std::vector<ObjectId> candidates;
  if (request.ids.empty()) {
    for (const Object& o : document_.objects())
      if (o.parent == activeGroup_) candidates.push_back(o.id);
  } else {
    candidates = topmost(request.ids);
  }
  const Planned planned = planIn(document_, request, candidates);
  // Joints are kept by the plan itself (each moving end's partner moves with it): the moves and
  // length changes must not carry the walls at their corners along a second time.
  const bool keep = keepWallJoins_;
  keepWallJoins_ = false;
  struct Restore {
    bool& flag;
    bool was;
    ~Restore() { flag = was; }
  } restore{keepWallJoins_, keep};
  const std::string name = "Stretch";
  // Lane guide2: the frame's parts are in the region or not as the person drew it; the openings take none along.
  struct Alone {
    int& n;
    explicit Alone(int& d) : n(d) { ++n; }
    ~Alone() { --n; }
  } alone(followDepth_);
  history_.beginGroup(name);
  auto fail = [&](const std::string& who, const std::string& why) {
    history_.abortGroup();
    return R::failure("'" + who + "' could not be stretched: " + why + " (nothing was changed)");
  };
  if (!planned.whole.empty()) {
    gp_Trsf t;
    t.SetTranslation(request.delta);
    if (const Status s = transform(planned.whole, t, name); !s) return fail("the objects wholly inside", s.message());
  }
  for (const Step& step : planned.steps) {
    const StretchItem& item = step.item;
    auto moveOpenings = [&]() -> Status {
      for (std::size_t index : step.openingIndices)
        if (const Status s = moveOpening(item.id, index, request.delta); !s) return s;
      return Status::success();
    };
    if (item.target == "wall") {
      const bool openingsFirst = item.change < 0;
      if (openingsFirst)
        if (const Status s = moveOpenings(); !s) return fail(item.name, s.message());
      if (step.length || step.height) {
        MemberChange change;
        change.length = step.length;
        change.height = step.height;
        if (step.length) change.fixedEnd = step.fixedEnd;
        if (const auto changed = changeMember(item.id, change); !changed) return fail(item.name, changed.error());
      }
      if (!openingsFirst)
        if (const Status s = moveOpenings(); !s) return fail(item.name, s.message());
      continue;
    }
    if (step.changed) {
      if (const Status s = commitModified(*step.changed, name); !s) return fail(item.name, s.message());
      continue;
    }
    if (!step.corners.empty())
      if (const Status s = reshapeVertices(item.id, step.corners, request.delta, true, name); !s)
        return fail(item.name, s.message());
  }
  history_.endGroup();
  return planned.plan;
}

}  // namespace sbr::doc
