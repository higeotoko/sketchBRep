#include "sbr/ConstructionCheck.h"

#include "CheckMemo.h"  // lane bwspeed
#include "FlatSolid.h"  // lane calcspeed1

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_OBB.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepGProp.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <nlohmann/json.hpp>
#include <set>
#include <tuple>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofparts1
#include "sbr/ConstructionWall.h"
#include "sbr/ConvexOverlap.h"
#include "sbr/FrameBraces.h"
#include "sbr/FrameJoints.h"
#include "sbr/PanelContact.h"  // lane outerface1
#include "sbr/KernelError.h"

namespace sbr::construction {
namespace {
using namespace doc;
using json = nlohmann::json;
constexpr const char* kVersion = "construction-check-1";
const std::vector<std::string> kRules = {"COM-01", "COM-02", "COM-03", "MOD-01", "MOD-02", "MOD-03", "TMB-01", "TMB-02",
                                         "TMB-03", "TMB-04", "LAT-01", "LAT-02", "LAT-03", "SEC-01",
                                         // lane nobori2: the 登り梁
                                         "NOB-01", "NOB-02", "NOB-03", "NOB-04", "NOB-05", "NOB-06", "NOB-07", "NOB-08",
                                         // lane framecheck: the brace's ends (令45条3項・平12建告1460号 第一号)
                                         "BRC-01", "BRC-02",
                                         // lane posts (D-5): a second-storey bearing wall over the first storey's
                                         "BRC-03",
                                         // lane facepanel (M-7): the 面材's joints and edges (告示1100号 第一第二号)
                                         "PNL-01", "PNL-02",
                                         // lane outerface1: the sheets against the faces of the timbers
                                         "PNL-03",
                                         // lane sway1: the 小屋組's 振れ止め (令46条3項・平28国交告691号 第三号ホ)
                                         "SWAY-01"};
std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? "" : it->second;
}
bool column(const std::string& role) { return role == "column" || role == "through_column"; }
bool beam(const std::string& role) {
  // lane bwspeed: made once (it was made on every call: the supports' loops ask it of every member for every end)
  static const std::set<std::string> beams = {"floor_beam", "rim_beam", "eave_beam", "roof_beam", "floor_girder",
                                              "lintel",     "beam",     "girder",    "purlin",    "ridge",
                                              "sloped_beam"};  // lane nobori2: 登り梁 (its own supports: NOB-01)
  return beams.count(role) > 0;
}
struct Member {
  const Object* object;
  std::optional<Object> expanded;
  const LinearMember* recipe = nullptr;
  gp_Pnt a, b, bottomA, bottomB;
  std::string role, frame;
  Bnd_Box bounds;
  TopoDS_Shape shape;
  bool edited = false;
  bool selected = true;
  mutable std::optional<std::string> memoKey;  // lane bwspeed: its shape's key in CheckMemo.h, made once
  mutable std::shared_ptr<const std::optional<FlatSolids>> flat;  // lane calcspeed1: its faces as polygons, made once
};
json point(const gp_Pnt& p) { return {p.X(), p.Y(), p.Z()}; }
double xyDistance(const gp_Pnt& a, const gp_Pnt& b) { return std::hypot(a.X() - b.X(), a.Y() - b.Y()); }
bool includesPointNow(const TopoDS_Shape& shape, const gp_Pnt& p, double tol) {
  for (TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next()) {
    BRepClass3d_SolidClassifier classifier(ex.Current(), p, tol);
    if (classifier.State() == TopAbs_IN || classifier.State() == TopAbs_ON) return true;
    BRepExtrema_DistShapeShape distance(BRepBuilderAPI_MakeVertex(p).Vertex(), ex.Current());
    if (distance.IsDone() && distance.Value() <= tol) return true;
  }
  return false;
}
// Lane calcspeed1: a timber of flat faces by plain arithmetic (FlatSolid.h); at the edge of the tolerance, or another shape, OCCT.
bool includesPointNow(const Member& m, const gp_Pnt& p, double tol) {
  if (!m.flat) m.flat = std::make_shared<const std::optional<FlatSolids>>(FlatSolids::of(m.shape));
  if (*m.flat)
    if (const auto sure = (*m.flat)->within(p, tol)) return *sure;
  return includesPointNow(m.shape, p, tol);
}
// Lane bwspeed: the same answer, kept by the shape's content and placement and the point's and tolerance's numbers
// (CheckMemo.h): a check after an edit asks OCCT again only about the members that changed.
const std::string& memoKeyOf(const Member& m) {
  if (!m.memoKey) m.memoKey = checkmemo::shapeKey(m.shape);
  return *m.memoKey;
}
bool includesPoint(const Member& m, const gp_Pnt& p, double tol) {
  std::string key;
  if (checkmemo::enabled()) {
    key = memoKeyOf(m);
    if (!key.empty()) key += checkmemo::bits({p.X(), p.Y(), p.Z(), tol});
  }
  return checkmemo::remember("inside", key, std::function<bool()>([&] { return includesPointNow(m, p, tol); }));
}

// Lane roofdraw (lane frame238b: the kind seat_on_support of checks.json clash_allowances, no longer an exclusion of
// its own): a rafter (垂木・隅木・谷木) seated on a level member under it: the rafters' underside is the plane
// through the middle of their supports' tops (the roof's underside), so each cuts the uphill edge of a support's
// top by the slope's rise across half its width; a 隅木 / 谷木 hangs below the rafters' line into the 桁's corner
// and the purlins' ends. That wedge is the seat (小返り・垂木欠き, not modelled), not two timbers in one place:
// the shared solid lies at the support's top, no deeper than that rise (a rafter) or the member's own depth.
bool rafterSeat(const Member& a, const Member& b, const Bnd_Box& overlap) {
  const auto sloped = [](const Member& m) {
    return m.role == "rafter" || m.role == "hip_rafter" || m.role == "valley_rafter" || m.role == "sloped_beam" ||  // nobori2
           m.role == "eave_arm" || m.role == "verge_arm";                                                                                       // refbuild5
  };
  const Member* rafter = sloped(a) && !sloped(b) ? &a : sloped(b) && !sloped(a) ? &b : nullptr;
  if (!rafter) return false;
  const Member& support = rafter == &a ? b : a;
  if (!rafter->recipe || !support.recipe || rafter->edited || support.edited) return false;
  if (std::abs(support.a.Z() - support.b.Z()) > 1e-6) return false;  // a level member
  const double run = std::hypot(rafter->b.X() - rafter->a.X(), rafter->b.Y() - rafter->a.Y());
  if (run < 1e-6) return false;
  const double slope = std::abs(rafter->b.Z() - rafter->a.Z()) / run;
  double x0, y0, z0, x1, y1, z1, sx0, sy0, sz0, sx1, sy1, sz1;
  overlap.Get(x0, y0, z0, x1, y1, z1);
  support.bounds.Get(sx0, sy0, sz0, sx1, sy1, sz1);
  // (a 登り梁 is seated with a 水平切り over its supports; what is left is at most the slope's rise across half the
  // support's width, as a 垂木's)
  const double deepest = rafter->role == "rafter" || rafter->role == "sloped_beam" || rafter->role == "eave_arm" ? slope * support.recipe->section.width / 2
                                                  : rafter->recipe->section.depth * std::sqrt(1 + slope * slope);
  return z1 >= sz1 - 1 && z1 <= sz1 + 1 && z1 - z0 <= deepest + 1;
}

// Lane frame238: the vertices of the shared solid of two members.
std::vector<gp_Pnt> sharedPoints(const TopoDS_Shape& common) {
  std::vector<gp_Pnt> out;
  for (TopExp_Explorer ex(common, TopAbs_VERTEX); ex.More(); ex.Next())
    out.push_back(BRep_Tool::Pnt(TopoDS::Vertex(ex.Current())));
  return out;
}
double diagonal(const Member& m) { return std::hypot(m.recipe->section.width, m.recipe->section.depth); }
// Lane frame238: an end of `m` that stops inside `o` (a 仕口: a brace's end in the column at the column-beam
// joint, 令45条3項; a member framed into another's side), read from the real shared solid, not its box. The far-point
// test used before (localConnection, removed in lane frame238b) measured the box's corners from the end: a steep
// member (a 筋かい of one bay, ~71°) runs
// through a column's half-width over a long stretch of its own axis, so its end connection was counted as a clash.
// Here: the end lies in `o`, and every point of the shared solid lies along m's axis within the stretch where m can be
// inside `o` from that end (a point s along the axis from the end is at least s·sinθ − (its half-diagonal) from the
// line through the end along o; bounded with the full diagonals, which also covers an axis off the section's centre).
bool endStopsInside(const Member& m, const Member& o, const std::vector<gp_Pnt>& shared) {
  if (!m.recipe || !o.recipe || m.edited || o.edited || shared.empty()) return false;
  gp_Vec u(m.a, m.b), v(o.a, o.b);
  if (u.Magnitude() < 1e-6 || v.Magnitude() < 1e-6) return false;
  u.Normalize();
  v.Normalize();
  const double sine = u.Crossed(v).Magnitude();
  if (sine < 1e-3) return false;  // parallel: never an end connection
  const double reach = (diagonal(m) + diagonal(o)) / sine;
  for (const auto& [end, inward] : {std::pair{m.a, u}, std::pair{m.b, -u}}) {
    bool local = true;
    for (const auto& q : shared) {
      const double s = gp_Vec(end, q).Dot(inward);
      if (s < -diagonal(m) / 2 || s > reach + 1) {
        local = false;
        break;
      }
    }
    if (local && includesPoint(o, end, diagonal(m) / 2)) return true;  // (lane calcspeed1: asked last, the heavier question)
  }
  return false;
}
// The extent of the points along a direction.
std::pair<double, double> extent(const std::vector<gp_Pnt>& points, const gp_Vec& n) {
  double lo = 1e300, hi = -1e300;
  for (const auto& p : points) {
    const double s = gp_Vec(p.XYZ()).Dot(n);
    lo = std::min(lo, s), hi = std::max(hi, s);
  }
  return {lo, hi};
}
std::vector<gp_Pnt> shapePoints(const TopoDS_Shape& shape) { return sharedPoints(shape); }
// Lane frame238: what shape allows each kind of checks.json clash_allowances. `p` is the member of the entry's first
// role, `q` of its second.
// notch_crossing: `p` crosses `q` and is cut there (a 間柱 at a 筋かい: 令45条4項 forbids notching the brace). The overlap
// across the wall (perpendicular to both axes) is no more than `q`'s own thickness that way, and `p` keeps wood there.
bool notchFits(const Member& p, const Member& q, const std::vector<gp_Pnt>& shared) {
  if (shared.empty() || !p.recipe || !q.recipe || p.edited || q.edited) return false;
  gp_Vec n = gp_Vec(p.a, p.b).Crossed(gp_Vec(q.a, q.b));
  if (n.Magnitude() < 1e-6) return false;
  n.Normalize();
  const auto [c0, c1] = extent(shared, n);
  const auto [p0, p1] = extent(shapePoints(p.shape), n);
  const auto [q0, q1] = extent(shapePoints(q.shape), n);
  return c1 - c0 <= q1 - q0 + 1 && c1 - c0 < p1 - p0 - 1;
}
// Lane facepanel (M-7) sheet_notch: `p` is a sheet (a 面材) and `q` passes through its thickness (a floor beam framing
// into the beam the sheet is nailed to, on the sheet's side): the sheet is cut around `q` there. As notch_crossing, and
// `q` runs across the sheet, not along it: the sheet's extent along `q`'s axis is a tenth of its width or less (a
// member lying along the sheet's face is a clash, never a notch).
bool sheetNotchFits(const Member& p, const Member& q, const std::vector<gp_Pnt>& shared) {
  if (!notchFits(p, q, shared)) return false;
  gp_Vec n = gp_Vec(p.a, p.b).Crossed(gp_Vec(q.a, q.b));
  gp_Vec u(q.a, q.b);
  n.Normalize();
  u.Normalize();
  const auto points = shapePoints(p.shape);
  const auto [w0, w1] = extent(points, n);
  const auto [t0, t1] = extent(points, u);
  if (t1 - t0 <= (w1 - w0) / 10) return true;
  // Lane houses6a: a member coming in askew (a 火打 at 45 degrees, a 谷木): it passes through when it is 30 degrees or more
  // off the sheet's plane (upright: its face is along its longest plan distance).
  gp_Vec face;
  for (const auto& a : points)
    if (const gp_Vec v(a.X() - points.front().X(), a.Y() - points.front().Y(), 0); v.Magnitude() > face.Magnitude()) face = v;
  if (face.Magnitude() < 1 || std::abs(gp_Vec(p.a, p.b).Normalized().Z()) < .999) return false;
  face.Normalize();
  return std::abs(face.X() * u.Y() - face.Y() * u.X()) >= .5;
}
// coplanar_crossing: two members whose axes lie in one plane (two braces of one wall: たすき掛け).
bool coplanar(const Member& p, const Member& q) {
  if (!p.recipe || !q.recipe) return false;
  gp_Vec n = gp_Vec(p.a, p.b).Crossed(gp_Vec(q.a, q.b));
  if (n.Magnitude() < 1e-6) return false;
  n.Normalize();
  return std::abs(gp_Vec(p.a, q.a).Dot(n)) <= 1;
}
bool roleIn(const json& side, const std::string& role) {
  if (side.is_string()) return side == role;
  for (const auto& r : side)
    if (r == role) return true;
  return false;
}
// Lane frame238b: the pairs of members (i < j, at least one selected) whose axis-aligned boxes overlap by more than
// the linear tolerance on every axis (the same test as before), found by a sweep along X over the boxes sorted by
// their low X instead of trying every pair. Sorted (i, j) so the rows come in the same order as before.
std::vector<std::pair<std::size_t, std::size_t>> boxOverlapPairs(const std::vector<Member>& members) {
  struct Span {
    std::size_t index;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Span> spans;
  spans.reserve(members.size());
  for (std::size_t k = 0; k < members.size(); ++k) {
    if (members[k].bounds.IsVoid()) continue;
    Span s{k};
    members[k].bounds.Get(s.x0, s.y0, s.z0, s.x1, s.y1, s.z1);
    spans.push_back(s);
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.x0 < b.x0; });
  std::vector<std::pair<std::size_t, std::size_t>> out;
  for (std::size_t p = 0; p < spans.size(); ++p) {
    const Span& a = spans[p];
    for (std::size_t q = p + 1; q < spans.size() && spans[q].x0 < a.x1 - tolerance::kLinear; ++q) {
      const Span& b = spans[q];
      if (!members[a.index].selected && !members[b.index].selected) continue;
      const double x = std::max(a.x0, b.x0), y = std::max(a.y0, b.y0), z = std::max(a.z0, b.z0),
                   X = std::min(a.x1, b.x1), Y = std::min(a.y1, b.y1), Z = std::min(a.z1, b.z1);
      if (X - x <= tolerance::kLinear || Y - y <= tolerance::kLinear || Z - z <= tolerance::kLinear) continue;
      out.emplace_back(std::min(a.index, b.index), std::max(a.index, b.index));
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}
// Lane frame238b: the oriented box of a member's real shape (from its vertices: the members are planar-faced solids,
// so the box holds the whole solid), shrunk by half the linear tolerance on each side, as the axis-aligned test
// ignores an overlap no deeper than the tolerance. Two such boxes apart cannot share a solid.
Bnd_OBB orientedBox(const TopoDS_Shape& shape) {
  Bnd_OBB box;
  try {
    BRepBndLib::AddOBB(shape, box, false, true, false);
  } catch (...) {
    return Bnd_OBB();
  }
  if (box.IsVoid()) return box;
  const double e = tolerance::kLinear / 2;
  return Bnd_OBB(gp_Pnt(box.Center()), gp_Dir(box.XDirection()), gp_Dir(box.YDirection()), gp_Dir(box.ZDirection()),
                 std::max(0.0, box.XHSize() - e), std::max(0.0, box.YHSize() - e), std::max(0.0, box.ZHSize() - e));
}
// The first entry of the table that the pair's roles and shape fit, or none (then the overlap is a clash).
const json* clashAllowance(const json& entries, const Member& a, const Member& b, const std::vector<gp_Pnt>& shared,
                           const Bnd_Box& overlap) {
  for (const auto& e : entries) {
    const auto& roles = e.at("roles");
    for (const auto& [p, q] : {std::pair<const Member*, const Member*>{&a, &b}, std::pair<const Member*, const Member*>{&b, &a}}) {
      if (!roleIn(roles[0], p->role) || !roleIn(roles[1], q->role)) continue;
      bool excluded = false;
      for (const auto& key : e.value("exclude_attributes", json::array()))
        excluded = excluded || !attr(*p->object, key.get<std::string>()).empty();
      if (excluded) continue;
      const std::string kind = e.at("kind");
      // end_in_member: p's end stops inside q; with either_end (lane frame238b), q's end inside p counts too.
      if ((kind == "end_in_member" &&
           (endStopsInside(*p, *q, shared) || (e.value("either_end", false) && endStopsInside(*q, *p, shared)))) ||
          (kind == "notch_crossing" && notchFits(*p, *q, shared)) || (kind == "coplanar_crossing" && coplanar(*p, *q)) ||
          (kind == "sheet_notch" && sheetNotchFits(*p, *q, shared)) ||  // lane facepanel (M-7)
          (kind == "seat_on_support" && rafterSeat(*p, *q, overlap)))  // lane frame238b
        return &e;
    }
  }
  return nullptr;
}
}  // namespace

static Result<std::string> checkFrameMade(const doc::Document& d, const std::string& text,
                                          const std::atomic<bool>* cancelled) {
  const checkmemo::Pass pass;  // lane bwspeed
  try {
    const auto started = std::chrono::steady_clock::now();
    const json options = json::parse(text);
    if (!options.is_object()) throw std::runtime_error("check_frame options must be an object");
    if (options.value("system", std::string("timber")) != "timber")
      throw std::runtime_error("Only the timber construction checker is implemented");
    const auto patch = d.settings().constructionOverrides.find("timber");
    const json guide = json::parse(
        guideData("timber", patch == d.settings().constructionOverrides.end() ? "{}" : patch->second));
    const json& table = guide.at("checks");
    const double tol = table.at("tolerance_mm");
    // Lane frame238 (B): the joints and cross-brace reinforcements chosen (FrameJoints.h), read through the table.
    const json jointTable = table.contains("joint_specs") ? table.at("joint_specs").at("entries") : json::array();
    const json jointInput = frameJointsInput(d);
    std::set<std::string> wanted;
    const auto rules = options.value("rules", json(kRules));
    if (!rules.is_array()) throw std::runtime_error("rules must be an array");
    for (const auto& r : rules) {
      const std::string id = r.get<std::string>();
      bool found = false;
      for (const auto& known : kRules)
        if (known == id ||
            (id.size() && id.back() == '*' && known.rfind(id.substr(0, id.size() - 1), 0) == 0)) {
          wanted.insert(known);
          found = true;
        }
      if (!found) throw std::runtime_error("Unknown construction rule: " + id);
    }
    const std::string scope = options.value("frame", std::string());
    if (!scope.empty()) {
      const auto* o = d.find(scope);
      const auto* g = o ? std::get_if<GroupNode>(&o->recipe.base) : nullptr;
      if (!g || g->constructionFrame.empty())
        throw std::runtime_error("frame must name a generated frame group");
    }
    auto stop = [&] {
      if (cancelled && *cancelled) throw std::runtime_error("Construction check cancelled");
    };
    std::map<std::string, json> manifests;
    for (const auto& o : d.objects()) {
      const auto* group = std::get_if<GroupNode>(&o.recipe.base);
      if (group && !group->constructionFrame.empty())
        manifests[o.id] = json::parse(group->constructionFrame, nullptr, false);
    }
    std::vector<Member> members;
    // Reserve: recipe pointers into expanded objects remain stable.
    members.reserve(d.objects().size());
    for (const auto& o : d.objects()) {
      stop();
      if (attr(o, "material_class") != "timber" || attr(o, "display_only") == "true" || o.isContainer())
        continue;
      members.push_back({&o});
      Member& m = members.back();
      m.selected = scope.empty() || d.isAncestor(scope, o.id);
      m.role = attr(o, "kind");
      for (auto parent = o.parent; !parent.empty();) {
        if (manifests.count(parent)) {
          m.frame = parent;
          break;
        }
        const auto* node = d.find(parent);
        if (!node) break;
        parent = node->parent;
      }
      m.expanded = frameMemberObject(d, o);
      const Object& own = m.expanded ? *m.expanded : o;
      m.recipe = std::get_if<LinearMember>(&own.recipe.base);
      m.edited = !own.recipe.modifiers.empty();
      m.shape = d.worldShape(o);
      m.bounds = d.worldBounds(o);
      if (m.recipe) {
        const auto world = d.parentTransform(o) * own.transform;
        m.a = m.recipe->start.Transformed(world);
        m.b = m.recipe->end.Transformed(world);
        const auto frame = geom::memberFrame(m.recipe->start, m.recipe->end, m.recipe->up, m.recipe->roll);
        if (frame) {
          const gp_Vec down =
              -gp_Vec(frame->YDirection()) * ((m.recipe->anchor.up + 1) * m.recipe->section.depth / 2) -
              gp_Vec(frame->XDirection()) * (m.recipe->anchor.across * m.recipe->section.width / 2);
          m.bottomA = m.recipe->start.Translated(down).Transformed(world);
          m.bottomB = m.recipe->end.Translated(down).Transformed(world);
        }
      }
    }
    const auto selectedCount =
        std::count_if(members.begin(), members.end(), [](const Member& m) { return m.selected; });
    json results = json::array();
    auto emit = [&](const std::string& rule, const std::vector<std::string>& ids, const std::string& status,
                    const std::string& reason, const std::string& message, json measured = json::object(),
                    json required = json::object()) {
      if (!wanted.count(rule)) return;
      results.push_back({{"rule", rule},
                         {"targets", ids},
                         {"status", status},
                         {"reason_code", reason},
                         {"message", message},
                         {"measured", measured},
                         {"required", required},
                         {"source", table.at("source")},
                         {"normative", table.at("normative")},
                         {"checker_version", kVersion}});
    };
    auto missing = [&](const std::string& rule, const Member& m, const std::string& why) {
      emit(rule, {m.object->id}, "not_evaluated", "insufficient_design_information", why);
    };
    auto level = [&](const Member& m, const char* key) -> std::optional<double> {
      const auto it = manifests.find(m.frame);
      if (it == manifests.end() || !it->second.is_object()) return {};
      const auto& ids = it->second.value("levels", json::object());
      if (!ids.contains(key)) return {};
      for (const auto& l : d.settings().levels)
        if (l.id == ids.at(key)) return l.elevation;
      return {};
    };
    auto gridFor = [&](const Member& m) -> const Object* {
      if (m.object->gridPin) return d.find(m.object->gridPin->grid);
      const auto it = manifests.find(m.frame);
      if (it != manifests.end() && it->second.is_object())
        return d.find(it->second.value("grid", std::string()));
      const Object* found = nullptr;
      for (const auto& o : d.objects()) {
        const auto* g = std::get_if<GroupNode>(&o.recipe.base);
        if (g && g->grid) {
          if (found) return nullptr;
          found = &o;
        }
      }
      return found;
    };
    struct Bearing {
      // side: the end sits inside the side of a beam at the same level (a framed-in joint).
      std::vector<std::string> known, unknown, side;
    };
    auto support = [&](const Member& m, const gp_Pnt& p, bool belowColumn) {
      Bearing supports;
      for (const auto& other : members) {
        if (other.object == m.object || other.shape.IsNull()) continue;
        // Lane framecheck (framerules §5.2 C-2): a lintel's or window sill's end bears on the post or stud beside the
        // opening (まぐさ受け・窓台受け) as well.
        const bool opening = m.role == "lintel" || m.role == "window_sill";
        const bool roleKnown = column(other.role) || beam(other.role) || other.role == "sill" ||
                               (!belowColumn && other.role == "roof_post") || (opening && other.role == "stud");
        if (other.bounds.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        other.bounds.Get(x0, y0, z0, x1, y1, z1);
        if (p.X() < x0 - tol || p.X() > x1 + tol || p.Y() < y0 - tol || p.Y() > y1 + tol ||
            p.Z() < z0 - tol || p.Z() > z1 + tol)
          continue;
        if (z0 >= p.Z() - tol) {
          // Not bearing from below. A beam end framed into the side of another beam at the
          // same level is still a connection, whose joint (仕口) is not evaluated here.
          if (!belowColumn && beam(other.role) && z1 > p.Z() + tol && includesPoint(other, p, tol))
            supports.side.push_back(other.object->id);
          continue;
        }
        // Lane floorfound (D-17): a shallower beam (a 床小梁) framed into the side of a deeper one with their tops flush: its
        // underside is inside the deeper beam, not on it - a framed-in joint (仕口) as above, not bearing from below.
        if (!belowColumn && beam(m.role) && beam(other.role) && !m.bounds.IsVoid() &&
            std::abs(z1 - m.bounds.CornerMax().Z()) <= tol && z0 < p.Z() - tol && includesPoint(other, p, tol)) {
          supports.side.push_back(other.object->id);
          continue;
        }
        if (includesPoint(other, p, tol))
          (roleKnown ? supports.known : supports.unknown).push_back(other.object->id);
      }
      return supports;
    };
    // Lane nobori2 (nobori7: also the cantilever ends of COM-02 / TMB-02). Where the line p-q (a member's underside) runs in or touches the members `take` accepts: per member, the
    // stretch of it (mm from p) found at 10 mm steps.
    struct Contact {
      const Member* other;
      double from, to;
    };
    const auto contacts = [&](const Member& m, const gp_Pnt& p, const gp_Pnt& q, const auto& take) {
      std::vector<Contact> out;
      const double length = p.Distance(q);
      if (length < 1) return out;
      const gp_Vec unit = gp_Vec(p, q) / length;
      Bnd_Box line;
      line.Add(p);
      line.Add(q);
      line.Enlarge(tol);
      const int steps = std::max(1, static_cast<int>(std::ceil(length / 10)));
      for (const auto& other : members) {
        if (other.object == m.object || other.shape.IsNull() || other.bounds.IsVoid() || !take(other)) continue;
        if (other.bounds.IsOut(line)) continue;
        double x0, y0, z0, x1, y1, z1;
        other.bounds.Get(x0, y0, z0, x1, y1, z1);
        // Lane bwspeed: the stretch kept by everything it is worked out of - the other member's shape (key), its box,
        // the line and the tolerance (CheckMemo.h).
        std::string key;
        if (checkmemo::enabled() && !memoKeyOf(other).empty())
          key = memoKeyOf(other) + checkmemo::bits({x0, y0, z0, x1, y1, z1, p.X(), p.Y(), p.Z(), q.X(), q.Y(), q.Z(), tol});
        const auto stretch = checkmemo::remember("contact", key, std::function<checkmemo::Shared()>([&] {
          double lo = 1e300, hi = -1e300;
          for (int k = 0; k <= steps; ++k) {
            const double s = length * k / steps;
            const gp_Pnt at = p.Translated(unit * s);
            if (at.X() < x0 - tol || at.X() > x1 + tol || at.Y() < y0 - tol || at.Y() > y1 + tol || at.Z() < z0 - tol ||
                at.Z() > z1 + tol)
              continue;
            if (includesPointNow(other, at, tol)) lo = std::min(lo, s), hi = std::max(hi, s);
          }
          checkmemo::Shared o;
          o.volume = lo;  // the stretch along the line: from
          o.extra = hi;   // to
          return o;
        }));
        const double lo = stretch.volume, hi = stretch.extra;
        if (lo <= hi) out.push_back({&other, lo, hi});
      }
      return out;
    };
    const auto along = [](const gp_Pnt& p, const gp_Pnt& q, double s) {
      const double length = p.Distance(q);
      return length < 1e-9 ? p : p.Translated(gp_Vec(p, q) * (s / length));
    };
    // Lane nobori7 (nobori5 §4 B'5): the supports under a level member (columns, posts, beams, sills under its
    // underside), as stretches along it from its bottomA; an end past the outermost of two or more is a cantilever.
    const auto supportsUnder = [&](const Member& m) {
      std::vector<std::pair<double, double>> held;
      for (const auto& c : contacts(m, m.bottomA, m.bottomB, [&](const Member& o) {
             return column(o.role) || o.role == "roof_post" || o.role == "floor_post" || o.role == "sill" ||
                    (beam(o.role) && o.role != "sloped_beam");
           }))
        held.push_back({c.from, c.to});
      std::sort(held.begin(), held.end());
      // docs/lanes/codereview18.md: a column and the 横架材 across at its head are one place, not two supports 0 mm apart.
      std::vector<std::pair<double, double>> places;
      for (const auto& h : held)
        if (!places.empty() && h.first <= places.back().second + 1.0) places.back().second = std::max(places.back().second, h.second);
        else places.push_back(h);
      return places;
    };
    // Lane frame238: the frame's joint marks (継手候補, display-only points keyed "<member key>/joint/..."), by the member
    // they are on: COM-03 tells how the marks cut a long member (its longest piece), for reading only (the status is
    // as before: a mark is not the joint's specification).
    std::map<std::string, std::vector<gp_Pnt>> jointMarks;
    if (wanted.count("COM-03"))
      for (const auto& o : d.objects()) {
        const std::string key = attr(o, "frame_key");
        const auto at = key.find("/joint/");
        if (attr(o, "kind") != "joint" || at == std::string::npos) continue;
        const auto b = d.worldBounds(o);
        if (b.IsVoid()) continue;
        jointMarks[key.substr(0, at)].push_back(gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2));
      }
    for (const auto& m : members) {
      stop();
      if (!m.selected) continue;
      const auto ids = std::vector<std::string>{m.object->id};
      if (wanted.count("COM-03")) {
        if (!m.recipe || m.edited)
          missing("COM-03", m, "現在の一本材の長さをレシピから確定できません");
        else {
          double stock = guide.at("presets").at("entries").at("stock_length").at("value");
          std::string basis = "catalog_preset";
          const auto it = manifests.find(m.frame);
          if (it != manifests.end() && it->second.is_object() &&
              it->second.at("inputs").contains("stock_length")) {
            stock = it->second.at("inputs").at("stock_length");
            basis = "frame_input";
          }
          // Lane nobori2: a role's own stock length (roles.json "stock_length", the 登り梁's one 6 m piece), as the
          // frame generator joins it.
          if (const auto& r = guide.at("roles").at("entries"); r.contains(m.role) && r.at(m.role).contains("stock_length")) {
            stock = r.at(m.role).at("stock_length");
            basis = "role_stock";
          }
          const double length = m.a.Distance(m.b);
          // A1-15: a one-piece role (roles.json "jointless": 通し柱・管柱・間柱・束) is not spliced. Longer
          // than the stock, it needs one long piece: fine while a stock choice (presets stock_length
          // choices, market lengths, not law) covers it, otherwise longer than any stock length.
          const auto& roleEntries = guide.at("roles").at("entries");
          const bool onePiece =
              roleEntries.contains(m.role) && roleEntries.at(m.role).value("jointless", false);
          if (onePiece && length > stock + tol) {
            double longest = stock;
            const json choices =
                guide.at("presets").at("entries").at("stock_length").value("choices", json::array());
            for (const auto& c : choices)
              if (c.is_number()) longest = std::max(longest, c.get<double>());
            const bool fits = length <= longest + tol;
            emit("COM-03", ids, fits ? "pass" : "fail", fits ? "long_member_within_choices" : "long_member_required",
                 fits ? "継がない部材です。定尺の選択肢にある長い一本材で取れます（継手は置きません）"
                      : "継がない部材ですが、定尺の選択肢のどれより長い一本材が要ります。手に入る長さを確かめます",
                 {{"length", length}, {"unit", "mm"}},
                 {{"stock_length", stock},
                  {"longest_choice", longest},
                  {"jointless", true},
                  {"unit", "mm"},
                  {"basis", basis},
                  {"source", guide.at("presets").at("source")},
                  {"override_source",
                   guide.value("overrides", json::object()).value("source", json::object())}});
          } else {
            json measured = {{"length", length}, {"unit", "mm"}};
            std::string told;
            // Lane frame238 (A, B): marks that cut every piece within the stock make the member a matter of the
            // joints' form and fastening (令47条1項): not evaluated until chosen (a mark alone never passes), then the
            // chosen row of the table (joint_specs) decides. Marks that leave a piece too long, or none: a fail.
            std::optional<JointChoice> chosen;
            bool split = false;
            if (length > stock + tol) {
              // Lane frame238: the pieces the joint marks on this member cut it into (along its axis).
              const auto it = jointMarks.find(attr(*m.object, "frame_key"));
              std::vector<double> cuts{0, length};
              const gp_Vec u = gp_Vec(m.a, m.b) / std::max(length, 1e-9);
              if (it != jointMarks.end() && !attr(*m.object, "frame_key").empty())
                for (const auto& p : it->second) cuts.push_back(std::clamp(gp_Vec(m.a, p).Dot(u), 0.0, length));
              std::sort(cuts.begin(), cuts.end());
              double longest = 0;
              for (std::size_t k = 1; k < cuts.size(); ++k) longest = std::max(longest, cuts[k] - cuts[k - 1]);
              measured["joint_marks"] = cuts.size() - 2;
              measured["longest_piece"] = longest;
              split = cuts.size() > 2 && longest <= stock + tol;
              if (split) chosen = jointChoice(jointTable, jointInput, memberJointKey(*m.object), m.role, "splice");
              told = cuts.size() > 2 && longest <= stock + tol
                         ? "（継手の目印 " + std::to_string(cuts.size() - 2) + " か所で、どの材も定尺以内に割れています。継手の形・緊結は未入力）"
                     : cuts.size() > 2 ? "（継手の目印はありますが、定尺より長い材が残ります）"
                                       : "（継手の目印がありません）";
            }
            const bool within = length <= stock + tol;
            std::string status = within ? "pass" : "fail", reason = within ? "within_stock" : "joint_required";
            std::string message = within ? "指定定尺内です" : "指定定尺を超えています（長さ " + std::to_string(std::lround(length)) + " mm、定尺 " + std::to_string(std::lround(stock)) + " mm）。継手の目印だけでは仕様確定になりません" + told;
            json jointBasis;
            if (!within && split) {
              status = "not_evaluated";
              reason = "joint_specification_missing";
              message = "指定定尺を超えています" + told +
                        "。継手の形・緊結（令47条1項）を選ぶまで未評価です（目印だけでは満たした扱いにしません。属性パネルの「継手の形・緊結」、AI は set_frame_joints）";
              if (chosen) {
                measured["joint_spec"] = chosen->input.value("spec", std::string());
                measured["joint_spec_from"] = chosen->where;
                if (chosen->input.contains("product")) measured["joint_product"] = chosen->input.at("product");
                if (chosen->input.contains("source")) measured["joint_source"] = chosen->input.at("source");
                if (!chosen->problem.empty()) {
                  reason = "joint_specification_mismatch";
                  message = "指定定尺を超えています。選んだ継手が使えません：" + chosen->problem;
                } else {
                  jointBasis = chosen->entry.at("basis");
                  const std::string name = chosen->entry.at("name");
                  if (chosen->entry.at("status") == "pass") {
                    status = "pass";
                    reason = "joint_specified";
                    message = "指定定尺を超え、継手の目印で定尺以内に割れています。継手は「" + name +
                              "」（表 joint_specs の組。存在応力・耐力は計算していません）";
                  } else {
                    reason = chosen->entry.at("reason").get<std::string>();
                    message = "指定定尺を超え、継手の目印で定尺以内に割れています。継手は「" + name + "」：" +
                              chosen->entry.at("message").get<std::string>();
                  }
                }
              }
            }
            emit("COM-03", ids, status, reason, message,
                 measured,
                 {{"stock_length", stock},
                  {"joint_basis", jointBasis},
                  {"unit", "mm"},
                  {"basis", basis},
                  {"source", basis == "frame_input" ? json{{"type", "user_input"}, {"frame", m.frame}}
                             : basis == "role_stock"
                                 ? json{{"type", "role_table"}, {"role", m.role},
                                        {"note", guide.at("roles").at("entries").at(m.role).value("stock_note", std::string())}}
                                 : guide.at("presets").at("source")},
                  {"override_source",
                   guide.value("overrides", json::object()).value("source", json::object())}});
          }
        }
      }
      if (column(m.role) && wanted.count("MOD-01")) {
        const auto* grid = gridFor(m);
        const auto* g = grid ? std::get_if<GroupNode>(&grid->recipe.base) : nullptr;
        if (!m.recipe || !g || !g->grid || g->grid->x.empty() || g->grid->y.empty())
          missing("MOD-01", m, "柱の設計芯、または対応する通り芯がありません");
        else if (!attr(*m.object, "module_exception").empty())
          emit("MOD-01", ids, "not_applicable", "explicit_exception", attr(*m.object, "module_exception"));
        else {
          const auto tr = d.worldTransform(*grid);
          if (std::abs(tr.ScaleFactor() - 1) > 1e-7 || std::abs(tr.Value(3, 3) - 1) > 1e-7)
            missing("MOD-01", m, "水平・等倍の通り芯以外は未対応です");
          else {
            double offset = 0;
            for (const auto& p : {m.a, m.b}) {
              const auto q = p.Transformed(tr.Inverted());
              double dx = 1e100, dy = 1e100;
              for (const auto& axis : g->grid->x) dx = std::min(dx, std::abs(q.X() - axis.offset));
              for (const auto& axis : g->grid->y) dy = std::min(dy, std::abs(q.Y() - axis.offset));
              offset = std::max(offset, std::hypot(dx, dy));
            }
            emit("MOD-01", ids, offset <= tol ? "pass" : "fail", offset <= tol ? "on_grid" : "off_grid",
                 offset <= tol ? "設計芯が通り芯交点に乗っています" : "設計芯が通り芯交点から外れています",
                 {{"max_offset", offset}, {"unit", "mm"}, {"basis", "design_axis"}},
                 {{"tolerance", tol}, {"unit", "mm"}});
          }
        }
      }
      if ((m.role == "joist" || m.role == "rafter") && wanted.count("MOD-02")) {
        const auto f = manifests.find(m.frame);
        const auto* grid = gridFor(m);
        if (!m.recipe || m.edited || !grid || f == manifests.end() || !f->second.is_object() ||
            !f->second.contains("allocation") || !f->second.at("allocation").contains(m.object->id))
          missing("MOD-02", m, "割付の設計位置の記録がありません。工程 3 以降に生成した架構が対象です");
        else if (std::abs(d.worldTransform(*grid).ScaleFactor() - 1) > 1e-7 ||
                 std::abs(d.worldTransform(*grid).Value(3, 3) - 1) > 1e-7)
          missing("MOD-02", m, "水平・等倍の通り芯以外は未対応です");
        else {
          const json expected = f->second.at("allocation").at(m.object->id);
          const auto inv = d.worldTransform(*grid).Inverted();
          const auto a = m.a.Transformed(inv), b = m.b.Transformed(inv);
          auto read = [](const json& p) { return gp_Pnt(p[0].get<double>(), p[1].get<double>(), 0); };
          const double delta =
              std::max(xyDistance(a, read(expected.at("start"))), xyDistance(b, read(expected.at("end"))));
          emit("MOD-02", ids, delta <= tol ? "pass" : "fail",
               delta <= tol ? "matches_allocation" : "allocation_changed",
               delta <= tol ? "指定した割付の平面位置に一致します" : "指定した割付の平面位置から外れています",
               {{"max_plan_offset", delta}, {"unit", "mm"}},
               {{"allocation", expected}, {"tolerance", tol}, {"unit", "mm"}});
        }
      }
      // Lane framecheck (framerules §5.2 C-2): a window sill's ends as a lintel's (COM-02・TMB-02).
      if (column(m.role) || beam(m.role) || m.role == "roof_post" || m.role == "floor_post" || m.role == "window_sill") {
        const bool vertical = column(m.role) || m.role == "roof_post" || m.role == "floor_post";
        const auto base = m.recipe ? (m.a.Z() < m.b.Z() ? m.a : m.b) : gp::Origin();
        const auto upper = level(m, "second_fl");
        const bool startsUpper =
            m.object->gridPin && !m.frame.empty() && upper &&
            manifests.at(m.frame).at("levels").at("second_fl") == m.object->gridPin->startLevel;
        if (wanted.count("TMB-01") && column(m.role)) {
          if (!m.frame.empty() && manifests.at(m.frame).is_object() &&
              manifests.at(m.frame).at("inputs").value("storeys", 2) == 1)
            emit("TMB-01", ids, "not_applicable", "no_second_storey", "平屋のため2階の柱はありません");
          else if (!m.recipe || m.edited || !upper)
            missing("TMB-01", m, "柱芯・階の基準高さ・未編集の一本材が必要です");
          else if (const std::string told = attr(*m.object, "beam_over_opening"); !told.empty()) {
            // Lane opening-columns (docs/406 決まった事・その 2 の 5): the upper part of a through column left out in a
            // first-storey opening, kept on the 胴差 over it (not held up under it). 要確認: the column and the beams
            // under it (carries_column) are the targets, to jump to.
            // Lane bugfix1 (handson 9-1): the measured value carries the beams under it as its supports, as every row
            // naming a place does (the frame check panel counts them).
            std::vector<std::string> targets = ids;
            json under = json::array();
            const std::string key = attr(*m.object, "frame_key");
            for (const auto& other : members)
              if (other.frame == m.frame && !key.empty() && attr(*other.object, "carries_column") == key) {
                targets.push_back(other.object->id);
                under.push_back(other.object->id);
              }
            emit("TMB-01", targets, "not_evaluated", "column_on_beam_over_opening",
                 "要確認：" + told + "。1階の開口の中で省いた通し柱の2階の部分です",
                 {{"at", point(base)}, {"supports", under}, {"unclassified", json::array()}, {"unit", "mm"}});
          }
          else if (!startsUpper && std::min(m.a.Z(), m.b.Z()) < *upper - tol &&
                   std::max(m.a.Z(), m.b.Z()) > *upper + tol)
            emit("TMB-01", ids, "pass", "continuous_column", "同じ一本材の柱が2階高さをまたいでいます");
          else if (base.Z() < *upper - tol && !startsUpper)
            emit("TMB-01", ids, "not_applicable", "not_upper_column", "2階の柱ではありません");
          else {
            const auto found = support(m, base, true);
            emit("TMB-01", ids,
                 !found.known.empty()     ? "pass"
                 : !found.unknown.empty() ? "not_evaluated"
                                          : "fail",
                 !found.known.empty()     ? "lower_bearing_found"
                 : !found.unknown.empty() ? "bearing_role_unknown"
                                          : "no_lower_bearing",
                 found.known.empty() ? "柱脚の受け材がないか、接する形の役割を確認できません"
                                     : "柱脚に接する下階の柱・受け梁があります",
                 {{"at", point(base)},
                  {"supports", found.known},
                  {"unclassified", found.unknown},
                  {"unit", "mm"}},
                 {{"contact_tolerance", tol}, {"unit", "mm"}});
          }
        }
        for (const auto& rule : {std::string("COM-02"), std::string("TMB-02")}) {
          if (!wanted.count(rule) || (rule == "TMB-02" && vertical)) continue;
          if (m.role == "sloped_beam") break;  // lane nobori2: a 登り梁's ends are NOB-01
          if (!m.recipe || m.edited || (vertical && xyDistance(m.a, m.b) > tol) ||
              (!vertical && std::abs(m.a.Z() - m.b.Z()) > tol)) {
            missing(rule, m, "編集後の形や斜材の支えは未対応です");
            continue;
          }
          std::optional<std::vector<std::pair<double, double>>> held;  // lane nobori7: the supports along it, when asked
          for (const auto& p :
               vertical ? std::vector<gp_Pnt>{base} : std::vector<gp_Pnt>{m.bottomA, m.bottomB}) {
            const auto found = support(m, p, vertical);
            const bool side = found.known.empty() && found.unknown.empty() && !found.side.empty();
            // Lane frame238b: an end the generator stopped at the upper storey's wall's face (a lean-to's 棟木・母屋 between
            // the wall's columns: in the wall it ran through the wall's brace). What carries it there, a 受け材 on the
            // wall, is not modelled and has no input: not evaluated (never a pass, nor a cantilever's).
            // Lane outerdefault1: also where it touches a 間柱 or a 筋かい at that face (they carry no beam).
            if (!vertical && found.known.empty() && found.side.empty()) {
              const std::string wallEnd = attr(*m.object, "upper_wall_end");
              const bool atStart = p.Distance(m.bottomA) < p.Distance(m.bottomB);
              // The other end stopped at the wall and one support between: this end runs out past that support, a
              // cantilever whose other support (the 受け材 on the wall) is not modelled: not evaluated either.
              if (found.unknown.empty() && wallEnd == (atStart ? "end" : "start")) {
                if (!held) held = supportsUnder(m);
                if (held->size() == 1) {
                  emit(rule, ids, "not_evaluated", "upper_wall_support_not_modelled",
                       "持ち出しの端です。反対の端は上の階の壁の外の面で止めてあり、その受け材（棟木受けなど）を描いていないので、支えは未評価です",
                       {{"at", point(p)}, {"supports", json::array()}, {"unclassified", json::array()}, {"side_joints", json::array()},
                        {"unit", "mm"}},
                       {{"contact_tolerance", tol}, {"unit", "mm"}, {"law", "令3章3節（木造）の横架材の支え：形の確かめ"}});
                  continue;
                }
              }
              if (wallEnd == "both" || wallEnd == (atStart ? "start" : "end")) {
                emit(rule, ids, "not_evaluated", "upper_wall_support_not_modelled",
                     "上の階の壁の外の面で止めた端です。壁に留める受け材（棟木受け・垂木掛けなど）は描いておらず入力も無いので、受けは未評価です",
                     {{"at", point(p)}, {"supports", json::array()}, {"unclassified", json::array()}, {"side_joints", json::array()},
                      {"unit", "mm"}},
                     {{"contact_tolerance", tol}, {"unit", "mm"}, {"law", "令3章3節（木造）の横架材の支え：形の確かめ"}});
                continue;
              }
            }
            // Lane refbuild3: a lowered floor's 大引 stands on its own 床束, one by each end. A steel 床束 is a mark, no member
            // (nothing to touch), and its product is not chosen here: told with the distance, not evaluated, never a pass.
            if (m.role == "floor_girder" && found.known.empty() && found.unknown.empty() && !side && attr(*m.object, "low_floor") == "true") {
              const std::string own = attr(*m.object, "frame_key") + "/post/";
              std::optional<double> nearest;
              for (const Object& o : d.objects()) {
                if (o.isContainer() || attr(o, "kind") != "floor_post" || attr(o, "frame_key").rfind(own, 0) != 0) continue;
                const Bnd_Box box = d.worldBounds(o);
                if (box.IsVoid()) continue;
                const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
                const double away = xyDistance(p, gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, 0));
                if (!nearest || away < *nearest) nearest = away;
              }
              if (nearest && *nearest < 150) {
                emit(rule, ids, "not_evaluated", "floor_post_product_missing",
                     "下げた床の大引の端です。端から " + std::to_string(std::llround(*nearest)) +
                         " mm の床束で受けます（土台・立上りには掛けていません）。床束の高さと製品を確かめるまで、支えは未評価です",
                     {{"at", point(p)}, {"supports", json::array()}, {"unclassified", json::array()}, {"side_joints", json::array()},
                      {"end_to_post", std::round(*nearest)}, {"unit", "mm"}},
                     {{"contact_tolerance", tol}, {"unit", "mm"}, {"law", "令3章3節（木造）の横架材の支え：形の確かめ"}});
                continue;
              }
            }
            // Lane nobori7 (nobori5 §4 B'5): an end with nothing under it, past the outermost of two or more supports
            // along the member (a 棟木・母屋 run out to the verge, a 桁 out to the eave): a cantilever (片持ち), whose end
            // needs no support. Its overhang and the span inside it are told for reference (no law value: the section
            // decides; SEC-01).
            if (!vertical && found.known.empty() && found.unknown.empty() && !side) {
              if (!held) held = supportsUnder(m);
              const double length = m.bottomA.Distance(m.bottomB);
              const bool atA = p.Distance(m.bottomA) < p.Distance(m.bottomB);
              if (held->size() >= 2) {
                const double over = atA ? held->front().first : length - held->back().second;
                const auto& near = atA ? held->front() : held->back();
                const auto& next = atA ? (*held)[1] : (*held)[held->size() - 2];
                const double inside = std::abs((near.first + near.second) / 2 - (next.first + next.second) / 2);
                if (over > tol) {
                  // longer than the span inside it: not a verge's run-out but a beam reaching out; its section decides
                  const bool reach = over > inside;
                  emit(rule, ids, reach ? "not_evaluated" : "pass", reach ? "long_cantilever" : "cantilever_end",
                       std::string(reach ? "持ち出しの端（片持ち）ですが、内側の支点間より長く持ち出しています。断面で確かめます。"
                                         : "持ち出しの端（片持ち）で、受けは要りません。") +
                           "参考：持ち出し " + std::to_string(static_cast<long long>(std::llround(over))) +
                           " mm、内側の支点間 " + std::to_string(static_cast<long long>(std::llround(inside))) +
                           " mm（持ち出しの長さの法の値は無く、断面で確かめます）",
                       {{"at", point(p)},
                        {"supports", json::array()},
                        {"unclassified", json::array()},
                        {"side_joints", json::array()},
                        {"cantilever", std::round(over)},
                        {"back_span", std::round(inside)},
                        {"ratio", inside > 1 ? std::round(over / inside * 100) / 100 : 0.0},
                        {"unit", "mm"}},
                       {{"contact_tolerance", tol}, {"unit", "mm"}, {"reference", "持ち出しの長さの目安は法に無い（断面照査 SEC-01 は未実施）"}});
                  continue;
                }
              }
              // docs/lanes/codereview18.md: a piece over one place only that goes on from another timber in its line (a 桁 lengthened
              // to the verge): held up when the two are one timber, or their joint carries the bending; neither is known here.
              if (held->size() == 1) {
                const gp_Pnt& far = atA ? m.bottomB : m.bottomA;
                const gp_Vec along(m.bottomA, m.bottomB);
                const bool goesOn = along.Magnitude() > 1 && std::any_of(members.begin(), members.end(), [&](const Member& o) {
                  if (o.object->id == m.object->id || !beam(o.role)) return false;
                  const gp_Vec other(o.bottomA, o.bottomB);
                  if (other.Magnitude() < 1 || other.Crossed(along).Magnitude() > 0.01 * other.Magnitude() * along.Magnitude()) return false;
                  return std::min(far.Distance(o.bottomA), far.Distance(o.bottomB)) < 150;
                });
                if (goesOn) {
                  const double over = atA ? held->front().first : length - held->back().second;
                  emit(rule, ids, "not_evaluated", "cantilever_one_support",
                       "持ち出しの短い材の端です。支える所は 1 か所だけなので、続く材と 1 本の材にするか、曲げの伝わる継手にします。続き方が分からないので未評価です。参考：持ち出し " +
                           std::to_string(static_cast<long long>(std::llround(over))) + " mm",
                       {{"at", point(p)}, {"supports", json::array()}, {"unclassified", json::array()}, {"side_joints", json::array()},
                        {"cantilever", std::round(over)}, {"unit", "mm"}},
                       {{"contact_tolerance", tol}, {"unit", "mm"}, {"law", "令3章3節（木造）の横架材の支え：形の確かめ"}});
                  continue;
                }
              }
            }
            emit(rule, ids,
                 !found.known.empty()     ? "pass"
                 : !found.unknown.empty() || side ? "not_evaluated"
                                          : "fail",
                 !found.known.empty()     ? "bearing_contact"
                 : !found.unknown.empty() ? "bearing_role_unknown"
                 : side                   ? "side_joint_specification_missing"
                                          : "bearing_not_found",
                 !found.known.empty() ? "端部の下側に受け材との接触があります（接合耐力は未評価）"
                 : side ? "端部が同じ高さの梁の側面に取り付いています。仕口の仕様・耐力は未評価です"
                        : "端部の受け材がないか、接する形の役割を確認できません",
                 {{"at", point(p)},
                  {"supports", found.known},
                  {"unclassified", found.unknown},
                  {"side_joints", found.side},
                  {"unit", "mm"}},
                 {{"contact_tolerance", tol}, {"unit", "mm"}});
          }
        }
      }
      if (m.role == "through_column" && wanted.count("TMB-03")) {
        const auto first = level(m, "first_fl"), second = level(m, "second_fl");
        if (!m.recipe || m.edited || !first || !second)
          missing("TMB-03", m, "一本材の連続性、1FL・2FLを確認できません");
        else {
          const bool continuous = std::min(m.a.Z(), m.b.Z()) <= *first + tol &&
                                  std::max(m.a.Z(), m.b.Z()) >= *second - tol && xyDistance(m.a, m.b) <= tol;
          emit("TMB-03", ids, continuous ? "pass" : "fail",
               continuous ? "spans_both_storeys" : "not_continuous",
               continuous ? "未編集の一本材が1FLから2FLまで続きます"
                          : "通し柱の芯が両階を連続して通っていません",
               {{"start_z", std::min(m.a.Z(), m.b.Z())},
                {"end_z", std::max(m.a.Z(), m.b.Z())},
                {"unit", "mm"}},
               {{"first_fl", *first}, {"second_fl", *second}, {"unit", "mm"}});
        }
      }
    }
    if (wanted.count("MOD-02"))
      for (const auto& [id, manifest] : manifests) {
        if ((!scope.empty() && scope != id) || !manifest.is_object() || !manifest.contains("allocation"))
          continue;
        for (const auto& [target, unused] : manifest.at("allocation").items())
          if (!d.find(target))
            emit("MOD-02", {id}, "fail", "allocation_member_missing", "割付に記録した部材が削除されています",
                 {{"missing_id", target}});
      }
    // Lane roofux1fix, MOD-03: the roofs the frame was made to, changed since. Nothing is said of a frame that fits them (nor of one
    // made before they were kept with it).
    if (wanted.count("MOD-03"))
      for (const auto& off : framesOffTheirRoofs(d)) {
        if (!scope.empty() && scope != off.frame) continue;
        std::vector<std::string> targets{off.frame};
        for (const auto& id : off.roofs)
          if (d.find(id)) targets.push_back(id);
        emit("MOD-03", targets, "fail", "roof_changed", off.text, {{"roofs", off.roofs}, {"changed", off.changed}},
             {{"tolerance", 1.0}, {"unit", "mm"}, {"fix", {{"command", "generate_frame"}, {"replace", off.frame}}}});
      }
    // ---- Lane nobori2 (docs/406 その 22, docs/lanes/nobori2.md): the 登り梁 (sloped_beam) ----
    // NOB-01 both ends carried; NOB-02 the 棟木・母屋 under them carried at the grid crossings; NOB-03 the level
    // frame (令46条3項・平28国交告691号) with the 品確法 roof-face row for reference; NOB-04 振れ止め (令46条3項);
    // NOB-05 the joints' fastening (令47条・平12建告1460号 三号); NOB-06 the interior columns' load (a notice).
    const bool anySloped = std::any_of(members.begin(), members.end(), [](const Member& m) { return m.role == "sloped_beam"; });
    // A frame without 登り梁 (a 和小屋) reads as before: the NOB rules only when asked for by name.
    if (!anySloped && !options.contains("rules"))
      for (auto it = wanted.begin(); it != wanted.end();) it = it->rfind("NOB-", 0) == 0 ? wanted.erase(it) : std::next(it);
    const json lawSource = {
        {"order", {{"name", "建築基準法施行令"}, {"url", "https://laws.e-gov.go.jp/law/325CO0000000338"}, {"read", "2026-12-09"}}},
        {"notice_691",
         {{"name", "平成28年国土交通省告示第691号（床組及び小屋ばり組に木板その他これに類するものを打ち付ける基準）"},
          {"url", "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006586.pdf"}}},
        {"notice_1460",
         {{"name", "平成12年建設省告示第1460号（木造の継手及び仕口の構造方法）"},
          {"url", "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf"},
          {"read", "2026-12-12"}}}};  // lane frame238: read again (第三号), the same as joint_specs' hardware row
    if (anySloped) {
      const auto touching = [&](const Member& a, const Member& b) {
        if (a.bounds.IsVoid() || b.bounds.IsVoid() || a.shape.IsNull() || b.shape.IsNull()) return false;
        Bnd_Box box = a.bounds;
        box.Enlarge(tol);
        if (box.IsOut(b.bounds)) return false;
        // lane bwspeed: kept by the two shapes' keys and the tolerance (CheckMemo.h)
        std::string key;
        if (checkmemo::enabled() && !memoKeyOf(a).empty() && !memoKeyOf(b).empty())
          key = memoKeyOf(a) + "|" + memoKeyOf(b) + checkmemo::bits({tol});
        return checkmemo::remember("touching", key, std::function<bool()>([&] {
          BRepExtrema_DistShapeShape distance(a.shape, b.shape);
          return distance.IsDone() && distance.Value() <= tol;
        }));
      };
      const auto attribute = [](const Member& m, const char* key) { return attr(*m.object, key); };
      std::map<std::string, std::set<const Member*>> carriers;  // 棟木・母屋 under the 登り梁, per frame
      std::map<std::string, std::vector<const Member*>> slopedByFrame;
      // NOB-01: each 登り梁 carried towards both its ends (a 桁・母屋・棟木・梁 it sits on or a 棟木・隅木・谷木・梁 it
      // frames into, on each side of its middle).
      static const std::set<std::string> passing = {"sloped_beam", "eave_arm", "blocking", "horizontal_brace", "rafter", "brace", "stud"};
      for (const auto& m : members) {
        if (m.role != "sloped_beam") continue;
        slopedByFrame[m.frame].push_back(&m);
        // (the contacts are also what NOB-02 and NOB-06 start from: the 棟木・母屋 under the 登り梁)
        if (!m.selected || !(wanted.count("NOB-01") || wanted.count("NOB-02") || wanted.count("NOB-06"))) continue;
        if (!m.recipe || m.edited) {
          missing("NOB-01", m, "編集した登り梁の支えは未対応です");
          continue;
        }
        const bool aLow = m.bottomA.Z() <= m.bottomB.Z();
        const gp_Pnt low = aLow ? m.bottomA : m.bottomB, high = aLow ? m.bottomB : m.bottomA;
        const double length = low.Distance(high);
        auto found = contacts(m, low, high, [&](const Member& o) { return !passing.count(o.role); });
        // An end framed in at an angle (a 配付け against a 隅木・谷木: its nearer corner at the other's face, its
        // middle line short of it) touches by its solid, not its middle line: the nearest point, along the beam.
        {
          Bnd_Box box = m.bounds;
          box.Enlarge(tol);
          const gp_Vec unit = length > 1 ? gp_Vec(low, high) / length : gp_Vec(0, 0, 1);
          for (const auto& other : members) {
            if (other.object == m.object || passing.count(other.role) || other.shape.IsNull() || other.bounds.IsVoid() ||
                box.IsOut(other.bounds) ||
                std::any_of(found.begin(), found.end(), [&](const Contact& c) { return c.other == &other; }))
              continue;
            // lane bwspeed: the distance and its first point on m, kept by the two shapes' keys (CheckMemo.h)
            std::string key;
            if (checkmemo::enabled() && !memoKeyOf(m).empty() && !memoKeyOf(other).empty())
              key = memoKeyOf(m) + "|" + memoKeyOf(other);
            const auto nearest = checkmemo::remember("distance", key, std::function<checkmemo::Shared()>([&] {
              checkmemo::Shared o;
              BRepExtrema_DistShapeShape distance(m.shape, other.shape);
              if (!distance.IsDone() || distance.NbSolution() < 1) {
                o.failed = true;
                return o;
              }
              o.volume = distance.Value();
              o.points.push_back(distance.PointOnShape1(1));
              return o;
            }));
            if (nearest.failed || nearest.volume > tol) continue;
            const double s = std::clamp(gp_Vec(low, nearest.points.front()).Dot(unit), 0.0, length);
            found.push_back({&other, s, s});
          }
        }
        json supports = json::array(), points = json::array();
        bool lowKnown = false, highKnown = false, lowAny = false, highAny = false;
        for (const auto& c : found) {
          const bool known = column(c.other->role) || beam(c.other->role) || c.other->role == "roof_post" ||
                             c.other->role == "hip_rafter" || c.other->role == "valley_rafter";
          const bool lowSide = c.from <= length / 2, highSide = c.to >= length / 2;
          (lowSide ? (known ? lowKnown : lowAny) : (known ? highKnown : highAny)) = true;
          if (lowSide && highSide) (known ? highKnown : highAny) = true;
          const gp_Pnt at = along(low, high, (c.from + c.to) / 2);
          supports.push_back({{"id", c.other->object->id},
                              {"role", c.other->role},
                              {"from_mm", std::round(c.from)},
                              {"to_mm", std::round(c.to)},
                              {"end", c.to - c.from < 2 * tol + 10 ? "framed_in" : "bearing"},
                              {"at", point(at)}});
          points.push_back(point(at));
          if (c.other->role == "ridge" || c.other->role == "purlin") carriers[m.frame].insert(c.other);
        }
        const bool ok = lowKnown && highKnown;
        const bool unknown = !ok && (lowKnown || lowAny) && (highKnown || highAny);
        json ends = json::array();
        if (!lowKnown && !lowAny) ends.push_back(point(low)), points.push_back(point(low));
        if (!highKnown && !highAny) ends.push_back(point(high)), points.push_back(point(high));
        emit("NOB-01", {m.object->id}, ok ? "pass" : unknown ? "not_evaluated" : "fail",
             ok ? "both_ends_supported" : unknown ? "support_role_unknown" : "end_without_support",
             ok ? "登り梁の下側（水下）と上側（水上）の両方に、載る・取り付く横架材があります（仕口の緊結は NOB-05、耐力は未評価）"
             : unknown ? "登り梁の端の受けの役割が分かりません（架構で作った部材でない物に当たっています）"
                       : "登り梁の端（水下か水上）に、載る・取り付く横架材がありません",
             {{"supports", supports},
              {"unsupported_ends", ends},
              {"points", points},
              {"low_end", attribute(m, "low_end")},
              {"high_end", attribute(m, "high_end")},
              {"length", std::round(length)},
              {"unit", "mm"}},
             {{"contact_tolerance", tol}, {"unit", "mm"}, {"law", "令3章3節（木造）の横架材の支え：形の確かめ。接合耐力は未評価"}});
      }
      // NOB-02: the 棟木・母屋 that carry 登り梁, carried by two supports or more (a column, a 束 or a beam under them);
      // lane nobori7 (nobori5 §4 B2・B'6): between them the member spans by bending, so what is judged is the distance
      // between supports, as 工程 8 (loads: 令84条 のもや, 支点間 4 m 以下) counts it: the grid crossings between are
      // told, not failed.
      for (const auto& [frame, set] : carriers)
        for (const Member* r : set) {
          if (!r->selected || !wanted.count("NOB-02")) continue;
          if (!r->recipe || r->edited) {
            missing("NOB-02", *r, "編集した棟木・母屋の支えは未対応です");
            continue;
          }
          const gp_Pnt p = r->bottomA, q = r->bottomB;
          const double length = p.Distance(q);
          const auto found = contacts(*r, p, q, [&](const Member& o) {
            return column(o.role) || o.role == "roof_post" || (beam(o.role) && o.role != "ridge" && o.role != "purlin" &&
                                                                 o.role != "sloped_beam");
          });
          std::vector<std::pair<double, double>> held;
          json supports = json::array();
          std::vector<std::string> targets{r->object->id};
          for (const auto& c : found) {
            held.push_back({c.from, c.to});
            supports.push_back({{"id", c.other->object->id}, {"role", c.other->role}, {"at", point(along(p, q, (c.from + c.to) / 2))}});
            if (column(c.other->role) || c.other->role == "roof_post") targets.push_back(c.other->object->id);
          }
          std::sort(held.begin(), held.end());
          json spans = json::array();
          double longest = 0;
          for (std::size_t k = 0; k + 1 < held.size(); ++k) {
            const double span = (held[k + 1].first + held[k + 1].second) / 2 - (held[k].first + held[k].second) / 2;
            spans.push_back(std::round(span));
            longest = std::max(longest, span);
          }
          // the grid's crossings between supports (where a post could go): told
          json crossings = json::array(), points = json::array();
          if (held.size() >= 2)
            if (const auto* grid = gridFor(*r); grid)
              if (const auto* g = std::get_if<GroupNode>(&grid->recipe.base); g && g->grid) {
                const auto toGrid = d.worldTransform(*grid).Inverted();
                const gp_Pnt a = p.Transformed(toGrid), b = q.Transformed(toGrid);
                std::vector<double> stations;
                for (const auto& axis : g->grid->x)
                  if (std::abs(b.X() - a.X()) > 1e-6) stations.push_back((axis.offset - a.X()) / (b.X() - a.X()) * length);
                for (const auto& axis : g->grid->y)
                  if (std::abs(b.Y() - a.Y()) > 1e-6) stations.push_back((axis.offset - a.Y()) / (b.Y() - a.Y()) * length);
                for (const double s : stations) {
                  if (s <= held.front().second + tol || s >= held.back().first - tol) continue;
                  if (std::any_of(held.begin(), held.end(), [&](const auto& h) { return s >= h.first - tol && s <= h.second + tol; }))
                    continue;
                  crossings.push_back({{"at", point(along(p, q, s))}});
                }
              }
          // the long spans' middles, to see where they are
          constexpr double table = 4000;  // 令84条 表「木造のもや」：支点間の距離 4 m 以下まで（Loads.cpp purlin_4m）
          for (std::size_t k = 0; k + 1 < held.size(); ++k) {
            const double a0 = (held[k].first + held[k].second) / 2, a1 = (held[k + 1].first + held[k + 1].second) / 2;
            if (a1 - a0 > table + 1) points.push_back(point(along(p, q, (a0 + a1) / 2)));
          }
          const bool two = held.size() >= 2, within = longest <= table + 1;
          const std::string name = r->role == "ridge" ? "棟木" : "母屋";
          emit("NOB-02", targets, !two ? "fail" : within ? "pass" : "not_evaluated",
               !two ? "fewer_than_two_supports" : within ? "span_within_load_table" : "span_beyond_load_table",
               !two ? "登り梁を受ける" + name + "を下で受ける柱・束・梁が 2 か所より少ないです"
               : within
                   ? "登り梁を受ける" + name + "は柱・束・梁 " + std::to_string(held.size()) + " か所で受け、支点間は最大 " +
                         std::to_string(static_cast<long long>(std::llround(longest))) +
                         " mm です（令84条のもやの表の範囲。断面・たわみは SEC-01 で未評価）"
                   : "登り梁を受ける" + name + "の支点間が " + std::to_string(static_cast<long long>(std::llround(longest))) +
                         " mm で、令84条の表（もやの支点間 4 m 以下まで）に行が無く、屋根の重さを決められません。棟持ち柱・束を足すか、"
                         "構造計算で確かめます",
               {{"supports", supports},
                {"spans", spans},
                {"max_span", std::round(longest)},
                {"overhang_start", held.empty() ? json(nullptr) : json(std::round(held.front().first))},
                {"overhang_end", held.empty() ? json(nullptr) : json(std::round(length - held.back().second))},
                {"crossings_between", crossings},
                {"points", points},
                {"unit", "mm"}},
               {{"contact_tolerance", tol},
                {"unit", "mm"},
                {"load_table_span", table},
                {"law", "令84条 表（木造のもや：支点間の距離が四メートル以下の場合）。工程 8 の屋根の重さと同じ数え方"}});
        }
      const std::vector<VergeArmRow> vergeRows = wanted.count("NOB-08") ? vergeArmRows(d) : std::vector<VergeArmRow>{};  // lane roofparts1
      // NOB-03, NOB-04, NOB-05, NOB-06: per frame with 登り梁.
      for (const auto& [frame, beams] : slopedByFrame) {
        if (std::none_of(beams.begin(), beams.end(), [](const Member* b) { return b->selected; })) continue;
        const auto manifest = manifests.find(frame);
        const json inputs = manifest != manifests.end() && manifest->second.is_object()
                                ? manifest->second.value("inputs", json::object()).value("noboribari", json::object())
                                : json::object();
        std::vector<std::string> beamIds;
        double steepest = 0;
        for (const auto* b : beams) {
          beamIds.push_back(b->object->id);
          const double run = xyDistance(b->a, b->b);
          if (run > 1) steepest = std::max(steepest, std::atan(std::abs(b->a.Z() - b->b.Z()) / run) * 180 / std::acos(-1.0));
        }
        // NOB-03: a 火打ち at each outer corner of the 桁 recorded for the zone, or the roof's boards (not evaluated).
        if (wanted.count("NOB-03")) {
          const json corners = manifest != manifests.end() && manifest->second.is_object()
                                   ? manifest->second.value("nobori_corners", json::array())
                                   : json::array();
          const std::string diaphragm = inputs.is_object() ? inputs.value("diaphragm", std::string("hiuchi")) : "hiuchi";
          if (corners.empty())
            emit("NOB-03", beamIds, "not_evaluated", "corners_not_recorded",
                 "登り梁の区域の桁の隅角が架構の記録にありません（この版より前に作った架構）。架構を作り直すと照らせます",
                 {}, {{"law", "令46条3項・平28国交告691号 一"}, {"source", lawSource}});
          else if (diaphragm == "roof_sheathing")
            emit("NOB-03", beamIds, "not_evaluated", "roof_sheathing_equivalence_not_evaluated",
                 "水平構面を屋根面の板材でとる選び（火打ちなし）。平28国交告691号 二は根太・はり（間隔 500 mm 以下）に厚さ 30・幅 "
                 "180 mm 以上の板材を N90 @60 以下で打ち、横架材の上端と根太等の上端を同じ高さにする形で、登り梁の屋根面の合板がこれと"
                 "「同等以上」かは照らせません（構造計算か、評価の資料で確かめます）",
                 {{"corners", corners.size()}, {"diaphragm", diaphragm}}, {{"law", "令46条3項・平28国交告691号 二"}, {"source", lawSource}});
          else {
            json found = json::array(), lacking = json::array(), points = json::array();
            std::vector<std::string> targets;
            for (const auto& c : corners) {
              const gp_Pnt at(c.at("at")[0].get<double>(), c.at("at")[1].get<double>(), c.at("at")[2].get<double>());
              // the corner in the world (the record is in the frame's coordinates)
              gp_Pnt world = at;
              if (const auto* f = d.find(frame)) world = at.Transformed(d.worldTransform(*f));
              const Member* brace = nullptr;
              for (const auto& o : members) {
                if (o.role != "horizontal_brace" || !o.recipe) continue;
                if (xyDistance(o.a, world) > 1500 || xyDistance(o.b, world) > 1500) continue;
                if (std::abs(o.a.Z() - world.Z()) > 150 || std::abs(o.b.Z() - world.Z()) > 150) continue;
                brace = &o;
                break;
              }
              if (brace) {
                found.push_back({{"at", point(world)}, {"brace", brace->object->id}});
                targets.push_back(brace->object->id);
              } else {
                lacking.push_back({{"at", point(world)}});
                points.push_back(point(world));
              }
            }
            if (targets.empty()) targets = beamIds;
            emit("NOB-03", targets, lacking.empty() ? "pass" : "fail",
                 lacking.empty() ? "corner_braces_found" : "corner_brace_missing",
                 lacking.empty() ? "登り梁の区域の桁の隅角（出隅）に火打ちがあります（平28国交告691号 一）"
                                 : "登り梁の区域の桁の隅角（出隅） " + std::to_string(lacking.size()) +
                                       " か所に火打ちがありません（平28国交告691号 一。小屋梁が無いので桁の高さで入れます）",
                 {{"corners", found}, {"lacking", lacking}, {"points", points}, {"diaphragm", diaphragm}},
                 {{"law", "令46条3項・平28国交告691号 一（隅角に火打ち材）"}, {"source", lawSource}});
          }
          // For reference only: the 品確法 (評価方法基準) roof-face rows; not a building-standard rule.
          emit("NOB-03", beamIds, "not_evaluated", "reference_housing_performance",
               "参考（品確法の評価方法基準。建築基準法の仕様規定ではありません）：屋根面の存在床倍率は、構造用合板等 9 mm 以上を"
               "たる木に N50 @150 以下で打つ時 勾配 30° 以下 0.7・45° 以下 0.5、板材（厚さ 9・幅 180 以上）0.2・0.1。"
               "登り梁に直に張る屋根面がこの行に入るかは字からは決まりません",
               {{"steepest_pitch_deg", std::round(steepest * 10) / 10},
                {"band", steepest <= 30 + 1e-9 ? "30°以下" : steepest <= 45 + 1e-9 ? "45°以下" : "45°超（表に無い）"}},
               {{"reference",
                 {{"name", "評価方法基準（平13国交告1347号、令6国交告1000号まで）1-1(3)ホ 屋根面の存在床倍率"},
                  {"url", "https://www1.mlit.go.jp/jutakukentiku/house/content/001753323.pdf"},
                  {"page", "PDF p16"},
                  {"rows",
                   {{{"row", "(11)"}, {"what", "構造用合板等 9 mm 以上・たる木に N50 @150 以下・勾配 45° 以下"}, {"factor", 0.5}},
                    {{"row", "(12)"}, {"what", "同・勾配 30° 以下"}, {"factor", 0.7}},
                    {{"row", "(13)"}, {"what", "板材 9 mm 以上・幅 180 mm 以上・勾配 45° 以下"}, {"factor", 0.1}},
                    {{"row", "(14)"}, {"what", "同・勾配 30° 以下"}, {"factor", 0.2}}}}}},
                {"normative", "reference"}});
        }
        // NOB-04: 振れ止め: a 転び止め against each 登り梁.
        if (wanted.count("NOB-04")) {
          std::vector<std::string> without, blocks;
          json points = json::array();
          for (const auto* b : beams) {
            bool held = false;
            // Lane houses6a: a 登り梁 stopped at the 桁's inner face and at a 隅木・谷木 rests on nothing a 転び止め could stand
            // on: the 転び止め over the 桁 hold its 軒の腕木, fastened to its side.
            const auto armKey = b->object->attributes.find("eave_arm");
            const Member* arm = nullptr;
            if (armKey != b->object->attributes.end())
              for (const auto& o : members)
                if (o.role == "eave_arm" && o.object->attributes.count("frame_key") && o.object->attributes.at("frame_key") == armKey->second) arm = &o;
            for (const auto& o : members)
              if (o.role == "blocking" && (touching(*b, o) || (arm && touching(*arm, o)))) {
                held = true;
                if (std::find(blocks.begin(), blocks.end(), o.object->id) == blocks.end()) blocks.push_back(o.object->id);
              }
            if (!held) {
              without.push_back(b->object->id);
              points.push_back(point(gp_Pnt((b->a.X() + b->b.X()) / 2, (b->a.Y() + b->b.Y()) / 2, (b->a.Z() + b->b.Z()) / 2)));
            }
          }
          const bool off = inputs.is_object() && inputs.contains("blocking") && inputs.at("blocking") == false;
          emit("NOB-04", without.empty() ? blocks : without, without.empty() ? "pass" : "fail",
               without.empty() ? "blocking_found" : "blocking_missing",
               without.empty() ? "登り梁のどれにも、または横に留めた軒の腕木に、転び止め（振れ止め）が取り付いています（令46条3項。腕木の留め付けは評価していません）"
                               : "転び止め（振れ止め）が取り付いていない登り梁が " + std::to_string(without.size()) + " 本あります" +
                                     (off ? "（転び止めを作らない選び：noboribari.blocking false）" : "") +
                                     "。令46条3項は小屋組に振れ止めを求めます（構造計算で確かめた時を除く）",
               {{"sloped_beams", beams.size()}, {"without", without.size()}, {"blocks", blocks.size()}, {"points", points}},
               {{"law", "令46条3項（小屋組には振れ止めを設ける）"}, {"source", lawSource}});
        }
        // NOB-05: the joints at each end: the fastening (a hardware product) is the input that 告示1460号 三号 asks
        // for (ボルト締・かすがい打・込み栓打その他で存在応力を伝える緊結); the form alone (乗せ掛け…) is not it.
        if (wanted.count("NOB-05")) {
          std::map<std::tuple<std::string, std::string, std::string>, std::vector<std::string>> groups;
          for (const auto* b : beams) {
            const std::string lowEnd = attribute(*b, "low_end"), highEnd = attribute(*b, "high_end");
            groups[{lowEnd == "eave" ? "eave:" + attribute(*b, "eave_joint") : "upper:" + lowEnd,
                    lowEnd == "eave" ? attribute(*b, "eave_hardware") : attribute(*b, "ridge_hardware"), "low"}]
                .push_back(b->object->id);
            groups[{"upper:" + highEnd + (highEnd == "ridge" ? "/" + attribute(*b, "ridge_joint") : std::string()),
                    attribute(*b, "ridge_hardware"), "high"}]
                .push_back(b->object->id);
          }
          // Lane refbuild5: the 軒の腕木's own fastening (to the 桁 and to the 登り梁's side).
          {
            std::map<std::string, std::vector<std::string>> byHardware;
            for (const auto& o : members)
              if (o.role == "eave_arm" && o.frame == frame) byHardware[attribute(o, "arm_hardware")].push_back(o.object->id);
            for (const auto& [hardware, ids] : byHardware)
              emit("NOB-05", ids, hardware.empty() ? "not_evaluated" : "pass", hardware.empty() ? "fastening_missing" : "fastening_given",
                   hardware.empty() ? "軒の腕木を桁と登り梁の側面に留める方法（金物・ねじ）が入力されていません。軒は風で吹き上げられるので、留め付けが要ります"
                                    : "軒の腕木の留め付けの方法（「" + hardware + "」）の入力があります（耐力と、吹き上げなどの存在応力の比べは未評価）",
                   {{"joint", "eave_arm"}, {"hardware", hardware}, {"end", "eave_arm"}, {"count", ids.size()}},
                   {{"law", "令47条1項・平12建告1460号 三号（ボルト締、かすがい打、込み栓打その他の構造方法で存在応力を伝えるように緊結）"},
                    {"source", lawSource},
                    {"input", "noboribari.eave_arm_hardware"}});
          }
          for (const auto& [key, ids] : groups) {
            const auto& [joint, hardware, side] = key;
            const bool given = !hardware.empty();
            const std::string place = joint.rfind("eave:", 0) == 0 ? "軒（桁）側" : "棟・上端側";
            emit("NOB-05", ids, given ? "pass" : "not_evaluated", given ? "fastening_given" : "fastening_missing",
                 given ? "登り梁の" + place + "の仕口に緊結の方法（金物「" + hardware +
                             "」）の入力があります（製品の耐力と存在応力の比べは未評価）"
                       : "登り梁の" + place + "の仕口の緊結の方法（金物）が入力されていません。仕口の形だけでは平12建告1460号 三号の緊結になりません",
                 // (lane frame238: the same reading as joint_specs' hardware_product row: a product given passes, its
                 // strength against the existing stress is not computed)
                 {{"joint", joint}, {"hardware", hardware}, {"end", side}, {"count", ids.size()}},
                 {{"law", "令47条1項・平12建告1460号 三号（ボルト締、かすがい打、込み栓打その他の構造方法で存在応力を伝えるように緊結）"},
                  {"source", lawSource},
                  {"input", side == "low" && joint.rfind("eave:", 0) == 0 ? "noboribari.eave_hardware" : "noboribari.ridge_hardware"}});
          }
        }
        // Lane refbuild5, NOB-07: each 軒の腕木 on the 桁 and along the side of a 登り梁 inside it (the two that keep it from
        // turning over the 桁); its run back against twice its reach out (慣行の目安); a 登り梁 whose arm is gone.
        if (wanted.count("NOB-07")) {
          for (const auto& arm : members) {
            if (arm.role != "eave_arm" || arm.frame != frame || !arm.selected) continue;
            if (!arm.recipe || arm.edited) {
              missing("NOB-07", arm, "編集した軒の腕木の支えは未対応です");
              continue;
            }
            const bool aLow = arm.bottomA.Z() <= arm.bottomB.Z();
            const gp_Pnt low = aLow ? arm.bottomA : arm.bottomB, high = aLow ? arm.bottomB : arm.bottomA;
            const double length = low.Distance(high), run = xyDistance(low, high), flat = length > 1 ? run / length : 1;
            const auto plates = contacts(arm, low, high, [&](const Member& o) { return o.role == "eave_beam"; });
            std::optional<double> plate;  // in plan from the eave end
            std::vector<std::string> targets{arm.object->id};
            for (const auto& c : plates) {
              // (across it: a gable's 桁 beside it runs along it)
              const double cx = c.other->b.X() - c.other->a.X(), cy = c.other->b.Y() - c.other->a.Y(), cl = std::hypot(cx, cy);
              if (cl < 1 || std::abs(cx * (high.Y() - low.Y()) - cy * (high.X() - low.X())) / (cl * run) < .5) continue;
              const double at = ((c.other->a.X() - low.X()) * cy - (c.other->a.Y() - low.Y()) * cx) /
                                ((high.X() - low.X()) * cy - (high.Y() - low.Y()) * cx) * run;  // where their axes cross
              if (!plate) targets.push_back(c.other->object->id);
              plate = plate ? std::min(*plate, at) : at;
            }
            double held = 0;
            for (const auto* b : beams) {
              if (!plate || !touching(arm, *b)) continue;
              const auto station = [&](const gp_Pnt& p) {
                return ((p.X() - low.X()) * (high.X() - low.X()) + (p.Y() - low.Y()) * (high.Y() - low.Y())) / run;
              };
              const double to = std::min(run, std::max(station(b->a), station(b->b))) - *plate;
              if (to > held) held = to;
              targets.push_back(b->object->id);
            }
            const double reach = plate.value_or(0);
            const bool shape = plate && held > 100;
            const bool enough = shape && held >= 2 * reach - 20;
            const std::string sizes = "桁芯から外へ " + std::to_string(std::llround(reach)) + " mm、登り梁の側面に沿って内へ " +
                                      std::to_string(std::llround(held)) + " mm";
            emit("NOB-07", targets, !shape ? "fail" : enough ? "pass" : "not_evaluated",
                 !plate ? "eave_arm_without_plate" : !shape ? "eave_arm_loose_inside" : enough ? "eave_arm_held" : "eave_arm_short_back",
                 !plate   ? "軒の腕木の下に桁がありません"
                 : !shape ? "軒の腕木の室内側が登り梁の側面に沿っていません（桁の上で回ります）"
                 : enough ? "軒の腕木は桁に載り、室内側は登り梁の側面に沿っています（" + sizes + "）。形の確かめで、曲げ・たわみ・吹き上げ・留め付けの強さは未評価です"
                          : "軒の腕木の引き込みが、出る長さの 2 倍（慣行の目安・要確認）より短いです（" + sizes + "）。断面と留め付けで確かめます",
                 {{"overhang", std::round(reach)}, {"back", std::round(held)}, {"points", json::array({point(plate ? along(low, high, reach / flat) : low)})}, {"unit", "mm"}},
                 {{"contact_tolerance", tol}, {"unit", "mm"}, {"reference", "引き込み 2 倍は慣行の目安（法の値は無い）。強さは断面照査 SEC-01（未実施）"}});
          }
          std::vector<std::string> bare;
          json points = json::array();
          for (const auto* b : beams)
            if (!attribute(*b, "eave_arm").empty() && std::none_of(members.begin(), members.end(), [&](const Member& o) {
                  return o.role == "eave_arm" && touching(*b, o);
                })) {
              bare.push_back(b->object->id);
              points.push_back(point(b->a.Z() < b->b.Z() ? b->a : b->b));
            }
          if (!bare.empty())
            emit("NOB-07", bare, "fail", "eave_arm_missing",
                 "桁の内側で止めた登り梁 " + std::to_string(bare.size()) + " 本の横に、軒を受ける腕木がありません（消したか動かした）。軒が受けられません",
                 {{"without", bare.size()}, {"points", points}}, {{"reference", "架構を作った時は腕木があった登り梁"}});
        }
        // Lane roofparts1, NOB-08: each けらばの腕木 on the gable's 登り梁 and against the one inside (vergeArmRows).
        if (wanted.count("NOB-08"))
          for (const auto& row : vergeRows)
            if (row.frame == frame)
              emit("NOB-08", row.ids, row.status, row.reason, row.message, row.measured,
                   {{"contact_tolerance", 1.0}, {"unit", "mm"}, {"reference", "引き込み 2 倍は慣行の目安（法の値は無い）。強さは断面照査 SEC-01（未実施）"}});
        // NOB-06: the roof's load goes to the outer walls through the 登り梁 and to the columns under the 棟木・母屋:
        // a load per floor area (負担面積) under-counts these interior columns (平成30年度 建築基準整備促進事業 S25).
        if (wanted.count("NOB-06")) {
          std::vector<std::string> posts;
          for (const Member* r : carriers[frame])
            for (const auto& o : members)
              if ((column(o.role) || o.role == "roof_post") && o.recipe && xyDistance(o.a, o.b) <= tol) {
                const double top = std::max(o.a.Z(), o.b.Z());
                if (std::abs(top - std::min(r->bottomA.Z(), r->bottomB.Z())) > tol + 1) continue;
                const double rx = r->b.X() - r->a.X(), ry = r->b.Y() - r->a.Y(), rl = std::hypot(rx, ry);
                if (rl < 1) continue;
                const double off = std::abs(rx * (o.a.Y() - r->a.Y()) - ry * (o.a.X() - r->a.X())) / rl;
                const double t = (rx * (o.a.X() - r->a.X()) + ry * (o.a.Y() - r->a.Y())) / (rl * rl);
                if (off <= tol + 1 && t > -1e-3 && t < 1 + 1e-3 && column(o.role)) posts.push_back(o.object->id);
              }
          if (!posts.empty())
            emit("NOB-06", posts, "not_evaluated", "interior_column_tributary_notice",
                 "注意：登り梁の屋根は荷重が外周の壁と棟木・母屋の下の柱へ流れます。内部の柱の負担を床面積（負担面積）で配ると危険側に"
                 "なる事があります。柱の負担・N値・柱の小径は、棟木・母屋からの荷重で確かめます",
                 {{"columns", posts.size()}},
                 {{"reference",
                   {{"name", "平成30年度 建築基準整備促進事業 S25「断面の大きい軸材料等を用いる木造建築物の技術基準に関する検討」"},
                    {"url", "https://www.mlit.go.jp/common/001288915.pdf"},
                    {"page", "PDF p12"}}}});
        }
      }
    }
    // ---- Lane sway1 (docs/lanes/sway1.md): SWAY-01 the 振れ止め of the 小屋組 (令46条3項), per frame with 小屋束 ----
    // A frame whose 小屋ばり組 the person declared as 平28国交告691号 第三号 (inputs.roof_sway.route notice691_3, 令和5年国交告
    // 第229号): each 小屋束 whose 「小屋束に接する横架材の相互間の垂直距離」 (read as its own length between them) is over
    // 600 mm needs a 小屋貫 (27×105 以上) or a 桁行筋かい (15×90 以上, N50 × 2 at its ends) in the 桁行方向 against it
    // (第三号ホ): fail with the fix, else pass. Any other frame: 令46条3項 asks for 振れ止め with no size: a row to show them
    // on the drawings (not evaluated, never a fail).
    if (wanted.count("SWAY-01")) {
      const json swaySource = {
          {"order", {{"name", "建築基準法施行令 第46条第3項"}, {"url", "https://laws.e-gov.go.jp/law/325CO0000000338"}, {"read", "2026-12-21"}}},
          {"notice_229",
           {{"name", "令和5年国土交通省告示第229号（平成28年国土交通省告示第691号の一部改正：第三号の新設）"},
            {"url", "https://www.mlit.go.jp/jutakukentiku/build/content/001598636.pdf"},
            {"read", "2026-12-21"}}},
          {"advice_588",
           {{"name", "国住指第588号（令和5年3月28日）3．小屋束に接する横架材について"},
            {"url", "https://www.mlit.go.jp/jutakukentiku/build/content/001600650.pdf"},
            {"read", "2026-12-21"}}}};
      std::map<std::string, std::vector<const Member*>> postsByFrame, swayByFrame;
      for (const auto& m : members) {
        if (m.role == "roof_post") postsByFrame[m.frame].push_back(&m);
        if (m.role == "roof_nuki" || m.role == "roof_sway_brace") swayByFrame[m.frame].push_back(&m);
      }
      const auto meets = [&](const Member& a, const Member& b) {
        if (a.bounds.IsVoid() || b.bounds.IsVoid()) return false;
        Bnd_Box box = a.bounds;
        box.Enlarge(tol + 1);
        return !box.IsOut(b.bounds);
      };
      for (const auto& [frame, posts] : postsByFrame) {
        if (std::none_of(posts.begin(), posts.end(), [](const Member* p) { return p->selected; })) continue;
        const auto manifest = manifests.find(frame);
        const json sway = manifest != manifests.end() && manifest->second.is_object()
                              ? manifest->second.value("inputs", json::object()).value("roof_sway", json::object())
                              : json::object();
        const bool route = sway.is_object() && sway.value("route", json()) == "notice691_3";
        const auto& held = swayByFrame[frame];
        std::vector<std::string> ids, over, ok;
        json points = json::array();
        int nuki = 0, braces = 0;
        for (const auto* s : held) (s->role == "roof_nuki" ? nuki : braces)++;
        for (const auto* p : posts) {
          ids.push_back(p->object->id);
          const double h = std::abs(p->b.Z() - p->a.Z());
          if (h <= 600 + 1e-6) continue;
          over.push_back(p->object->id);
          const bool has = std::any_of(held.begin(), held.end(), [&](const Member* s) { return meets(*p, *s); });
          if (!route) continue;
          if (has) {
            ok.push_back(p->object->id);
            continue;
          }
          emit("SWAY-01", {p->object->id}, "fail", "sway_missing_over_600",
               "小屋束の横架材の間 " + std::to_string(std::llround(h)) + " mm（600 mm を超える）に、桁行方向の小屋貫・桁行筋かいが取り付いていません"
               "（平28国交告691号 第三号ホ）。直し方：架構の入力 roof_sway {members: nuki}（小屋貫 27×105）か {members: brace}（桁行筋かい 15×90、"
               "端部 N50 二本以上）で作り直す（generate_frame のプレビュー→適用）。同じ母屋・棟木の下に並ぶ束が無い束（隅木・谷木の下など）は"
               "作り直しでは入らないので、振れ止めを手で入れるか、構造計算（令46条3項ただし書）で確かめます",
               {{"post_height_mm", std::round(h)}, {"point", point(p->a)}, {"route", "notice691_3"}},
               {{"limit_mm", 600},
                {"law", "平28国交告691号 第三号ホ（令和5年国交告第229号）"},
                {"fix", {{"command", "generate_frame"}, {"inputs", {{"roof_sway", {{"members", "nuki"}, {"route", "notice691_3"}}}}}}},
                {"source", swaySource}});
        }
        if (route) {
          if (over.size() == ok.size())
            emit("SWAY-01", over.empty() ? ids : ok, "pass", "sway_over_600_held",
                 over.empty() ? "小屋束の横架材の間はどれも 600 mm 以下です（平28国交告691号 第三号ホの小屋貫・桁行筋かいは要らない）"
                              : "600 mm を超える小屋束 " + std::to_string(over.size()) + " 本のどれにも、小屋貫・桁行筋かいが取り付いています（平28国交告691号 第三号ホ）",
                 {{"posts", posts.size()}, {"over_600", over.size()}, {"nuki", nuki}, {"braces", braces}, {"route", "notice691_3"}},
                 {{"limit_mm", 600}, {"law", "平28国交告691号 第三号ホ（令和5年国交告第229号）"}, {"source", swaySource}});
          continue;
        }
        // Not the 第三号 route: 令46条3項 alone (no size, no 600 mm): show the 振れ止め on the drawings.
        emit("SWAY-01", ids, "not_evaluated", "sway_show_on_drawing",
             "小屋組の振れ止めを図に示します（令46条3項「小屋組には振れ止めを設けなければならない」。寸法・間隔の決まりは無いので要確認。"
             "小屋束 " + std::to_string(posts.size()) + " 本、うち横架材の間が 600 mm を超える物 " + std::to_string(over.size()) + " 本。" +
                 (nuki + braces > 0 ? "架構に小屋貫 " + std::to_string(nuki) + " 本・桁行筋かい " + std::to_string(braces) + " 本があります（小屋伏図・軸組図に出ます）"
                                    : "架構に振れ止めの材はありません（roof_sway で小屋貫・桁行筋かいを作れます）") +
                 "。平28国交告691号 第三号の小屋ばり組と決めた時だけ 600 mm の行で判定します（roof_sway.route）",
             {{"posts", posts.size()}, {"over_600", over.size()}, {"nuki", nuki}, {"braces", braces}},
             {{"law", "令46条3項（小屋組には振れ止めを設ける。寸法の決まりは無い）"}, {"source", swaySource}});
      }
    }
    bool complete = true;
    if (wanted.count("COM-01") && selectedCount > 0) {
      int hits = 0, exempt = 0, unknown = 0, nonSolid = 0, seats = 0, opens = 0;
      // Lane frame238: the table of overlaps read as a 納まり (checks.json clash_allowances), and how many each took.
      const json& allowances = table.at("clash_allowances").at("entries");
      std::map<std::string, int> allowedBy, resolvedBy;
      for (const auto& m : members)
        if (m.selected && !TopExp_Explorer(m.shape, TopAbs_SOLID).More()) {
          ++unknown;
          ++nonSolid;
          emit("COM-01", {m.object->id}, "not_evaluated", "non_solid_geometry",
               "閉じた立体でないため、体積によるぶつかりを評価できません");
        }
      // Lane frame238b: every pair is looked at, by default with no cap. Speed comes from narrowing, never from leaving
      // pairs out: (1) the pairs whose boxes overlap, found by a sweep along X over the boxes sorted by their low X
      // (not every pair of members); (2) of those, the pairs whose oriented boxes (Bnd_OBB of the real shape: tight
      // around a sloped 筋かい・垂木, whose axis-aligned box spans the whole wall or roof) are apart cannot share a
      // solid and skip it; (3) only the rest get their shared solid: clipped when both are convex (ConvexOverlap.h),
      // else the Boolean. An optional pair_budget caps (3); the pairs past it, or whose Boolean fails, are told as not
      // evaluated with their count, never dropped silently.
      const auto collisionStarted = std::chrono::steady_clock::now();
      std::optional<long long> budget;
      if (options.contains("pair_budget")) {
        if (!options.at("pair_budget").is_number_integer() || options.at("pair_budget").get<long long>() < 1)
          throw std::runtime_error("pair_budget must be a whole number of 1 or more");
        budget = options.at("pair_budget").get<long long>();
      }
      const auto candidates = boxOverlapPairs(members);
      std::vector<std::optional<Bnd_OBB>> oriented(members.size());
      const auto orientedOf = [&](std::size_t k) -> const Bnd_OBB& {
        if (!oriented[k]) {
          // lane bwspeed: kept by the shape's key (CheckMemo.h)
          const std::string key = checkmemo::enabled() ? memoKeyOf(members[k]) : std::string();
          oriented[k] = checkmemo::remember("obb", key, std::function<Bnd_OBB()>([&] { return orientedBox(members[k].shape); }));
        }
        return *oriented[k];
      };
      std::vector<std::optional<std::optional<ConvexSolid>>> convex(members.size());
      const auto convexOf = [&](std::size_t k) -> const std::optional<ConvexSolid>& {
        if (!convex[k]) convex[k] = convexSolid(members[k].shape);
        return *convex[k];
      };
      long long apart = 0, solids = 0, unchecked = 0, clipped = 0;
      std::map<std::string, long long> uncheckedRoles;
      std::vector<std::string> uncheckedSample;
      const auto rolePair = [](const Member& a, const Member& b) {
        return a.role < b.role ? a.role + "×" + b.role : b.role + "×" + a.role;
      };
      // A pair whose Boolean failed: told on its own row (not evaluated), not only counted.
      const auto failedPair = [&](const Member& a, const Member& b) {
        emit("COM-01", {a.object->id, b.object->id}, "not_evaluated", "solid_check_failed",
             "この 2 材の重なりの形状演算ができませんでした。ぶつかりは未評価です", {{"roles", rolePair(a, b)}});
      };
      const auto middleOf = [](const Bnd_Box& box) {  // lane wallsfirst3 (F9): where they meet
        if (box.IsVoid()) return json();
        const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
        return json{std::round((lo.X() + hi.X()) / 2), std::round((lo.Y() + hi.Y()) / 2), std::round((lo.Z() + hi.Z()) / 2)};
      };
      for (const auto& [i, j] : candidates) {
        stop();
        {
          const auto& a = members[i];
          const auto& b = members[j];
          {
            const Bnd_OBB& oa = orientedOf(i);
            const Bnd_OBB& ob = orientedOf(j);
            if (!oa.IsVoid() && !ob.IsVoid() && oa.IsOut(ob)) {
              ++apart;
              continue;
            }
          }
          if (budget && solids >= *budget) {
            ++unchecked;
            ++uncheckedRoles[rolePair(a, b)];
            if (uncheckedSample.size() < 20) uncheckedSample.push_back(a.object->id + "/" + b.object->id);
            continue;
          }
          ++solids;
          try {
            // The shared solid: its volume, its vertices and their box. Two convex planar solids (the members as
            // generated) are clipped one by the other (ConvexOverlap.h); anything else gets the Boolean as before.
            // Lane bwspeed: kept by the two shapes' content and placement (CheckMemo.h); what OCCT could not work out
            // (not done, or thrown) is kept as failed and told the same way.
            const std::string pairKey = checkmemo::enabled() && !memoKeyOf(a).empty() && !memoKeyOf(b).empty()
                                              ? memoKeyOf(a) + "|" + memoKeyOf(b)
                                              : std::string();
            const checkmemo::Shared found = checkmemo::remember("com01", pairKey, std::function<checkmemo::Shared()>([&] {
              checkmemo::Shared o;
              try {
                const auto& ca = convexOf(i);
                const auto& cb = convexOf(j);
                if (ca && cb) {
                  o.clipped = true;
                  auto c = convexOverlap(*ca, *cb);
                  o.volume = c.volume;
                  o.points = std::move(c.points);
                  for (const auto& p : o.points) o.box.Add(p);
                } else {
                  TopTools_ListOfShape arguments, tools;
                  arguments.Append(a.shape);
                  tools.Append(b.shape);
                  BRepAlgoAPI_Common common;
                  common.SetArguments(arguments);
                  common.SetTools(tools);
                  common.SetNonDestructive(true);
                  common.Build();
                  if (!common.IsDone() || common.HasErrors()) {
                    o.failed = true;
                    return o;
                  }
                  GProp_GProps props;
                  BRepGProp::VolumeProperties(common.Shape(), props);
                  o.volume = std::abs(props.Mass());
                  o.points = sharedPoints(common.Shape());
                  BRepBndLib::AddOptimal(common.Shape(), o.box, false, false);
                }
              } catch (...) {
                const bool clippedBefore = o.clipped;  // counted before the clip threw, as before
                o = checkmemo::Shared();
                o.failed = true;
                o.clipped = clippedBefore;
              }
              return o;
            }));
            if (found.clipped) ++clipped;
            if (found.failed) {
              ++unknown;
              failedPair(a, b);
              continue;
            }
            const double volume = found.volume;
            const std::vector<gp_Pnt>& shared = found.points;
            const Bnd_Box& overlap = found.box;
            // The table reads the real shared solid, not the two members' axis-aligned boxes: for sloped members
            // (rafters meeting at the ridge) the boxes overlap over the whole roof height even when the contact is at
            // their ends.
            // Lane frame238: an overlap the table (checks.json clash_allowances) takes as a 納まり, by the pair's roles and
            // the range its shape allows; nothing else is excused here (lane frame238b: the 垂木の載せ掛け and the end
            // joints that were general exclusions before are rows of the table too).
            if (volume > 1.0 && !overlap.IsVoid()) {
              if (const json* allowed = clashAllowance(allowances, a, b, shared, overlap)) {
                std::string status = allowed->at("status");
                ++allowedBy[allowed->at("id").get<std::string>()];
                if (allowed->at("kind") == "seat_on_support") ++seats;
                // Lane frame238 (B): an entry a chosen row resolves (たすき掛けの補強 on either brace, joint_specs).
                if (allowed->contains("resolved_by") && status == "not_evaluated") {
                  const std::string use = allowed->at("resolved_by");
                  std::optional<JointChoice> chosen = jointChoice(jointTable, jointInput, memberJointKey(*a.object), a.role, use);
                  if (!chosen || !chosen->problem.empty()) {
                    const auto other = jointChoice(jointTable, jointInput, memberJointKey(*b.object), b.role, use);
                    if (other && (!chosen || other->problem.empty())) chosen = other;
                  }
                  if (chosen && chosen->problem.empty()) {
                    ++resolvedBy[chosen->entry.at("id").get<std::string>()];
                    if (chosen->entry.at("status") == "pass") continue;
                    ++opens;
                    emit("COM-01", {a.object->id, b.object->id}, "not_evaluated", chosen->entry.at("reason").get<std::string>(),
                         chosen->entry.at("message").get<std::string>(),
                         {{"intersection_volume", volume}, {"unit", "mm3"}, {"allowance", allowed->at("id")},
                          {"resolved_by", chosen->entry.at("id")}},
                         {{"law", chosen->entry.at("basis").at("text")}, {"basis", chosen->entry.at("basis")}});
                    continue;
                  }
                  if (chosen) {
                    ++opens;
                    emit("COM-01", {a.object->id, b.object->id}, "not_evaluated", "reinforcement_specification_mismatch",
                         "たすき掛けの交差です。選んだ補強が使えません：" + chosen->problem,
                         {{"intersection_volume", volume}, {"unit", "mm3"}, {"allowance", allowed->at("id")}},
                         {{"law", allowed->at("basis").at("text")}, {"basis", allowed->at("basis")}});
                    continue;
                  }
                }
                if (status == "end_connection") ++exempt;
                if (status == "not_evaluated") {
                  ++opens;
                  emit("COM-01", {a.object->id, b.object->id}, "not_evaluated", allowed->at("reason").get<std::string>(), allowed->at("message").get<std::string>(),
                       {{"intersection_volume", volume}, {"unit", "mm3"}, {"allowance", allowed->at("id")}},
                       {{"law", allowed->at("basis").at("text")}, {"basis", allowed->at("basis")}});
                }
                continue;
              }
            }
            if (volume > 1.0) {
              ++hits;
              emit("COM-01", {a.object->id, b.object->id}, "fail", "solid_intersection",
                   "表（clash_allowances）の納まり（仕口・欠き込み・載せ掛け）に当たらない木材どうしに体積の重なりがあります",
                   {{"intersection_volume", volume}, {"unit", "mm3"}, {"at", middleOf(overlap)}},
                   {{"minimum_volume", 1.0}, {"unit", "mm3"}});
            }
          } catch (...) {
            ++unknown;
            failedPair(a, b);
          }
        }
      }
      if (unknown || unchecked) complete = false;
      const double collisionMs =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - collisionStarted).count();
      json taken = json::object();
      std::string told;
      for (const auto& e : allowances)
        if (const auto it = allowedBy.find(e.at("id").get<std::string>()); it != allowedBy.end()) {
          taken[it->first] = it->second;
          told += "。" + e.at("name").get<std::string>() + " " + std::to_string(it->second) + " か所を表（" +
                  e.at("id").get<std::string>() + "）の納まりとして数えました（根拠：" + e.at("basis").at("text").get<std::string>() + "）";
        }
      json resolved = json::object();
      for (const auto& e : jointTable)
        if (const auto it = resolvedBy.find(e.at("id").get<std::string>()); it != resolvedBy.end()) {
          resolved[it->first] = it->second;
          told += "。うち " + std::to_string(it->second) + " か所は補強「" + e.at("name").get<std::string>() + "」の入力あり（" +
                  (e.at("status") == "pass" ? "表の組として満たす。耐力は計算していません" : "未評価の行") + "）";
        }
      emit("COM-01", {},
           !complete ? "not_evaluated"
           : hits    ? "fail"
           : exempt || opens ? "not_evaluated"
                     : "pass",
           !complete ? "collision_check_incomplete"
           : hits    ? "collisions_found"
           : exempt  ? "end_connection_specification_missing"
           : opens   ? "allowance_not_evaluated"
                     : "no_collision_found",
           !complete ? "ぶつかり検査が完了していません（" +
                           (unchecked ? "上限 pair_budget " + std::to_string(*budget) + " 組を超えて見ていない組 " +
                                            std::to_string(unchecked) + "、"
                                      : std::string()) +
                           "形状演算ができなかった組 " + std::to_string(unknown - nonSolid) + "、閉じた立体でない部材 " +
                           std::to_string(nonSolid) + "）。見ていない組のぶつかりは未評価です" + told
                     : "木材の実形状を検査しました（重なりの候補 " + std::to_string(candidates.size()) + " 組を全部見ました）。表（clash_allowances）の納まりの範囲は除外し、その接合仕様・耐力は評価"
                       "しません" + told,
           {{"candidate_pairs", candidates.size()},  // lane frame238b: the pairs whose boxes overlap, all of them
            {"oriented_boxes_apart", apart},          // of those, apart by their oriented boxes (no Boolean needed)
            {"solid_checks", solids},                 // the shared solids computed
            {"convex_clips", clipped},                // of those, by clipping two convex solids (the rest: Boolean)
            {"unchecked_pairs", unchecked},           // past pair_budget: not evaluated, by role pair below
            {"unchecked_by_roles", uncheckedRoles},
            {"unchecked_sample", uncheckedSample},
            {"elapsed_ms", collisionMs},
            {"collisions", hits},
            {"excluded_end_connections", exempt},
            {"rafter_seats", seats},  // lane roofdraw
            {"allowances", taken},  // lane frame238: by the table's id
            {"reinforced", resolved},  // lane frame238 (B): by the joint_specs row chosen
            {"geometry_failures", unknown - nonSolid},
            {"non_solid_members", nonSolid}},
           {{"pair_budget", budget ? json(*budget) : json(nullptr)}});
    }
    emit("TMB-04", {}, "not_evaluated", "spacing_reference_missing", "柱間隔の目安と出典の表が未登録です");
    if (wanted.count("LAT-01") || wanted.count("LAT-02")) {
      json args = json::object();
      if (!scope.empty()) args["frame"] = scope;
      const auto checked = checkWallQuantity(d, args.dump());
      if (!checked) {
        for (const auto* rule : {"LAT-01", "LAT-02"})
          emit(rule, {}, "not_evaluated", "wall_inputs_invalid", checked.error());
        complete = false;
      } else {
        const auto report = json::parse(*checked);
        auto annotate = [&] {
          results.back()["wall_table"] = report.at("table_snapshot");
          results.back()["notice"] = report.at("notice");
          results.back()["calculation_checker_version"] = report.at("checker_version");
          results.back()["calculation_complete"] = report.at("complete");
          if (!report.at("table_snapshot").is_null()) {
            results.back()["source"] = report.at("table_snapshot").at("source");
            results.back()["normative"] = report.at("table_snapshot").at("normative");
          }
        };
        auto describe = [&](const json& row) {
          auto message = row.at("floor").get<std::string>() + " " + row.at("direction").get<std::string>();
          // Lane wallsfirst2: a fail said no number (「1F X」 and the notice).
          if (row.value("status", std::string()) == "fail") {
            const auto metres = [](const json& v) {
              char text[32];
              std::snprintf(text, sizeof text, "%.2f", v.is_number() ? v.get<double>() : 0.0);
              return std::string(text);
            };
            if (row.contains("required_m") && row.at("required_m").is_number() && row.at("existing_m").is_number())
              message += "：存在壁量 " + metres(row.at("existing_m")) + " m、必要壁量 " + metres(row.at("required_m")) + " m";
            for (const auto& s : row.value("strips", json::array()))
              if (s.contains("ratio") && s.at("ratio").is_number())
                message += "／側端部分（" + std::string(row.at("direction") == "X" ? (s.value("side", std::string()) == "low" ? "Y の小さい側" : "Y の大きい側")
                                                                                  : (s.value("side", std::string()) == "low" ? "X の小さい側" : "X の大きい側")) +
                           "）存在 " + metres(s.at("existing_m")) + " m、必要 " + metres(s.at("required_m")) + " m";
          }
          for (const auto& reason : row.at("reasons")) message += "／" + reason.get<std::string>();
          if (row.contains("uncounted_walls")) message += "／" + row.at("uncounted_walls").at("text").get<std::string>();
          return message;
        };
        if (wanted.count("LAT-01"))
          for (const auto& row : report.at("rows")) {
            const auto status = row.at("status").get<std::string>();
            emit("LAT-01", {}, status,
                 wallRowModelShort(row) ? "model_values_short" : wallRowToConfirm(row) ? "walls_left_out" : status == "not_evaluated" ? "wall_inputs_incomplete" : "wall_quantity_comparison",  // lane wallpart1
                 describe(row) + " " + report.at("notice").get<std::string>(), row);
            annotate();
          }
        // 四分割法: the side-part comparison of the same calculation, per storey and direction.
        if (wanted.count("LAT-02")) {
          for (const auto& row : report.at("quarter_balance")) {
            const auto status = row.at("status").get<std::string>();
            auto message = describe(row);
            if (row.contains("basis")) message += "／" + row.at("basis").get<std::string>();
            emit("LAT-02", {}, status,
                 wallRowModelShort(row) ? "model_values_short" : wallRowToConfirm(row) ? "walls_left_out" : status == "not_evaluated" ? "quarter_inputs_incomplete" : "quarter_balance_comparison",
                 message + " " + report.at("notice").get<std::string>(), row);
            annotate();
            results.back()["quarter_basis"] = report.at("quarter_balance_basis");
          }
          if (report.at("quarter_balance").empty())
            emit("LAT-02", {}, "not_evaluated", "quarter_inputs_incomplete", "計算する階が未登録です");
        }
      }
    }
    // Lane framecheck (framerules §5.2 C-1・C-3): each brace's two ends.
    // BRC-01: a column standing through the brace's storey at each end, and a 横架材 (土台・胴差・梁・桁) the end touches.
    //   建築基準法施行令 第45条第3項 (e-Gov, read 2026-12-11): 筋かいは、その両端の端部を、柱又ははりその他の横架材に
    //   金物で緊結; そのいずれか一方の端部を緊結する位置は、当該柱と当該横架材との仕口の部分. 平12建告1460号 第一号
    //   (筋かいの端部における仕口, read 2026-12-11) ロ・ニ: 柱及び横架材に対してそれぞれ; ハ: 柱に対して…横架材に対して.
    //   No column at either end: 令45条3項 is not met (no end at a 柱と横架材の仕口). One end without: the 仕口 of
    //   1460号 第一号 cannot be made there. Both fail (never not_evaluated): the shape itself lacks the column.
    // BRC-02: at an end with a column, the brace's end lies on it: its upper end no higher than the column's top (the
    //   underside of the 横架材 over it), its lower end no lower than the column's foot. Geometry only.
    if (wanted.count("BRC-01") || wanted.count("BRC-02")) {
      const auto braces = frameBraces(d, scope);
      const auto where = [](const gp_Pnt& p) {
        return "(" + std::to_string(std::llround(p.X())) + ", " + std::to_string(std::llround(p.Y())) + ", " +
               std::to_string(std::llround(p.Z())) + ")";
      };
      for (const auto& b : braces) {
        stop();
        const std::vector<std::string> ids{b.id};
        if (!b.evaluable) {
          emit("BRC-01", ids, "not_evaluated", "insufficient_design_information", "編集した筋かい、または軸の無い筋かいの端は未対応です");
          emit("BRC-02", ids, "not_evaluated", "insufficient_design_information", "編集した筋かい、または軸の無い筋かいの端は未対応です");
          continue;
        }
        json ends = json::array();
        int noPost = 0, noBeam = 0;
        std::vector<std::string> targets = ids;
        for (const auto* e : {&b.low, &b.high}) {
          ends.push_back({{"at", point(e->at)},
                          {"end", e == &b.low ? "lower" : "upper"},
                          {"posts", e->posts},
                          {"horizontals", e->horizontals}});
          noPost += e->posts.empty() ? 1 : 0;
          noBeam += e->horizontals.empty() ? 1 : 0;
          for (const auto& id : e->posts) targets.push_back(id);
        }
        const json measured = {{"ends", ends}, {"unit", "mm"}};
        const json required = {{"law", "建築基準法施行令 第45条第3項、平成12年建設省告示第1460号 第一号"},
                               {"checked_on", "2026-12-11"}};
        if (noPost == 2)
          emit("BRC-01", targets, "fail", "brace_without_columns",
               "筋かい " + b.name + " の両端に柱がありません（下端 " + where(b.low.at) + "・上端 " + where(b.high.at) +
                   "）。令45条3項：筋かいの一方の端部は柱と横架材の仕口に緊結します。直し方：両端の通り芯の交点に柱を立てるか、筋かいを柱のある区間へ移します",
               measured, required);
        else if (noPost == 1) {
          const auto& e = b.low.posts.empty() ? b.low : b.high;
          emit("BRC-01", targets, "fail", "brace_end_without_column",
               "筋かい " + b.name + " の" + (&e == &b.low ? "下端 " : "上端 ") + where(e.at) +
                   " に柱がありません。告示1460号 第一号の筋かい端部の仕口（柱及び横架材に緊結）が作れません。直し方：その端に柱を立てます",
               measured, required);
        } else if (noBeam > 0) {
          const auto& e = b.low.horizontals.empty() ? b.low : b.high;
          // How far: to the column's top (the underside of the 横架材 over it) or foot.
          std::string gap;
          const double off = &e == &b.high ? (e.postTop ? *e.postTop - e.at.Z() : 0) : (e.postFoot ? e.at.Z() - *e.postFoot : 0);
          if (off > tol) gap = "（柱の" + std::string(&e == &b.high ? "頭" : "脚") + "まで " + std::to_string(std::llround(off)) + " mm）";
          emit("BRC-01", targets, "fail", "brace_end_without_horizontal",
               "筋かい " + b.name + " の" + (&e == &b.low ? "下端 " : "上端 ") + where(e.at) +
                   " が土台・胴差・梁・桁・母屋・棟木に届いていません" + gap + "（令45条3項：柱と横架材の仕口）。直し方：筋かいの端を横架材の面に合わせます",
               measured, required);
        } else
          emit("BRC-01", targets, "pass", "brace_ends_on_columns",
               "筋かい " + b.name + " の両端に柱と横架材があります（形の確かめ。金物・仕口の耐力は未評価）", measured, required);
        // BRC-02: the end on its column.
        std::string off;
        json gaps = json::array();
        for (const auto* e : {&b.low, &b.high}) {
          if (e->posts.empty()) continue;
          const bool upper = e == &b.high;
          const double gap = upper ? e->at.Z() - *e->postTop : *e->postFoot - e->at.Z();
          gaps.push_back({{"end", upper ? "upper" : "lower"}, {"at", point(e->at)}, {"beyond_column_mm", std::round(gap)}});
          if (gap > tol)
            off += std::string(off.empty() ? "" : "、") + (upper ? "上端が柱の頭より " : "下端が柱の脚より ") +
                   std::to_string(std::llround(gap)) + " mm " + (upper ? "上" : "下");
        }
        if (gaps.empty()) continue;  // no column at either end: BRC-01 tells it
        // Lane frame238b (owner, 2026-12-14: "要確認で出して"): a brace whose upper end is above its storey's 横架材 height
        // (the frame's own level: the 桁天端 eave_top on the top storey, 2FL second_fl under it) — it runs up to a
        // 棟木・母屋 that heads its columns (a 登り梁's 棟持ち柱 line: braceHeads()). Its ends are on their columns; the
        // wall quantity counts it as before. Whether so tall a brace is read by the wall multiplier as it stands is not in
        // the law's text read (令45条: no height or proportion of a brace): 慣行・要確認. Told as not evaluated, with the
        // fix of a 横架材 at the eaves for a brace of the usual height. No number of its own: the frame's levels decide.
        std::optional<double> storeyTop;
        for (const auto& mm : members)
          if (mm.object->id == b.id) {
            const auto second = level(mm, "second_fl"), eave = level(mm, "eave_top");
            // the storey it stands in: its middle under 2FL (its foot is on the floor beam, under the floor board)
            const bool lowerStorey = second && (b.low.at.Z() + b.high.at.Z()) / 2 < *second;
            storeyTop = lowerStorey ? second : eave;
            break;
          }
        if (off.empty() && storeyTop && b.high.at.Z() > *storeyTop + tol) {
          const double above = b.high.at.Z() - *storeyTop;
          const double height = b.high.at.Z() - b.low.at.Z(), width = xyDistance(b.low.at, b.high.at);
          emit("BRC-02", targets, "not_evaluated", "brace_above_storey_height",
               "要確認：筋かい " + b.name + " の上端 " + where(b.high.at) + " が、その階の横架材の高さ（Z=" +
                   std::to_string(std::llround(*storeyTop)) + "）より " + std::to_string(std::llround(above)) +
                   " mm 上にあります（棟木・母屋まで伸びた背の高い筋かい、高さ " + std::to_string(std::llround(height)) + " mm・幅 " +
                   std::to_string(std::llround(width)) +
                   " mm）。壁量には今のまま数えています。この高さの筋かいを壁倍率どおりに見てよいかは法の字に無く、慣行・要確認です。"
                   "直し方：その壁の軒の高さ（Z=" + std::to_string(std::llround(*storeyTop)) +
                   "）に横架材（梁）を足すと、筋かいは普通の高さになります（架構を作り直すと、筋かいの頭はその横架材の下にそろいます）",
               {{"ends", gaps}, {"height", std::round(height)}, {"width", std::round(width)}, {"above_storey", std::round(above)},
                {"storey_top", std::round(*storeyTop)}, {"unit", "mm"}},
               {{"rule", "上端が、その階の横架材の高さ（最上階は桁天端 eave_top、下の階は 2FL second_fl）を超える筋かい"},
                {"basis", {{"type", "practice"},
                           {"text", "令45条（e-Gov、2026-12-12 に読んだ）に筋かいの高さ・縦横の比の決まりは無い。壁倍率がこの高さの筋かいをどう扱うかは慣行・要確認（オーナーの答え 2026-12-14：要確認で出す）"}}},
                {"contact_tolerance", tol}, {"unit", "mm"}});
        } else if (off.empty())
          emit("BRC-02", targets, "pass", "brace_ends_on_column_heights", "筋かい " + b.name + " の端は柱の高さの中にあります",
               {{"ends", gaps}, {"unit", "mm"}}, {{"contact_tolerance", tol}, {"unit", "mm"}});
        else
          emit("BRC-02", targets, "fail", "brace_end_past_column",
               "筋かい " + b.name + " の" + off + "にあります（横架材の中に入っています）。柱と横架材の仕口に届く高さにします。直し方：筋かいの端をその位置の横架材の下端に合わせます",
               {{"ends", gaps}, {"unit", "mm"}}, {{"contact_tolerance", tol}, {"unit", "mm"}});
      }
    }
    // Lane posts (D-5, docs/453 §4.2): BRC-03, a brace of an upper storey over the storey below: a brace (or a 面材 of a
    // bearing wall, wall_panel) of the storey below on the same line under at least half of it: pass (上下の耐力壁がそろう).
    // Else a beam (胴差・床梁) under its whole width: 要確認 (not_evaluated: the wall's forces go down through the beam to
    // the columns at its ends, which is not evaluated; 慣行 places a bearing wall over one, 2 階の耐力壁の直下率). Neither:
    // 要確認 too (BRC-01 tells the end without a 横架材). Geometry only; no law value is used.
    if (wanted.count("BRC-03")) {
      const auto braces = frameBraces(d, scope);
      // Lane bugfix1 (review 5): the storey a brace stands in is read from its frame's levels (its middle over 2FL: an
      // upper storey's), not from the lowest brace: a first storey of 面材 only (no brace) had the second storey's braces
      // taken for the lowest, and none was told. With no level known, the lowest of the braces and the 面材.
      double lowest = 1e300;
      for (const auto& b : braces)
        if (b.evaluable) lowest = std::min(lowest, b.low.at.Z());
      for (const auto& m : members)
        if (m.role == "wall_panel" && !m.bounds.IsVoid()) lowest = std::min(lowest, m.bounds.CornerMin().Z());
      const auto upperStorey = [&](const auto& b) -> bool {
        for (const auto& mm : members)
          if (mm.object->id == b.id) {
            if (const auto second = level(mm, "second_fl")) return (b.low.at.Z() + b.high.at.Z()) / 2 > *second;
            break;
          }
        return b.low.at.Z() >= lowest + 1500;
      };
      struct Wall {
        gp_Pnt a, b;
        double z;
      };
      std::vector<Wall> below;  // the bearing walls of the storey below (plan segments) and the beams
      std::vector<Bnd_Box> beams;
      for (const auto& b : braces)
        if (b.evaluable) below.push_back({b.low.at, b.high.at, b.low.at.Z()});
      for (const auto& m : members) {
        if (m.role == "rim_beam" || m.role == "floor_beam") beams.push_back(m.bounds);
        if (m.role == "wall_panel" && !m.bounds.IsVoid()) {
          double x0, y0, z0, x1, y1, z1;
          m.bounds.Get(x0, y0, z0, x1, y1, z1);
          if (x1 - x0 >= y1 - y0) below.push_back({gp_Pnt(x0, (y0 + y1) / 2, z0), gp_Pnt(x1, (y0 + y1) / 2, z0), z0});
          else below.push_back({gp_Pnt((x0 + x1) / 2, y0, z0), gp_Pnt((x0 + x1) / 2, y1, z0), z0});
        }
      }
      for (const auto& b : braces) {
        stop();
        if (!b.evaluable || !upperStorey(b)) continue;  // the lowest storey's
        const gp_Pnt p(b.low.at.X(), b.low.at.Y(), 0), q(b.high.at.X(), b.high.at.Y(), 0);
        const double length = p.Distance(q);
        if (length < 1) continue;
        const gp_Vec dir(p, q);
        const gp_Vec u = dir / length;
        double under = 0;
        for (const auto& w : below) {
          if (w.z > b.low.at.Z() - 1500) continue;  // not of the storey below
          const gp_Pnt a(w.a.X(), w.a.Y(), 0), e(w.b.X(), w.b.Y(), 0);
          const auto off = [&](const gp_Pnt& r) { return std::abs(gp_Vec(p, r).Crossed(u).Z()); };
          if (off(a) > 120 || off(e) > 120) continue;
          const double t0 = gp_Vec(p, a).Dot(u), t1 = gp_Vec(p, e).Dot(u);
          under += std::max(0.0, std::min(length, std::max(t0, t1)) - std::max(0.0, std::min(t0, t1)));
        }
        const json measured = {{"from", point(b.low.at)}, {"to", point(b.high.at)}, {"plan_length", std::round(length)},
                               {"under_bearing_walls", std::round(std::min(under, length))}, {"unit", "mm"}};
        const json required = {{"rule", "上の階の耐力壁（筋かい）の下に、下の階の耐力壁（筋かい・面材）が同じ通りに半分以上ある"},
                               {"basis", {{"type", "practice"},
                                          {"text", "上下の耐力壁をそろえる（直下率）のは慣行。法に数の決まりは無い。そろわない所は、受ける梁と下の柱へ力が流れるかを構造の検討で確かめる（要確認）"}}}};
        if (under >= length / 2) {
          emit("BRC-03", {b.id}, "pass", "bearing_wall_below", "筋かい " + b.name + " の下に、下の階の耐力壁があります（上下がそろっています）",
               measured, required);
          continue;
        }
        bool onBeam = false;
        for (const auto& box : beams) {
          if (box.IsVoid()) continue;
          double x0, y0, z0, x1, y1, z1;
          box.Get(x0, y0, z0, x1, y1, z1);
          if (z1 < b.low.at.Z() - 400 || z0 > b.low.at.Z() + 50) continue;
          const auto inside = [&](const gp_Pnt& r) { return r.X() >= x0 - 60 && r.X() <= x1 + 60 && r.Y() >= y0 - 60 && r.Y() <= y1 + 60; };
          if (inside(p) && inside(q)) onBeam = true;
        }
        emit("BRC-03", {b.id}, "not_evaluated", onBeam ? "bearing_wall_on_beam" : "bearing_wall_over_nothing",
             "要確認：2階の筋かい " + b.name + " の下に、1階の耐力壁がありません" +
                 (onBeam ? "（胴差・床梁が受けます）。筋かいの力が梁から下の柱へ流れるか（梁の大きさ・下の柱）を構造の検討で確かめるか、1階の同じ通りに耐力壁を足します"
                         : "（下で受ける梁もありません）。耐力壁の位置を見直すか、受ける梁を足します"),
             measured, required);
      }
    }
    // Lane facepanel (M-7, docs/lanes/facepanel.md): the 面材 of the bearing walls (wall_panel), sheet by sheet.
    // 告示1100号 第一第二号 (令6国交告447号 新旧対照表 p.3, read 2026-12-15): 別表第二(い)欄の材料を(ろ)欄の方法で柱及び
    // 間柱並びにはり、けた、土台その他の横架材の片面に打ち付けた壁; 継ぎ合わせる時は、その継手を柱、間柱、はり、けた若しくは
    // 胴差又は当該継手を補強するために設けた胴つなぎその他これらに類するものの部分に設けたものに限る.
    // PNL-01: each sheet's two side edges (the vertical joints and the wall's ends) lie on a column or stud standing
    //   through the sheet (the edge within the upright's width).
    // PNL-02: each sheet's top and bottom edges (the horizontal joints and the ends at the 横架材) lie on a 土台・胴差・
    //   梁・桁 or a 受け材 (胴つなぎ) along the whole width of the sheet, the member reaching 15 mm into the sheet at least
    //   (慣行). A sheet standing on the floor (床勝ち, an inner line over a floor) is judged at its foot only on the frame's
    //   受け材 (lane wallrates2, 告示1100号 第一第六号).
    // Geometry only: the nailing itself and the strength are not evaluated. Fails, not not_evaluated: the shape lacks
    // the member. The spec of the 面材 (材料・厚さ・くぎ・間隔) against the notice's row is the wall quantity's
    // (check_wall_quantity: a wall whose 面材 does not meet its row is not counted).
    const bool anyPanel = std::any_of(members.begin(), members.end(), [](const Member& m) { return m.role == "wall_panel"; });
    // A frame without 面材 reads as before: the PNL rules only when asked for by name.
    if (!anyPanel && !options.contains("rules"))
      for (auto it = wanted.begin(); it != wanted.end();) it = it->rfind("PNL-", 0) == 0 ? wanted.erase(it) : std::next(it);
    if (anyPanel && (wanted.count("PNL-01") || wanted.count("PNL-02"))) {
      static const std::set<std::string> uprightRoles = {"column", "through_column", "stud"};
      static const std::set<std::string> beamRoles = {"sill", "rim_beam", "floor_beam", "eave_beam", "roof_beam",
                                                      "floor_girder", "panel_blocking"};
      const auto mark = [&](const Member& m, const char* key) -> std::optional<gp_Pnt> {
        const std::string v = attr(*m.object, key);
        double x = 0, y = 0, z = 0;
        if (v.empty() || std::sscanf(v.c_str(), "%lf,%lf,%lf", &x, &y, &z) != 3) return std::nullopt;
        return gp_Pnt(x, y, z);
      };
      struct Gap {
        json at;
        std::string what;
      };
      std::map<std::string, std::vector<std::string>> sheetsOf;  // by bearing wall
      std::map<std::string, std::vector<Gap>> sides, ends;
      std::map<std::string, int> onFloor;
      std::map<std::string, std::set<std::string>> supportIds;
      const json noticeRequired = {{"law", "昭56建告1100号 第一第二号（令6国交告447号改正）：継手は柱・間柱・はり・けた・胴差・胴つなぎ等の部分に設ける。面材は柱・間柱・横架材に打ち付ける"},
                                   {"source", "https://www.mlit.go.jp/jutakukentiku/build/content/001753395.pdf p.3"},
                                   {"checked_on", "2026-12-15"},
                                   {"bite_mm", 15},
                                   {"bite_basis", "慣行・要確認（横架材が板の中に入る長さ。告示に数は無い）"}};
      for (const auto& p : members) {
        if (p.role != "wall_panel" || !p.selected) continue;
        stop();
        const std::string wall = attr(*p.object, "bearing_wall").empty() ? p.object->id : attr(*p.object, "bearing_wall");
        sheetsOf[wall].push_back(p.object->id);
        const auto s = mark(p, "panel_start"), e = mark(p, "panel_end");
        if (!s || !e || p.edited) {
          sides[wall].push_back({json(nullptr), "編集した面材、または位置の記録（panel_start・panel_end）の無い面材は未対応です"});
          continue;
        }
        gp_Vec dir(e->X() - s->X(), e->Y() - s->Y(), 0);
        const double length = dir.Magnitude();
        if (length < 1) continue;
        dir /= length;
        const double z0 = s->Z(), z1 = e->Z();
        const auto alongOf = [&](const gp_Pnt& q) { return (q.X() - s->X()) * dir.X() + (q.Y() - s->Y()) * dir.Y(); };
        const auto acrossOf = [&](const gp_Pnt& q) { return std::abs((q.X() - s->X()) * dir.Y() - (q.Y() - s->Y()) * dir.X()); };
        const auto halfAlong = [&](const Member& m) {
          double x0, y0, q0, x1, y1, q1;
          m.bounds.Get(x0, y0, q0, x1, y1, q1);
          return 0.5 * (std::abs(dir.X()) * (x1 - x0) + std::abs(dir.Y()) * (y1 - y0));
        };
        // the uprights standing through the sheet, and the 横架材 on its line
        struct Up { double s, h; std::string id; };
        std::vector<Up> ups;
        struct Beam { double s0, s1, z0, z1; std::string id; };
        std::vector<Beam> horizontals;
        for (const auto& m : members) {
          if (!m.recipe || m.bounds.IsVoid()) continue;
          double x0, y0, q0, x1, y1, q1;
          m.bounds.Get(x0, y0, q0, x1, y1, q1);
          if (uprightRoles.count(m.role) && xyDistance(m.a, m.b) < 1) {
            if (acrossOf(m.a) > 1) continue;
            if (std::min(q1, z1) - std::max(q0, z0) < 0.5 * (z1 - z0)) continue;
            ups.push_back({alongOf(m.a), halfAlong(m), m.object->id});
          } else if (beamRoles.count(m.role) && std::abs(m.a.Z() - m.b.Z()) < 1) {
            // lane wallrates2: a 床勝ち 受け材 (告示1100号 第一第六号) lies flush with the uprights' face, off the line's axis
            const double off = attr(*m.object, "panel_support") == "floor_receiver" ? 100.0 : 1.0;
            if (acrossOf(m.a) > off || acrossOf(m.b) > off) {
              // Lane refbuild4: a 横架材 running across the line holds the edge for its own width, as where the frame is
              // made (refbuild2): a 土台 on the line stops at its face, some mm from the column on it.
              const auto side = [&](const gp_Pnt& q) { return (q.X() - s->X()) * dir.Y() - (q.Y() - s->Y()) * dir.X(); };
              if (m.role == "panel_blocking" || std::abs(alongOf(m.a) - alongOf(m.b)) > 1 || side(m.a) * side(m.b) >= 0) continue;
              const double c = alongOf(m.a), h = halfAlong(m);
              if (c + h >= -1 && c - h <= length + 1) horizontals.push_back({c - h, c + h, q0, q1, m.object->id});
              continue;
            }
            const double a0 = std::min(alongOf(m.a), alongOf(m.b)), a1 = std::max(alongOf(m.a), alongOf(m.b));
            if (a1 < -1 || a0 > length + 1) continue;
            horizontals.push_back({a0, a1, q0, q1, m.object->id});
          }
        }
        const auto where = [&](double along, double z) {
          return json::array({std::round(s->X() + dir.X() * along), std::round(s->Y() + dir.Y() * along), std::round(z)});
        };
        // PNL-01: the side edges
        for (const double edge : {0.0, length}) {
          const Up* on = nullptr;
          for (const auto& u : ups)
            if (std::abs(u.s - edge) <= u.h - 1) on = &u;
          if (on) supportIds[wall].insert(on->id);
          else sides[wall].push_back({where(edge, (z0 + z1) / 2), edge == 0 ? "板の端（始め）" : "板の端（終わり）"});
        }
        // PNL-02: the top and bottom edges
        // lane wallrates2: a sheet on the floor standing on the frame's 受け材 (告示1100号 第一第六号) is judged at its foot too
        const bool floorFoot = attr(*p.object, "panel_on_floor") == "true" && attr(*p.object, "panel_floor_receiver") != "true";
        if (floorFoot) ++onFloor[wall];
        for (const bool foot : {true, false}) {
          if (foot && floorFoot) continue;
          const double z = foot ? z0 : z1;
          std::vector<std::pair<double, double>> got;
          for (const auto& b : horizontals) {
            const bool holds = foot ? (z >= b.z0 - 0.5 && b.z1 >= z + 15 - 0.5) : (z <= b.z1 + 0.5 && b.z0 <= z - 15 + 0.5);
            if (!holds) continue;
            got.emplace_back(b.s0, b.s1);
            supportIds[wall].insert(b.id);
          }
          for (const auto& u : ups) got.emplace_back(u.s - u.h, u.s + u.h);
          std::sort(got.begin(), got.end());
          double reach = 1;
          for (const auto& [a0, a1] : got)
            if (a0 <= reach + 0.5) reach = std::max(reach, a1);
          bool beamAtAll = false;
          for (const auto& b : horizontals)
            beamAtAll |= foot ? (z >= b.z0 - 0.5 && b.z1 >= z + 15 - 0.5) : (z <= b.z1 + 0.5 && b.z0 <= z - 15 + 0.5);
          if (reach < length - 1 || !beamAtAll)
            ends[wall].push_back({where(std::min(reach, length), z), foot ? "板の下端" : "板の上端"});
        }
      }
      for (const auto& [wall, sheets] : sheetsOf) {
        std::vector<std::string> targets = sheets;
        json measured = {{"sheets", sheets.size()}, {"supports", supportIds[wall]}, {"unit", "mm"}};
        const auto list = [](const std::vector<Gap>& gaps) {
          json out = json::array();
          for (const auto& g : gaps) out.push_back({{"at", g.at}, {"what", g.what}});
          return out;
        };
        if (sides[wall].empty())
          emit("PNL-01", targets, "pass", "panel_edges_on_uprights",
               "面材の耐力壁 " + wall + "（" + std::to_string(sheets.size()) + " 枚）の縦の継ぎ目と端は、どれも柱・間柱の上にあります（形の確かめ。くぎ打ちと耐力は未評価）",
               measured, noticeRequired);
        else {
          measured["gaps"] = list(sides[wall]);
          emit("PNL-01", targets, "fail", "panel_joint_without_upright",
               "面材の耐力壁 " + wall + " の縦の継ぎ目・端 " + std::to_string(sides[wall].size()) +
                   " か所に、柱・間柱がありません（告示1100号 第一第二号：継手は柱・間柱等の部分に設ける）。直し方：継ぎ目の所に間柱を入れます（generate_frame の panels で作り直すと入ります）",
               measured, noticeRequired);
        }
        json m2 = {{"sheets", sheets.size()}, {"unit", "mm"}};
        if (onFloor[wall] > 0) m2["on_floor"] = onFloor[wall];
        if (!ends[wall].empty()) {
          m2["gaps"] = list(ends[wall]);
          emit("PNL-02", targets, "fail", "panel_joint_without_backing",
               "面材の耐力壁 " + wall + " の横の継ぎ目・上下の端 " + std::to_string(ends[wall].size()) +
                   " か所が、土台・胴差・梁・桁・受け材（胴つなぎ）に載っていません（告示1100号 第一第二号）。直し方：継ぎ目の所に受け材（胴つなぎ）を入れるか、板の端を横架材に掛けます",
               m2, noticeRequired);
        } else if (onFloor[wall] > 0)
          emit("PNL-02", targets, "not_evaluated", "panel_on_floor",
               "面材の耐力壁 " + wall + " は床の上に立つ面材（床勝ち）で、足元に受け材がありません（告示1100号 第一第六号・別表第四。別表第四に無い材料か、床の下に横架材が無い所）。上端と横の継ぎ目は横架材・受け材の上にあります",
               m2, noticeRequired);
        else
          emit("PNL-02", targets, "pass", "panel_edges_on_horizontals",
               "面材の耐力壁 " + wall + " の横の継ぎ目と上下の端は、土台・胴差・梁・桁・受け材の上にあります（形の確かめ）", m2, noticeRequired);
      }
    }
    // Lane outerface1: PNL-03: each wall's sheets against the faces of the columns, studs and 横架材 they are nailed to (告示1100号
    // 第一 第一号・第二号). From the solids. A distance: not_evaluated (要確認), the wall counted as before.
    if (anyPanel && wanted.count("PNL-03")) {
      stop();
      std::map<std::string, std::vector<std::string>> sheetsOf;
      std::map<std::string, std::vector<PanelGap>> off;
      for (const auto& p : members)
        if (p.role == "wall_panel" && p.selected) sheetsOf[attr(*p.object, "bearing_wall").empty() ? p.object->id : attr(*p.object, "bearing_wall")].push_back(p.object->id);
      for (auto& g : panelGaps(d, scope)) off[g.wall.empty() ? g.sheet : g.wall].push_back(g);
      const json asked = {{"law", kPanelContactBasis}, {"source", "https://www.mlit.go.jp/jutakukentiku/build/content/001753395.pdf p.3"}, {"checked_on", "2026-12-31"}, {"gap_mm", 0}};
      for (const auto& [wall, sheets] : sheetsOf) {
        const auto& gaps = off[wall];
        std::vector<std::string> targets = sheets;
        json measured = {{"sheets", sheets.size()}, {"unit", "mm"}, {"gaps", json::array()}};
        std::set<std::string> told;
        double most = 0;
        for (const auto& g : gaps) {
          most = std::max(most, g.gap);
          if (!told.insert(g.member).second) continue;
          targets.push_back(g.member);
          measured["gaps"].push_back({{"member", g.member}, {"role", g.role}, {"gap_mm", std::round(g.gap * 100) / 100}});
        }
        measured["max_gap_mm"] = std::round(most * 100) / 100;
        if (gaps.empty())
          emit("PNL-03", targets, "pass", "panel_on_timber_faces", "面材の耐力壁 " + wall + " の面材は、掛かる柱・間柱・横架材の面に付いています（形の確かめ。くぎは未評価）", measured, asked);
        else
          emit("PNL-03", targets, "not_evaluated", "panel_off_timber",
               "要確認：面材の耐力壁 " + wall + " の面材の裏が" + panelGapWords(gaps) + "離れています（告示1100号 第一：柱・間柱と横架材の片面に打ち付けた壁）。壁量の数え方は変えていません。" + panelGapRemedy(),
               measured, asked);
      }
    }
    emit("LAT-03", {}, "not_evaluated", "joint_match_not_implemented",
         "N値は木造の壁量の窓で計算します（AI は column_n_values）。N値で選んだ接合方法と架構の金物の実物との照合は未実装です");
    emit("SEC-01", {}, "not_applicable", "outside_stage_scope", "断面照査は今回の対象外です");
    // An empty selection cannot earn a green rule result.
    if (selectedCount == 0)
      for (const auto& rule : wanted)
        if (rule.rfind("LAT-", 0) != 0 && rule != "SEC-01" && rule != "TMB-04" && rule != "MOD-03")
          emit(rule, {}, "not_applicable", "no_timber_members", "対象となる木材がありません");
    for (const auto& rule : wanted) {
      const bool present =
          std::any_of(results.begin(), results.end(), [&](const json& r) { return r.at("rule") == rule; });
      if (!present && rule != "MOD-03")  // (lane roofux1fix: said only when a roof changed)
        emit(rule, {}, "not_applicable", "no_applicable_members", "このルールの対象となる部材がありません");
    }
    json counts = {{"pass", 0}, {"fail", 0}, {"not_evaluated", 0}, {"not_applicable", 0}};
    for (const auto& r : results) {
      const auto status = r.at("status").get<std::string>();
      counts[status] = counts.at(status).get<int>() + 1;
    }
    json frameSettings = json::object();
    for (const auto& [id, manifest] : manifests)
      if (manifest.is_object() && (scope.empty() || scope == id))
        frameSettings[id] = {{"spacing", manifest.value("spacing", json::array())},
                             {"inputs", manifest.value("inputs", json::object())}};
    return json{
        {"system", "timber"},
        {"checker_version", kVersion},
        {"results", results},
        {"counts", counts},
        {"complete", complete},
        {"members", selectedCount},
        {"frame_settings", frameSettings},
        {"notice", guide.at("notice")},
        {"elapsed_ms",
         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count()}}
        .dump();
  } catch (const Standard_Failure& e) {
    return Result<std::string>::failure(kernelMessage(e));
  } catch (const std::exception& e) {
    return Result<std::string>::failure(e.what());
  }
}
// Lane bwspeed: worked out once while the document stays the same (Document::kept: its changes counted, its settings and
// the day), as check_structure, the wall quantity's rows and add_bearing_wall ask it again of the same state. A check that
// can be cancelled is worked out every time (a cancelled one is not kept).
Result<std::string> checkFrame(const doc::Document& d, const std::string& text, const std::atomic<bool>* cancelled) {
  if (cancelled) return checkFrameMade(d, text, cancelled);
  return d.keptButDevices<Result<std::string>>("check_frame:" + text, [&] { return checkFrameMade(d, text, nullptr); });
}
}  // namespace sbr::construction
