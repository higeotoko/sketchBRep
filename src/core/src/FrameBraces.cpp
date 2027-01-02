#include "sbr/FrameBraces.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <cmath>
#include <set>

#include "sbr/ConstructionFrame.h"
#include "sbr/Counted.h"

namespace sbr::construction {
namespace {
using namespace doc;
constexpr double kTol = 1.0;  // contact tolerance, mm (assets/construction/timber/checks.json tolerance_mm)
std::string attr(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? "" : it->second;
}
bool post(const std::string& role) { return role == "column" || role == "through_column"; }
// 横架材 (令1条3号: はり、けたその他これらに類する横架材). Lane frame238b: the 母屋・棟木 too (a 登り梁's 棟持ち柱 is
// headed by the 棟木, and the brace beside it ends there: 例題N's Y=3640).
bool horizontal(const std::string& role) {
  static const std::set<std::string> roles = {"sill",       "floor_beam", "rim_beam", "eave_beam", "roof_beam",
                                              "floor_girder", "beam",     "girder",   "purlin",    "ridge"};
  return roles.count(role) > 0;
}
bool touches(const TopoDS_Shape& shape, const gp_Pnt& p) {
  for (TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next()) {
    BRepClass3d_SolidClassifier classifier(ex.Current(), p, kTol);
    if (classifier.State() == TopAbs_IN || classifier.State() == TopAbs_ON) return true;
    BRepExtrema_DistShapeShape distance(BRepBuilderAPI_MakeVertex(p).Vertex(), ex.Current());
    if (distance.IsDone() && distance.Value() <= kTol) return true;
  }
  return false;
}
struct Piece {
  const Object* object;
  std::string role;
  bool linear = false, edited = false;
  gp_Pnt a, b;
  double half = 0;  // half the larger side of the section (a post's reach in plan)
  Bnd_Box bounds;
};
bool timberMember(const Object& o) {
  return attr(o, "material_class") == "timber" && attr(o, "display_only") != "true" && !o.isContainer();
}
Piece pieceOf(const Document& d, const Object& o) {
  Piece p{&o, attr(o, "kind")};
  const auto expanded = frameMemberObject(d, o);
  const Object& own = expanded ? *expanded : o;
  p.bounds = construction::lineBounds(d, o);
  if (const auto* m = std::get_if<LinearMember>(&own.recipe.base)) {
    const auto world = d.parentTransform(o) * own.transform;
    p.a = m->start.Transformed(world);
    p.b = m->end.Transformed(world);
    p.half = std::max(m->section.width, m->section.depth) / 2;
    p.linear = true;
    p.edited = !own.recipe.modifiers.empty();
  }
  return p;
}
}  // namespace

bool hasTimberFrame(const Document& d, const std::string& within) {
  for (const auto& o : d.objects()) {
    if (!timberMember(o)) continue;
    if (!within.empty() && !d.isAncestor(within, o.id)) continue;
    const std::string role = attr(o, "kind");
    if (post(role) || role == "brace") return true;
  }
  return false;
}

namespace {
std::vector<FrameBrace> readBraces(const Document& d, const std::string& within) {
  Counted::add("frame braces");
  std::vector<Piece> posts, beams, braces;
  for (const auto& o : d.objects()) {
    if (!timberMember(o)) continue;
    const std::string role = attr(o, "kind");
    if (post(role))
      posts.push_back(pieceOf(d, o));
    else if (horizontal(role))
      beams.push_back(pieceOf(d, o));
    else if (role == "brace" && (within.empty() || d.isAncestor(within, o.id)))
      braces.push_back(pieceOf(d, o));
  }
  std::vector<FrameBrace> out;
  for (const auto& br : braces) {
    FrameBrace f;
    f.id = br.object->id;
    f.name = attr(*br.object, "frame_key").empty() ? br.object->name : attr(*br.object, "frame_key");
    f.evaluable = br.linear && !br.edited && br.a.Distance(br.b) > 1;
    if (!f.evaluable) {
      out.push_back(std::move(f));
      continue;
    }
    f.a = br.a;
    f.b = br.b;
    f.alongX = std::abs(br.b.X() - br.a.X()) >= std::abs(br.b.Y() - br.a.Y());
    f.zMin = std::min(br.a.Z(), br.b.Z());
    f.zMax = std::max(br.a.Z(), br.b.Z());
    const double height = f.zMax - f.zMin;
    for (auto* end : {&f.low, &f.high}) {
      end->at = (end == &f.low) == (br.a.Z() <= br.b.Z()) ? br.a : br.b;
      const gp_Pnt& p = end->at;
      for (const auto& c : posts) {
        if (!c.linear) continue;
        // In plan: the post's axis within its own half section of the brace's end.
        const double dx = (c.a.X() + c.b.X()) / 2 - p.X(), dy = (c.a.Y() + c.b.Y()) / 2 - p.Y();
        if (std::hypot(dx, dy) > c.half + kTol) continue;
        double x0, y0, z0, x1, y1, z1;
        c.bounds.Get(x0, y0, z0, x1, y1, z1);
        // Standing through the brace's storey: overlapping more than half the brace's height.
        if (std::min(z1, f.zMax) - std::max(z0, f.zMin) < height / 2) continue;
        end->posts.push_back(c.object->id);
        end->postTop = end->postTop ? std::max(*end->postTop, z1) : z1;
        end->postFoot = end->postFoot ? std::min(*end->postFoot, z0) : z0;
      }
      for (const auto& h : beams) {
        if (h.bounds.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        h.bounds.Get(x0, y0, z0, x1, y1, z1);
        if (p.X() < x0 - kTol || p.X() > x1 + kTol || p.Y() < y0 - kTol || p.Y() > y1 + kTol || p.Z() < z0 - kTol ||
            p.Z() > z1 + kTol)
          continue;
        if (touches(d.worldShape(*h.object), p)) end->horizontals.push_back(h.object->id);
      }
    }
    out.push_back(std::move(f));
  }
  return out;
}
}  // namespace

// Lane guispeed2: kept with the document until it changes (one check of the wall quantity asked four times and more).
std::vector<FrameBrace> frameBraces(const Document& d, const std::string& within) {
  return d.kept<std::vector<FrameBrace>>("frameBraces:" + within, [&] { return readBraces(d, within); });
}
}  // namespace sbr::construction
