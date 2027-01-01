#include "sbr/snap/Inference.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <functional>

#include <BRepAdaptor_Curve.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <BRepGProp_Face.hxx>
#include <BRep_Tool.hxx>
#include <ElCLib.hxx>
#include <gp_Circ.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <gp_Lin.hxx>

#include "sbr/Types.h"

namespace sbr::snap {

const char* toString(SnapKind kind) {
  switch (kind) {
    case SnapKind::None: return "None";
    case SnapKind::Endpoint: return "Endpoint";
    case SnapKind::Midpoint: return "Midpoint";
    case SnapKind::OnEdge: return "On Edge";
    case SnapKind::OnFace: return "On Face";
    case SnapKind::Origin: return "Origin";
    case SnapKind::AxisX: return "On Red Axis";
    case SnapKind::AxisY: return "On Green Axis";
    case SnapKind::AxisZ: return "On Blue Axis";
    case SnapKind::Locked: return "Locked";
    case SnapKind::Parallel: return "Parallel";
    case SnapKind::Perpendicular: return "Perpendicular";
    case SnapKind::FromPoint: return "From Point";
    case SnapKind::WorkPlane: return "On Plane";
    case SnapKind::Intersection: return "Intersection";
    case SnapKind::GridPoint: return "Grid";
    case SnapKind::Center: return "Center";
    case SnapKind::ApparentIntersection: return "Apparent Intersection";
    case SnapKind::Extension: return "Extension";
    case SnapKind::PerpendicularFoot: return "Perpendicular Foot";
    case SnapKind::Tangent: return "Tangent";
  }
  return "None";
}

// Lane snaps (docs/lanes/snaps.md).
namespace {
constexpr const char* kToggleIds[kSnapToggleCount] = {
    "endpoint", "midpoint", "center", "intersection", "extension", "perpendicular_foot", "tangent", "on_edge",
    "on_face", "axis", "parallel", "perpendicular", "guide", "grid", "origin"};
}  // namespace

const char* toggleId(SnapToggle toggle) {
  const int i = static_cast<int>(toggle);
  return i >= 0 && i < kSnapToggleCount ? kToggleIds[i] : "";
}

std::optional<SnapToggle> toggleFromId(const std::string& id) {
  for (int i = 0; i < kSnapToggleCount; ++i)
    if (id == kToggleIds[i]) return static_cast<SnapToggle>(i);
  return std::nullopt;
}

std::optional<SnapToggle> toggleOf(const SnapResult& r) {
  const bool guide = r.shapeIndex < 0;  // guides carry no shape
  switch (r.kind) {
    case SnapKind::Endpoint: return SnapToggle::Endpoint;
    case SnapKind::Midpoint: return SnapToggle::Midpoint;
    case SnapKind::Center: return SnapToggle::Center;
    case SnapKind::Intersection: return guide ? SnapToggle::Guide : SnapToggle::Intersection;
    case SnapKind::ApparentIntersection: return SnapToggle::Intersection;
    case SnapKind::Extension: return SnapToggle::Extension;
    case SnapKind::PerpendicularFoot: return SnapToggle::PerpendicularFoot;
    case SnapKind::Tangent: return SnapToggle::Tangent;
    case SnapKind::OnEdge: return guide ? SnapToggle::Guide : SnapToggle::OnEdge;
    case SnapKind::OnFace: return SnapToggle::OnFace;
    case SnapKind::AxisX:
    case SnapKind::AxisY:
    case SnapKind::AxisZ:
    case SnapKind::FromPoint: return SnapToggle::Axis;
    case SnapKind::Parallel: return SnapToggle::Parallel;
    case SnapKind::Perpendicular: return SnapToggle::Perpendicular;
    case SnapKind::GridPoint: return SnapToggle::Grid;
    case SnapKind::Origin: return SnapToggle::Origin;
    case SnapKind::None:
    case SnapKind::Locked:
    case SnapKind::WorkPlane: break;
  }
  return std::nullopt;
}

gp_Pnt closestPointOnLineToRay(const gp_Pnt& p, const gp_Dir& dir, const Ray& ray) {
  // Closest points between two lines; returns the point on (p, dir).
  const gp_Vec u(dir);
  const gp_Vec v(ray.direction);
  const gp_Vec w(ray.origin, p);
  const double b = u.Dot(v);
  const double d = u.Dot(w);
  const double e = v.Dot(w);
  const double denom = 1.0 - b * b;  // |u| = |v| = 1
  if (std::abs(denom) < 1e-12) return p;
  const double s = (b * e - d) / denom;
  return p.Translated(u * s);
}

struct InferenceEngine::EdgeEntry {
  int shapeIndex = 0;
  TopoDS_Edge edge;
  bool isLine = false;
  gp_Pnt a, b;                 // ends of straight edges
  std::vector<gp_Pnt> samples; // samples of curved edges
  // Lane snaps: a circle / arc (for tangents) and its parameter range.
  std::optional<gp_Circ> circle;
  double first = 0.0, last = 0.0;
};

// Index data of one shape. The face intersector is built on first use, and
// only for shapes whose bounds the sight line or ray actually crosses.
struct InferenceEngine::Slot {
  struct PointEntry {
    gp_Pnt point;
    SnapKind kind;
    int shapeIndex;
    // docs/260: a midpoint's edge ends (to leave out the midpoints of edges short on the screen).
    gp_Pnt a, b;
  };
  bool alive = false;
  int shapeIndex = -1;
  TopoDS_Shape shape;
  Bnd_Box box;
  // Points and edges are indexed when a query first reaches the shape:
  // thousands of objects added at once (opening a file, a large copy) only
  // get their boxes until the cursor comes near them.
  mutable bool indexed = false;
  mutable std::vector<PointEntry> points;
  mutable std::vector<EdgeEntry> edges;
  mutable std::unique_ptr<IntCurvesFace_ShapeIntersector> intersector;

  void ensureIndexed() const;

  IntCurvesFace_ShapeIntersector& faces() const {
    if (!intersector) {
      intersector = std::make_unique<IntCurvesFace_ShapeIntersector>();
      intersector->Load(shape, 1e-6);
    }
    return *intersector;
  }

  // Lane guispeed1: each face with its own box, for the sight lines (isVisible): every face of a wall was asked for every
  // point tried under the cursor, a roof's and the ground's too (40 ms for each move of the mouse on 例題H).
  struct FaceEntry {
    Bnd_Box box;
    TopoDS_Shape face;
    std::unique_ptr<IntCurvesFace_ShapeIntersector> intersector;
  };
  mutable bool facesIndexed = false;
  mutable std::vector<FaceEntry> faceEntries;
  std::vector<FaceEntry>& eachFace() const {
    if (!facesIndexed) {
      facesIndexed = true;
      for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
        FaceEntry entry;
        entry.face = e.Current();
        // Round the surface itself (not the drawn triangles), and a little over: a face is left out only if the line is clear of it.
        BRepBndLib::Add(entry.face, entry.box, Standard_False);
        entry.box.Enlarge(1.0);
        faceEntries.push_back(std::move(entry));
      }
    }
    return faceEntries;
  }
};

// Bounding volume hierarchy over the slots' boxes, rebuilt lazily after
// changes, so a query visits only shapes near the cursor or the ray
// (performance step 3) instead of every shape in the model.
struct BvhNode {
  Bnd_Box box;
  int left = -1, right = -1;  // children; -1 = leaf
  std::size_t first = 0, count = 0;  // leaf range in Cache::order
};

struct InferenceEngine::Cache {
  std::vector<Slot> slots;
  std::vector<std::size_t> freeSlots;
  std::unordered_map<std::string, std::size_t> byKey;

  std::vector<BvhNode> nodes;
  std::vector<std::size_t> order;      // slot indices, grouped by leaf
  std::vector<std::size_t> unbounded;  // live slots without a box: always visited
  bool bvhDirty = true;
  std::size_t coverSlot = static_cast<std::size_t>(-1), coverFace = 0;  // lane guispeed1: the face that hid a point last (isVisible)

  void buildBvh() {
    bvhDirty = false;
    nodes.clear();
    order.clear();
    unbounded.clear();
    for (std::size_t i = 0; i < slots.size(); ++i) {
      if (!slots[i].alive) continue;
      (slots[i].box.IsVoid() ? unbounded : order).push_back(i);
    }
    if (!order.empty()) build(0, order.size());
  }

  int build(std::size_t first, std::size_t last) {
    const int index = static_cast<int>(nodes.size());
    nodes.emplace_back();
    Bnd_Box box;
    for (std::size_t i = first; i < last; ++i) box.Add(slots[order[i]].box);
    nodes[index].box = box;
    constexpr std::size_t kLeafSize = 8;
    if (last - first <= kLeafSize) {
      nodes[index].first = first;
      nodes[index].count = last - first;
      return index;
    }
    // Split at the median along the longest axis of the box.
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    const double ext[3] = {x1 - x0, y1 - y0, z1 - z0};
    const int axis = ext[0] >= ext[1] && ext[0] >= ext[2] ? 0 : (ext[1] >= ext[2] ? 1 : 2);
    auto centre = [&](std::size_t slot) {
      double a0, b0, c0, a1, b1, c1;
      slots[slot].box.Get(a0, b0, c0, a1, b1, c1);
      return axis == 0 ? a0 + a1 : axis == 1 ? b0 + b1 : c0 + c1;
    };
    const std::size_t mid = first + (last - first) / 2;
    std::nth_element(order.begin() + static_cast<std::ptrdiff_t>(first), order.begin() + static_cast<std::ptrdiff_t>(mid),
                     order.begin() + static_cast<std::ptrdiff_t>(last),
                     [&](std::size_t a, std::size_t b) { return centre(a) < centre(b); });
    const int left = build(first, mid);
    const int right = build(mid, last);
    nodes[index].left = left;
    nodes[index].right = right;
    return index;
  }

  using Slots = std::vector<std::reference_wrapper<const Slot>>;
  // Live slots whose box the line passes through / that may lie under the
  // cursor (defined below).
  Slots along(const gp_Lin& line);
  Slots nearCursor(const SnapQuery& q, double tolerance);

  // Visits the live slots whose box passes `test` (also applied to nodes).
  template <typename Test, typename Visit>
  void query(const Test& test, const Visit& visit) {
    if (bvhDirty) buildBvh();
    for (std::size_t i : unbounded) visit(slots[i]);
    if (nodes.empty()) return;
    std::vector<int> stack{0};
    while (!stack.empty()) {
      const BvhNode& node = nodes[static_cast<std::size_t>(stack.back())];
      stack.pop_back();
      if (!test(node.box)) continue;
      if (node.left < 0) {
        for (std::size_t i = node.first; i < node.first + node.count; ++i) visit(slots[order[i]]);
      } else {
        stack.push_back(node.left);
        stack.push_back(node.right);
      }
    }
  }
};

namespace {

// Could the cursor (with `tolerance` pixels) be over something in `box`?
// Conservative: boxes reaching behind the viewer are never rejected.
bool nearCursor(const Bnd_Box& box, const SnapQuery& q, double tolerance) {
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  double minX = 1e300, minY = 1e300, maxX = -1e300, maxY = -1e300;
  const gp_Vec forward(q.viewDirection.value_or(q.ray.direction));
  for (int k = 0; k < 8; ++k) {
    const gp_Pnt c(k & 1 ? x1 : x0, k & 2 ? y1 : y0, k & 4 ? z1 : z0);
    if (gp_Vec(q.ray.origin, c).Dot(forward) <= 1e-6) return true;
    const ScreenPoint p = q.project(c);
    minX = std::min(minX, p.x);
    maxX = std::max(maxX, p.x);
    minY = std::min(minY, p.y);
    maxY = std::max(maxY, p.y);
  }
  return q.cursor.x >= minX - tolerance && q.cursor.x <= maxX + tolerance && q.cursor.y >= minY - tolerance &&
         q.cursor.y <= maxY + tolerance;
}

}  // namespace

InferenceEngine::Cache::Slots InferenceEngine::Cache::along(const gp_Lin& line) {
  Slots out;
  query([&](const Bnd_Box& b) { return b.IsVoid() || !b.IsOut(line); },
        [&](const Slot& slot) { out.emplace_back(slot); });
  return out;
}

InferenceEngine::Cache::Slots InferenceEngine::Cache::nearCursor(const SnapQuery& q, double tolerance) {
  Slots out;
  query([&](const Bnd_Box& b) { return b.IsVoid() || snap::nearCursor(b, q, tolerance); },
        [&](const Slot& slot) { out.emplace_back(slot); });
  return out;
}

namespace {

template <typename Slot>
void indexShape(Slot& slot, const TopoDS_Shape& shape, int shapeIndex) {
  slot = Slot{};
  slot.alive = true;
  slot.shapeIndex = shapeIndex;
  slot.shape = shape;
  BRepBndLib::Add(shape, slot.box);
  slot.box.Enlarge(1.0);
}

template <typename Slot>
void indexPointsAndEdges(const Slot& slot) {
  const TopoDS_Shape& shape = slot.shape;
  const int shapeIndex = slot.shapeIndex;
  TopTools_IndexedMapOfShape vertices;
  TopExp::MapShapes(shape, TopAbs_VERTEX, vertices);
  for (int i = 1; i <= vertices.Extent(); ++i) {
    slot.points.push_back({BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))), SnapKind::Endpoint, shapeIndex});
  }
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(shape, TopAbs_EDGE, edges);
  for (int i = 1; i <= edges.Extent(); ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edges(i));
    if (BRep_Tool::Degenerated(edge)) continue;
    BRepAdaptor_Curve curve(edge);
    const double f = curve.FirstParameter();
    const double l = curve.LastParameter();
    slot.points.push_back({curve.Value(0.5 * (f + l)), SnapKind::Midpoint, shapeIndex, curve.Value(f), curve.Value(l)});
    typename decltype(slot.edges)::value_type entry;
    entry.shapeIndex = shapeIndex;
    entry.edge = edge;
    entry.isLine = curve.GetType() == GeomAbs_Line;
    entry.a = curve.Value(f);
    entry.b = curve.Value(l);
    if (!entry.isLine) {
      constexpr int kSamples = 64;
      for (int k = 0; k <= kSamples; ++k) entry.samples.push_back(curve.Value(f + (l - f) * k / kSamples));
    }
    // Lane snaps: the centre of a circle / arc / ellipse (once per centre).
    std::optional<gp_Pnt> centre;
    if (curve.GetType() == GeomAbs_Circle) {
      entry.circle = curve.Circle();
      entry.first = f;
      entry.last = l;
      centre = curve.Circle().Location();
    } else if (curve.GetType() == GeomAbs_Ellipse) {
      centre = curve.Ellipse().Location();
    }
    if (centre && std::none_of(slot.points.begin(), slot.points.end(), [&](const auto& pe) {
          return pe.kind == SnapKind::Center && pe.point.Distance(*centre) < 1e-6;
        })) {
      slot.points.push_back({*centre, SnapKind::Center, shapeIndex});
    }
    slot.edges.push_back(std::move(entry));
  }
}

}  // namespace

bool InferenceEngine::isClipped(const gp_Pnt& p) const {
  if (!clip_) return false;
  return gp_Vec(clip_->Location(), p).Dot(gp_Vec(clip_->Axis().Direction())) > 1e-3;
}

bool InferenceEngine::isVisible(const gp_Pnt& p, const Ray& ray) const {
  if (isClipped(p)) return false;
  if (gp_Vec(ray.origin, p).Dot(gp_Vec(ray.direction)) < -tolerance::kLinear) return false;
  if (!cache_ || seeThrough_) return true;
  // Sight line from the viewer (ray origin: eye, or far behind the near
  // plane for orthographic views) to the point.
  const gp_Vec v(ray.origin, p);
  const double length = v.Magnitude();
  if (length < 1e-9) return true;
  const gp_Lin sight(ray.origin, gp_Dir(v));
  constexpr double kDepthTolerance = 0.5;  // mm: faces through p do not hide it
  // Lane guispeed1: a face whose box the line misses, or that is all beyond the point or behind the eye, hides nothing of it.
  const gp_XYZ& way = sight.Direction().XYZ();
  const auto clear = [&](const Bnd_Box& box) {
    if (box.IsVoid()) return false;  // not known: asked
    if (box.IsOut(sight)) return true;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    const gp_XYZ& eye = sight.Location().XYZ();
    const auto along = [&](double lo, double hi, double from, double part) { return std::pair((lo - from) * part, (hi - from) * part); };
    double nearest = 0, furthest = 0;
    for (const auto& [a, b] : {along(x0, x1, eye.X(), way.X()), along(y0, y1, eye.Y(), way.Y()), along(z0, z1, eye.Z(), way.Z())})
      nearest += std::min(a, b), furthest += std::max(a, b);
    return nearest > length || furthest < 0.0;
  };
  const auto hides = [&](Slot::FaceEntry& face) {
    if (clear(face.box)) return false;
    if (!face.intersector) {
      face.intersector = std::make_unique<IntCurvesFace_ShapeIntersector>();
      face.intersector->Load(face.face, 1e-6);
    }
    IntCurvesFace_ShapeIntersector& intersector = *face.intersector;
    if (!clip_) {
      intersector.PerformNearest(sight, 0.0, length - kDepthTolerance);
      return intersector.IsDone() && intersector.NbPnt() > 0;
    }
    // With a section, faces cut away do not hide anything.
    intersector.Perform(sight, 0.0, length - kDepthTolerance);
    if (!intersector.IsDone()) return false;
    for (int i = 1; i <= intersector.NbPnt(); ++i)
      if (!isClipped(intersector.Pnt(i))) return true;
    return false;
  };
  // The points tried one after the other lie close together: what hid the last one is asked first (as it is now).
  Cache& c = *cache_;
  if (c.coverSlot < c.slots.size() && c.slots[c.coverSlot].alive) {
    auto& faces = c.slots[c.coverSlot].eachFace();
    if (c.coverFace < faces.size() && hides(faces[c.coverFace])) return false;
  }
  for (const Slot& slot : c.along(sight)) {
    auto& faces = slot.eachFace();
    for (std::size_t i = 0; i < faces.size(); ++i) {
      if (!hides(faces[i])) continue;
      c.coverSlot = static_cast<std::size_t>(&slot - c.slots.data());
      c.coverFace = i;
      return false;
    }
  }
  return true;
}

void InferenceEngine::Slot::ensureIndexed() const {
  if (indexed) return;
  indexed = true;
  indexPointsAndEdges(*this);
}

void InferenceEngine::setShapes(const std::vector<TopoDS_Shape>& shapes) {
  cache_ = std::make_shared<Cache>();
  cache_->slots.resize(shapes.size());
  for (std::size_t i = 0; i < shapes.size(); ++i) {
    if (!shapes[i].IsNull()) indexShape(cache_->slots[i], shapes[i], static_cast<int>(i));
  }
  cache_->bvhDirty = true;
  guidePointsDirty_ = true;
}

void InferenceEngine::setShape(const std::string& key, const TopoDS_Shape& shape) {
  if (shape.IsNull()) {
    removeShape(key);
    return;
  }
  if (!cache_) cache_ = std::make_shared<Cache>();
  Cache& c = *cache_;
  std::size_t slot;
  if (const auto it = c.byKey.find(key); it != c.byKey.end()) {
    slot = it->second;
  } else if (!c.freeSlots.empty()) {
    slot = c.freeSlots.back();
    c.freeSlots.pop_back();
  } else {
    slot = c.slots.size();
    c.slots.emplace_back();
  }
  c.byKey[key] = slot;
  indexShape(c.slots[slot], shape, static_cast<int>(slot));
  c.bvhDirty = true;
  guidePointsDirty_ = true;
}

void InferenceEngine::removeShape(const std::string& key) {
  if (!cache_) return;
  Cache& c = *cache_;
  const auto it = c.byKey.find(key);
  if (it == c.byKey.end()) return;
  c.slots[it->second] = Slot{};
  c.freeSlots.push_back(it->second);
  c.byKey.erase(it);
  c.bvhDirty = true;
  guidePointsDirty_ = true;
}

std::size_t InferenceEngine::shapeCount() const {
  if (!cache_) return 0;
  std::size_t n = 0;
  for (const Slot& slot : cache_->slots) n += slot.alive;
  return n;
}

void InferenceEngine::setGuides(const std::vector<gp_Lin>& guides) {
  if (!cache_) cache_ = std::make_shared<Cache>();  // guides snap without any shape
  guides_ = guides;
  guidePointsDirty_ = true;
}

namespace {
// Crossing point of the line (p, u) with (q, v) as parameters along each,
// or nothing when they are parallel or skew.
std::optional<std::pair<double, double>> crossing(const gp_Pnt& p, const gp_Dir& u, const gp_Pnt& q,
                                                  const gp_Dir& v) {
  const gp_Vec uv(u), vv(v), w(q, p);
  const double b = uv.Dot(vv);
  const double denom = 1.0 - b * b;
  if (std::abs(denom) < 1e-12) return std::nullopt;
  const double d = uv.Dot(w), e = vv.Dot(w);
  const double s = (b * e - d) / denom;
  const double t = (e - b * d) / denom;
  if (p.Translated(uv * s).Distance(q.Translated(vv * t)) > tolerance::kLinear) return std::nullopt;
  return std::make_pair(s, t);
}
}  // namespace

void InferenceEngine::rebuildGuidePoints() const {
  guidePointsDirty_ = false;
  guidePoints_.clear();
  guideCrossings_.clear();
  for (std::size_t i = 0; i < guides_.size(); ++i) {
    const gp_Lin& g = guides_[i];
    for (std::size_t j = i + 1; j < guides_.size(); ++j) {
      const gp_Lin& h = guides_[j];
      if (auto c = crossing(g.Location(), g.Direction(), h.Location(), h.Direction())) {
        guidePoints_.push_back(g.Location().Translated(gp_Vec(g.Direction()) * c->first));
        guideCrossings_.push_back(guidePoints_.back());
      }
    }
    if (!cache_) continue;
    // Only shapes whose box the guide passes through can cross it.
    for (const Slot& slot : cache_->along(g)) {
      slot.ensureIndexed();
      for (const EdgeEntry& e : slot.edges) {
      if (!e.isLine) continue;
      const gp_Vec ab(e.a, e.b);
      const double len = ab.Magnitude();
      if (len < 1e-9) continue;
      auto c = crossing(g.Location(), g.Direction(), e.a, gp_Dir(ab));
      if (!c || c->second < -tolerance::kLinear || c->second > len + tolerance::kLinear) continue;
      guidePoints_.push_back(g.Location().Translated(gp_Vec(g.Direction()) * c->first));
      }
    }
  }
}

namespace {

double screenDistance(const Projector& project, const gp_Pnt& p, const ScreenPoint& cursor) {
  const ScreenPoint s = project(p);
  return std::hypot(s.x - cursor.x, s.y - cursor.y);
}

SnapKind axisKind(int axis) {
  return axis == 0 ? SnapKind::AxisX : (axis == 1 ? SnapKind::AxisY : SnapKind::AxisZ);
}

std::optional<gp_Pnt> intersectPlane(const Ray& ray, const gp_Pln& plane) {
  const gp_Dir n = plane.Axis().Direction();
  const double denom = gp_Vec(ray.direction).Dot(gp_Vec(n));
  if (std::abs(denom) < 1e-9) return std::nullopt;
  const double t = gp_Vec(ray.origin, plane.Location()).Dot(gp_Vec(n)) / denom;
  if (t < 0) return std::nullopt;
  return ray.origin.Translated(gp_Vec(ray.direction) * t);
}

// C9-1: the grid node nearest to p (p brought onto the grid's plane).
gp_Pnt nearestNode(const SnapQuery::Grid& g, const gp_Pnt& p) {
  const gp_Vec v(g.frame.Location(), p);
  const double u = std::round(v.Dot(gp_Vec(g.frame.XDirection())) / g.pitch) * g.pitch;
  const double w = std::round(v.Dot(gp_Vec(g.frame.YDirection())) / g.pitch) * g.pitch;
  return g.frame.Location().Translated(gp_Vec(g.frame.XDirection()) * u + gp_Vec(g.frame.YDirection()) * w);
}

// A candidate that came from a guide (not from a shape): guides carry no shape index.
bool fromGuide(const SnapResult& r) {
  return r.shapeIndex < 0 && (r.kind == SnapKind::Intersection || r.kind == SnapKind::OnEdge);
}

}  // namespace

// Lane snaps: empty lists for the kinds turned off (no copies of the real ones).
const std::vector<gp_Pnt> kNoPoints;
const std::vector<gp_Lin> kNoLines;
const std::vector<InferenceEngine::EdgeEntry>& InferenceEngine::noEdges() {
  static const std::vector<EdgeEntry> none;
  return none;
}

// Lane snaps: points on the edges passing near the cursor: where two straight edges cross (really, or on the screen
// only: then on the nearer one), the foot of the perpendicular from the anchor, where a line from the anchor
// touches a circle. Scored as the point candidates are (distance on the screen + a small bias: corners first).
void InferenceEngine::addEdgePoints(const SnapQuery& q, const std::vector<std::reference_wrapper<const Slot>>& nearby,
                                    std::vector<std::pair<double, SnapResult>>& out) const {
  const SnapFilter& f = q.filter;
  const bool crossings = f.on(SnapToggle::Intersection);
  const bool feet = q.anchor && f.on(SnapToggle::PerpendicularFoot);
  const bool tangents = q.anchor && f.on(SnapToggle::Tangent);
  if (!crossings && !feet && !tangents) return;
  const double tol = q.pixelTolerance;
  struct Near {
    const EdgeEntry* e;
    int shapeIndex;
  };
  std::vector<Near> lines, circles;
  for (const Slot& slot : nearby) {
    for (const EdgeEntry& e : slot.edges) {
      if (e.isLine) {
        const gp_Vec ab(e.a, e.b);
        const double len = ab.Magnitude();
        if (len < 1e-9) continue;
        const gp_Dir dir(ab);
        const double t = std::clamp(gp_Vec(e.a, closestPointOnLineToRay(e.a, dir, q.ray)).Dot(gp_Vec(dir)), 0.0, len);
        if (screenDistance(q.project, e.a.Translated(gp_Vec(dir) * t), q.cursor) < tol) lines.push_back({&e, slot.shapeIndex});
      } else if (e.circle && tangents) {
        for (const gp_Pnt& s : e.samples) {
          if (screenDistance(q.project, s, q.cursor) < 2.0 * tol) {
            circles.push_back({&e, slot.shapeIndex});
            break;
          }
        }
      }
    }
  }
  const auto add = [&](SnapKind kind, const gp_Pnt& p, int shapeIndex, double bias, bool towardsAnchor) {
    const double d = screenDistance(q.project, p, q.cursor);
    if (d >= tol) return;
    SnapResult r;
    r.kind = kind;
    r.point = p;
    r.shapeIndex = shapeIndex;
    if (towardsAnchor && q.anchor && q.anchor->Distance(p) > 1e-6) r.axis = gp_Dir(gp_Vec(*q.anchor, p));
    out.emplace_back(d + bias, r);
  };
  const auto isEnd = [](const EdgeEntry& e, const gp_Pnt& p) { return p.Distance(e.a) < 1e-6 || p.Distance(e.b) < 1e-6; };
  if (crossings) {
    const std::size_t n = std::min<std::size_t>(lines.size(), 48);
    for (std::size_t i = 0; i < n; ++i) {
      for (std::size_t j = i + 1; j < n; ++j) {
        const EdgeEntry& e1 = *lines[i].e;
        const EdgeEntry& e2 = *lines[j].e;
        const gp_Vec v1(e1.a, e1.b), v2(e2.a, e2.b);
        const double l1 = v1.Magnitude(), l2 = v2.Magnitude();
        if (gp_Dir(v1).IsParallel(gp_Dir(v2), 1e-9)) continue;
        if (const auto c = crossing(e1.a, gp_Dir(v1), e2.a, gp_Dir(v2))) {
          if (c->first < -1e-6 || c->first > l1 + 1e-6 || c->second < -1e-6 || c->second > l2 + 1e-6) continue;
          const gp_Pnt p = e1.a.Translated(gp_Vec(gp_Dir(v1)) * c->first);
          if (isEnd(e1, p) || isEnd(e2, p)) continue;  // a corner: the endpoint is offered already
          add(SnapKind::Intersection, p, lines[i].shapeIndex, 0.25, false);
          continue;
        }
        // Crossing on the screen only (one passes in front of the other): the point on the nearer edge.
        const ScreenPoint a0 = q.project(e1.a), a1 = q.project(e1.b), b0 = q.project(e2.a), b1 = q.project(e2.b);
        const double rx = a1.x - a0.x, ry = a1.y - a0.y, sx = b1.x - b0.x, sy = b1.y - b0.y;
        const double den = rx * sy - ry * sx;
        if (std::abs(den) < 1e-9) continue;
        const double s = ((b0.x - a0.x) * sy - (b0.y - a0.y) * sx) / den;
        const double t = ((b0.x - a0.x) * ry - (b0.y - a0.y) * rx) / den;
        if (s <= 1e-6 || s >= 1 - 1e-6 || t <= 1e-6 || t >= 1 - 1e-6) continue;
        const gp_Pnt p1 = e1.a.Translated(v1 * s), p2 = e2.a.Translated(v2 * t);
        const gp_Vec forward(q.viewDirection.value_or(q.ray.direction));
        const bool firstNearer = gp_Vec(q.ray.origin, p1).Dot(forward) <= gp_Vec(q.ray.origin, p2).Dot(forward);
        add(SnapKind::ApparentIntersection, firstNearer ? p1 : p2, lines[firstNearer ? i : j].shapeIndex, 0.35, false);
      }
    }
  }
  if (feet) {
    for (const Near& n : lines) {
      const EdgeEntry& e = *n.e;
      const gp_Vec ab(e.a, e.b);
      const double len = ab.Magnitude();
      const gp_Dir dir(ab);
      const double t = gp_Vec(e.a, *q.anchor).Dot(gp_Vec(dir));
      if (t < -1e-6 || t > len + 1e-6) continue;
      const gp_Pnt foot = e.a.Translated(gp_Vec(dir) * t);
      if (foot.Distance(*q.anchor) < 1e-6) continue;  // the anchor is on the edge's line
      add(SnapKind::PerpendicularFoot, foot, n.shapeIndex, 0.75, true);
    }
  }
  if (tangents) {
    for (const Near& n : circles) {
      const EdgeEntry& e = *n.e;
      const gp_Circ& c = *e.circle;
      const gp_Dir normal = c.Axis().Direction();
      gp_Vec w(c.Location(), *q.anchor);
      w -= gp_Vec(normal) * w.Dot(gp_Vec(normal));  // the anchor brought into the circle's plane
      const double d = w.Magnitude(), r = c.Radius();
      if (d <= r + 1e-6) continue;  // inside or on the circle: no tangent
      const gp_Vec u = w / d;
      const gp_Vec v = gp_Vec(normal).Crossed(u);
      const double cosA = r / d, sinA = std::sqrt(std::max(0.0, 1 - cosA * cosA));
      for (const double sign : {1.0, -1.0}) {
        const gp_Pnt p = c.Location().Translated(u * (r * cosA) + v * (sign * r * sinA));
        double param = ElCLib::Parameter(c, p);
        while (param < e.first - 1e-9) param += 2 * M_PI;
        if (param > e.last + 1e-9) continue;  // not on this arc
        add(SnapKind::Tangent, p, n.shapeIndex, 0.75, true);
      }
    }
  }
}

// Lane snaps: on the line of a straight edge, beyond the end the cursor paused on (a tracked point).
std::optional<SnapResult> InferenceEngine::extensionSnap(const SnapQuery& q) const {
  if (!q.filter.on(SnapToggle::Extension) || !q.snapToGeometry || !cache_ || q.trackedPoints.empty()) return std::nullopt;
  double best = q.pixelTolerance;
  std::optional<SnapResult> out;
  for (const gp_Pnt& tracked : q.trackedPoints) {
    cache_->query([&](const Bnd_Box& box) { return box.IsVoid() || !box.IsOut(tracked); },
                  [&](const Slot& slot) {
                    slot.ensureIndexed();
                    for (const EdgeEntry& e : slot.edges) {
                      if (!e.isLine) continue;
                      gp_Pnt from, end;
                      if (e.b.Distance(tracked) < 1e-6) {
                        from = e.a;
                        end = e.b;
                      } else if (e.a.Distance(tracked) < 1e-6) {
                        from = e.b;
                        end = e.a;
                      } else {
                        continue;
                      }
                      const gp_Vec v(from, end);
                      if (v.Magnitude() < 1e-9) continue;
                      const gp_Dir dir(v);
                      const gp_Pnt p = closestPointOnLineToRay(end, dir, q.ray);
                      if (gp_Vec(end, p).Dot(gp_Vec(dir)) < 1e-6) continue;  // beyond the end only
                      const double d = screenDistance(q.project, p, q.cursor);
                      if (d >= best) continue;
                      best = d;
                      SnapResult r;
                      r.kind = SnapKind::Extension;
                      r.point = p;
                      r.referencePoint = end;
                      r.edgeDirection = dir;
                      r.shapeIndex = slot.shapeIndex;
                      out = r;
                    }
                  });
  }
  return out;
}

SnapResult InferenceEngine::snap(const SnapQuery& q) const {
  if (guidePointsDirty_) rebuildGuidePoints();
  SnapResult result;
  const double tol = q.pixelTolerance;
  // C9-1: a guide's point under a wall (the plan) is still snapped to.
  const auto seenThrough = [&](const SnapResult& r) { return q.guidesSeeThrough && fromGuide(r) && !isClipped(r.point); };
  // At a silhouette, upper/lower points can both be visible and project to
  // the same pixel. Prefer the nearer one instead of storage order. Round
  // sub-micro-pixel noise so numerical projection differences do not win.
  const auto nearerCandidate = [&](const auto& a,const auto& b) {
    const auto sa=std::llround(a.first*1e6),sb=std::llround(b.first*1e6);
    if(sa!=sb)return sa<sb;
    return gp_Vec(q.ray.origin,a.second.point).Dot(gp_Vec(q.ray.direction)) <
           gp_Vec(q.ray.origin,b.second.point).Dot(gp_Vec(q.ray.direction));
  };
  // Shapes that can have a point or edge under the cursor (sticky points
  // are kept within 1.5x the tolerance).
  const Cache::Slots nearby = cache_ ? cache_->nearCursor(q, 1.5 * tol) : Cache::Slots{};
  // Lane snaps: the kinds turned off are left out.
  const SnapFilter& f = q.filter;
  const auto pointToggle = [](SnapKind k) {
    return k == SnapKind::Endpoint ? SnapToggle::Endpoint : k == SnapKind::Midpoint ? SnapToggle::Midpoint : SnapToggle::Center;
  };

  // 1. Exact points: endpoints, midpoints, origin. Points hidden behind
  //    faces are skipped (they may project right next to visible ones).
  std::optional<SnapResult> pointSnap;
  if (q.snapToGeometry && cache_) {
    std::vector<std::pair<double, SnapResult>> candidates;
    for (const Slot& slot : nearby) slot.ensureIndexed();
    for (const Slot& slot : nearby)
    for (const auto& entry : slot.points) {
      if (!f.on(pointToggle(entry.kind))) continue;
      const double d = screenDistance(q.project, entry.point, q.cursor);
      const bool sticky = q.stickyPoint && q.stickyPoint->Distance(entry.point) < 1e-6;
      if (sticky && d < 1.5 * tol) {
        SnapResult r;
        r.kind = entry.kind;
        r.point = entry.point;
        r.shapeIndex = entry.shapeIndex;
        candidates.emplace_back(-1.0, r);  // keeps first place
        continue;
      }
      // docs/260 (owner 2026-11-22, "おすすめで"): no midpoint for an edge shorter on the screen than
      // three times the snap distance: its middle is too near its ends (and what lies beside it) to
      // be aimed at, and it took the cursor away from the point right under it (clicked on the
      // centre-line corner of two walls, the midpoints of the walls' 200 mm end edges were taken).
      if (entry.kind == SnapKind::Midpoint) {
        const ScreenPoint ea = q.project(entry.a), eb = q.project(entry.b);
        if (std::hypot(ea.x - eb.x, ea.y - eb.y) < 3.0 * tol) continue;
      }
      // Endpoints win over midpoints at equal distance.
      const double bias = entry.kind == SnapKind::Endpoint ? 0.0 : 0.5;
      if (d + bias >= tol) continue;
      SnapResult r;
      r.kind = entry.kind;
      r.point = entry.point;
      r.shapeIndex = entry.shapeIndex;
      candidates.emplace_back(d + bias, r);
    }
    for (const gp_Pnt& p : f.on(SnapToggle::Guide) ? guidePoints_ : kNoPoints) {
      const double d = screenDistance(q.project, p, q.cursor) + 0.25;
      if (d >= tol) continue;
      SnapResult r;
      r.kind = SnapKind::Intersection;
      r.point = p;
      candidates.emplace_back(d, r);
    }
    std::sort(candidates.begin(), candidates.end(),nearerCandidate);
    for (const auto& [score, r] : candidates) {
      if (seenThrough(r) || isVisible(r.point, q.ray)) {
        pointSnap = r;
        break;
      }
    }
    // Lane persona1b (F-01・F-14): a grid crossing (guides) comes before a shape's point lying so near it on the screen
    // (within half the snap distance) that the two cannot be told apart at this zoom: the point the person aims at is
    // the crossing. A grid dimension's extension line ended 20 mm short of X1/Y1, and the outer walls and the roof drawn
    // "on the crossing" were 20 mm off it, which nothing on the screen showed. Points further apart are picked as before.
    // Lane blankwalk4: two grid lines' crossing, never a grid line's crossing with a shape's edge: with a floor's corner on
    // X1/Y1 the crossing there was passed over as "the same point", and the grid line's crossing with the outer wall's face
    // (95.5 mm off, 5 pixels) was taken: a roof's outline came out askew. And such a crossing gives way too.
    if (pointSnap && f.on(SnapToggle::Guide)) {
      const ScreenPoint at = q.project(pointSnap->point);
      std::optional<std::pair<double, SnapResult>> best;
      for (const gp_Pnt& p : guideCrossings_) {
        const ScreenPoint g = q.project(p);
        if (std::hypot(g.x - at.x, g.y - at.y) >= 0.5 * tol) continue;
        SnapResult r;
        r.kind = SnapKind::Intersection;
        r.point = p;
        const double d = screenDistance(q.project, p, q.cursor);
        if (d >= tol || (best && d >= best->first) || (!seenThrough(r) && !isVisible(p, q.ray))) continue;
        best = {d, r};
      }
      if (best && best->second.point.Distance(pointSnap->point) >= 1e-6) pointSnap = best->second;
    }
    // Lane snaps: points made from edges (crossings, perpendicular feet, tangents) only where no corner, midpoint,
    // centre or guide crossing is there to take: those keep coming first (a wall drawn from a corner's point took a
    // crossing of the corner's edges next to it instead, gui_wall_corners).
    if (!pointSnap) {
      std::vector<std::pair<double, SnapResult>> fromEdges;
      addEdgePoints(q, nearby, fromEdges);
      std::sort(fromEdges.begin(), fromEdges.end(), nearerCandidate);
      for (const auto& [score, r] : fromEdges) {
        if (isVisible(r.point, q.ray)) {
          pointSnap = r;
          break;
        }
      }
    }
  }
  if (!pointSnap && q.snapToGeometry && f.on(SnapToggle::Origin)) {
    const gp_Pnt origin(0, 0, 0);
    if (screenDistance(q.project, origin, q.cursor) < tol && isVisible(origin, q.ray)) {
      SnapResult r;
      r.kind = SnapKind::Origin;
      r.point = origin;
      pointSnap = r;
    }
  }

  // Shift lock: constrain to the locked line, using a point snap if present.
  if (q.lockedDirection && q.anchor) {
    const gp_Lin line(*q.anchor, *q.lockedDirection);
    result.kind = SnapKind::Locked;
    result.axis = *q.lockedDirection;
    if (pointSnap) {
      const gp_Vec v(*q.anchor, pointSnap->point);
      result.point = q.anchor->Translated(gp_Vec(*q.lockedDirection) *
                                          v.Dot(gp_Vec(*q.lockedDirection)));
    } else {
      result.point = closestPointOnLineToRay(*q.anchor, *q.lockedDirection, q.ray);
    }
    return result;
  }
  if (pointSnap) return *pointSnap;

  // 2. On edge (visible edges only).
  if (q.snapToGeometry && cache_) {
    std::vector<std::pair<double, SnapResult>> candidates;
    for (const Slot& slot : nearby) slot.ensureIndexed();
    for (const Slot& slot : nearby)
    for (const EdgeEntry& e : f.on(SnapToggle::OnEdge) ? slot.edges : noEdges()) {
      gp_Pnt candidate;
      if (e.isLine) {
        const gp_Vec ab(e.a, e.b);
        const double len = ab.Magnitude();
        if (len < 1e-9) continue;
        const gp_Dir dir(ab);
        gp_Pnt p = closestPointOnLineToRay(e.a, dir, q.ray);
        double t = gp_Vec(e.a, p).Dot(gp_Vec(dir));
        t = std::clamp(t, 0.0, len);
        candidate = e.a.Translated(gp_Vec(dir) * t);
      } else {
        double bestSample = std::numeric_limits<double>::max();
        for (const gp_Pnt& s : e.samples) {
          const double d = screenDistance(q.project, s, q.cursor);
          if (d < bestSample) {
            bestSample = d;
            candidate = s;
          }
        }
      }
      const double d = screenDistance(q.project, candidate, q.cursor);
      if (d >= tol) continue;
      SnapResult r;
      r.kind = SnapKind::OnEdge;
      r.point = candidate;
      r.shapeIndex = e.shapeIndex;
      if (e.isLine && e.a.Distance(e.b) > 1e-9) r.edgeDirection = gp_Dir(gp_Vec(e.a, e.b));
      candidates.emplace_back(d, r);
    }
    for (const gp_Lin& g : f.on(SnapToggle::Guide) ? guides_ : kNoLines) {
      gp_Pnt p = closestPointOnLineToRay(g.Location(), g.Direction(), q.ray);
      const double d = screenDistance(q.project, p, q.cursor);
      if (d >= tol) continue;
      // Lane guidefix1 (docs/lanes/guide2.md 不具合 2): with the drawing grid on, a point along a grid line or a guide keeps
      // to the grid's steps too, as one along an axis does (a stair's 5,915 came out 5,913.78 there).
      if (q.grid && q.grid->pitch > 0.0 && f.on(SnapToggle::Grid) &&
          std::abs(gp_Vec(g.Direction()).Dot(gp_Vec(q.grid->frame.Direction()))) < 1e-9) {
        const gp_Vec along(g.Direction());
        p = p.Translated(along * gp_Vec(p, nearestNode(*q.grid, p)).Dot(along));
      }
      SnapResult r;
      r.kind = SnapKind::OnEdge;
      r.point = p;
      r.edgeDirection = g.Direction();
      candidates.emplace_back(d, r);
    }
    std::sort(candidates.begin(), candidates.end(),nearerCandidate);
    for (const auto& [score, r] : candidates) {
      if (seenThrough(r) || isVisible(r.point, q.ray)) return r;
    }
  }

  // C9-1: red and green follow the work axis (the model's X and Y unless turned).
  const gp_Dir axes[3] = {q.axisX, q.axisY, gp_Dir(0, 0, 1)};
  // On the grid, a point along a red / green axis keeps to the grid's steps: the node nearest to it, brought
  // back onto the axis (a node itself when the anchor is one and the axis runs with the grid).
  const auto onGridSteps = [&](SnapResult r) {
    if (!q.grid || !q.anchor || !r.axis) return r;
    const gp_Dir n = q.grid->frame.Direction();
    if (std::abs(gp_Vec(*r.axis).Dot(gp_Vec(n))) > 1e-9) return r;  // blue, or not in the grid's plane
    const gp_Pnt node = nearestNode(*q.grid, r.point);
    const double t = gp_Vec(*q.anchor, node).Dot(gp_Vec(*r.axis));
    if (std::abs(t) < 1e-6) return r;  // the anchor's own node: stay where the pointer is
    r.point = q.anchor->Translated(gp_Vec(*r.axis) * t);
    return r;
  };

  // 3. Axis inference from the anchor, preferring points where an anchor
  //    axis crosses an axis line through a tracked point.
  if (q.anchor) {
    double best = tol;
    std::optional<SnapResult> axisSnap;
    for (int a = 0; a < (f.on(SnapToggle::Axis) ? 3 : 0); ++a) {
      for (const gp_Pnt& tracked : q.trackedPoints) {
        for (int b = 0; b < 3; ++b) {
          if (a == b) continue;
          // Intersection of (anchor, axes[a]) and (tracked, axes[b]).
          const gp_Vec w(*q.anchor, tracked);
          if (std::abs(w.Dot(gp_Vec(axes[a]).Crossed(gp_Vec(axes[b])))) > tolerance::kLinear) continue;
          const double t = w.Dot(gp_Vec(axes[a]));
          const gp_Pnt p = q.anchor->Translated(gp_Vec(axes[a]) * t);
          if (std::abs(t) < 1e-6) continue;
          const double d = screenDistance(q.project, p, q.cursor);
          if (d < best) {
            best = d;
            SnapResult r;
            r.kind = axisKind(a);
            r.point = p;
            r.axis = axes[a];
            r.referencePoint = tracked;
            axisSnap = r;
          }
        }
      }
    }
    if (axisSnap) return *axisSnap;
    for (int a = 0; a < (f.on(SnapToggle::Axis) ? 3 : 0); ++a) {
      const gp_Pnt p = closestPointOnLineToRay(*q.anchor, axes[a], q.ray);
      if (p.Distance(*q.anchor) < 1e-6) continue;
      const double d = screenDistance(q.project, p, q.cursor);
      if (d < best) {
        best = d;
        SnapResult r;
        r.kind = axisKind(a);
        r.point = p;
        r.axis = axes[a];
        axisSnap = r;
      }
    }
    if (axisSnap) return onGridSteps(*axisSnap);
    if (const auto e = extensionSnap(q)) return *e;  // lane snaps: beyond an edge's end, before parallels

    // Parallel / perpendicular to tracked edges.
    const gp_Dir planeNormal = q.workPlane.Axis().Direction();
    for (const gp_Dir& dir : q.trackedDirections) {
      std::vector<std::pair<gp_Dir, SnapKind>> candidates = {{dir, SnapKind::Parallel}};
      const gp_Vec perp = gp_Vec(dir).Crossed(gp_Vec(planeNormal));
      if (perp.Magnitude() > 1e-9) candidates.push_back({gp_Dir(perp), SnapKind::Perpendicular});
      for (const auto& [d, kind] : candidates) {
        if (!f.on(kind == SnapKind::Parallel ? SnapToggle::Parallel : SnapToggle::Perpendicular)) continue;
        bool isAxis = false;
        for (const gp_Dir& ax : axes) isAxis |= d.IsParallel(ax, 1e-9);
        if (isAxis) continue;  // already covered by axis inference
        const gp_Pnt p = closestPointOnLineToRay(*q.anchor, d, q.ray);
        if (p.Distance(*q.anchor) < 1e-6) continue;
        const double dist = screenDistance(q.project, p, q.cursor);
        if (dist < best) {
          best = dist;
          SnapResult r;
          r.kind = kind;
          r.point = p;
          r.axis = d;
          axisSnap = r;
        }
      }
    }
    if (axisSnap) return *axisSnap;
  }

  // Lane snaps: beyond an edge's end paused on (without an anchor; with one it came after the axes).
  if (!q.anchor) {
    if (const auto e = extensionSnap(q)) return *e;
  }
  // 3b. Axis lines through tracked points ("from point").
  if (!q.trackedPoints.empty() && f.on(SnapToggle::Axis)) {
    double best = tol;
    std::optional<SnapResult> fromPoint;
    for (const gp_Pnt& tracked : q.trackedPoints) {
      for (int a = 0; a < 3; ++a) {
        const gp_Pnt p = closestPointOnLineToRay(tracked, axes[a], q.ray);
        if (p.Distance(tracked) < 1e-6) continue;
        const double d = screenDistance(q.project, p, q.cursor);
        if (d < best) {
          best = d;
          SnapResult r;
          r.kind = SnapKind::FromPoint;
          r.point = p;
          r.axis = axes[a];
          r.referencePoint = tracked;
          fromPoint = r;
        }
      }
    }
    if (fromPoint) return *fromPoint;
  }

  // 3c. C9-1: the drawing grid. A point on nothing in particular goes to the nearest node, before the faces: in the
  //     plan the floors and roofs seen from above would otherwise take it.
  if (q.grid && q.grid->pitch > 0.0 && f.on(SnapToggle::Grid)) {
    if (const auto p = intersectPlane(q.ray, gp_Pln(q.grid->frame))) {
      result.kind = SnapKind::GridPoint;
      result.point = nearestNode(*q.grid, *p);
      result.faceNormal = q.grid->frame.Direction();
      return result;
    }
  }

  // 4. On face (nearest hit along the ray).
  if (q.snapToGeometry && cache_ && f.on(SnapToggle::OnFace)) {
    double bestParam = std::numeric_limits<double>::max();
    std::optional<SnapResult> faceSnap;
    const gp_Lin line(q.ray.origin, q.ray.direction);
    for (const Slot& slot : cache_->along(line)) {
      IntCurvesFace_ShapeIntersector* intersector = &slot.faces();
      int hit = 0;
      if (!clip_) {
        intersector->PerformNearest(line, 0.0, 1e12);
        if (!intersector->IsDone() || intersector->NbPnt() < 1) continue;
        hit = 1;
      } else {
        // Nearest hit that the section does not cut away.
        intersector->Perform(line, 0.0, 1e12);
        if (!intersector->IsDone()) continue;
        double nearest = std::numeric_limits<double>::max();
        for (int i = 1; i <= intersector->NbPnt(); ++i) {
          if (isClipped(intersector->Pnt(i)) || intersector->WParameter(i) >= nearest) continue;
          nearest = intersector->WParameter(i);
          hit = i;
        }
        if (hit == 0) continue;
      }
      const double w = intersector->WParameter(hit);
      if (w < bestParam) {
        bestParam = w;
        SnapResult r;
        r.kind = SnapKind::OnFace;
        r.point = intersector->Pnt(hit);
        r.shapeIndex = slot.shapeIndex;
        r.face = intersector->Face(hit);
        BRepGProp_Face prop(r.face);
        gp_Pnt p;
        gp_Vec n;
        prop.Normal(intersector->UParameter(hit), intersector->VParameter(hit), p, n);
        if (n.Magnitude() > 1e-12) r.faceNormal = gp_Dir(n);
        faceSnap = r;
      }
    }
    if (faceSnap) return *faceSnap;
  }

  // 5. Work plane.
  if (const auto p = intersectPlane(q.ray, q.workPlane)) {
    result.kind = SnapKind::WorkPlane;
    result.point = *p;
    result.faceNormal = q.workPlane.Axis().Direction();
  }
  return result;
}

}  // namespace sbr::snap
