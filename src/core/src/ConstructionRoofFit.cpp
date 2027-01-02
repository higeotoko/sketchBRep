// Lane frame-roof: see sbr/ConstructionRoofFit.h.
#include "sbr/ConstructionRoofFit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <GeomAbs_CurveType.hxx>
#include <GeomAbs_SurfaceType.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Pln.hxx>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"

namespace sbr::construction {
namespace {

constexpr double kNudge = 0.01;  // mm: a line on a face's edge is read just beside it

double loopArea2(const RoofFitLoop& p) {
  double a = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const auto& u = p[i];
    const auto& v = p[(i + 1) % p.size()];
    a += u.x * v.y - v.x * u.y;
  }
  return a;
}
bool inLoop(const RoofFitLoop& p, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
    if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
  return in;
}
bool inFace(const std::vector<RoofFitLoop>& loops, double x, double y) {
  int n = 0;
  for (const auto& l : loops) n += inLoop(l, x, y);
  return n % 2 == 1;
}
// The stretches of the line inside one face (even-odd over its loops).
void clipFace(const std::vector<RoofFitLoop>& loops, double px, double py, double dx, double dy,
              std::vector<std::pair<double, double>>& out) {
  std::vector<double> ts;
  for (const auto& p : loops)
    for (std::size_t i = 0; i < p.size(); ++i) {
      const auto& a = p[i];
      const auto& b = p[(i + 1) % p.size()];
      // The side of the line each end is on (half-open, so a corner on the line counts once).
      const double sa = dx * (a.y - py) - dy * (a.x - px), sb = dx * (b.y - py) - dy * (b.x - px);
      if ((sa > 0) == (sb > 0)) continue;
      const double u = sa / (sa - sb);
      const double qx = a.x + u * (b.x - a.x), qy = a.y + u * (b.y - a.y);
      ts.push_back(((qx - px) * dx + (qy - py) * dy) / (dx * dx + dy * dy));
    }
  std::sort(ts.begin(), ts.end());
  for (std::size_t i = 0; i + 1 < ts.size(); i += 2)
    if (ts[i + 1] - ts[i] > 1e-9) out.emplace_back(ts[i], ts[i + 1]);
}
double total(const std::vector<std::pair<double, double>>& s) {
  double sum = 0.0;
  for (const auto& [a, b] : s) sum += b - a;
  return sum;
}

struct ReadFace {
  int plane = -1;
  std::vector<RoofFitLoop> loops;
};

}  // namespace

double RoofFitPlane::slope() const { return std::hypot(a, b); }

bool RoofFitPlane::covers(double x, double y) const {
  for (const auto& f : faces)
    if (inFace(f, x, y)) return true;
  return false;
}

double RoofFitPlane::planArea() const {
  double area = 0.0;
  for (const auto& f : faces) {
    double face = 0.0, largest = 0.0;
    for (const auto& l : f) {
      const double part = std::abs(loopArea2(l)) / 2;
      face += part;
      largest = std::max(largest, part);
    }
    area += 2 * largest - face;  // the outer loop less its holes
  }
  return area;
}

std::vector<std::pair<double, double>> RoofFitPlane::clip(double px, double py, double dx, double dy) const {
  const double length = std::hypot(dx, dy);
  if (length < 1e-12) return {};
  // Beside the line on both sides, the longer kept: a line along a face's edge (a rafter at the verge, a purlin at
  // the wall the roof ends against) is the stretch of that edge.
  std::vector<std::pair<double, double>> best;
  for (const double side : {-1.0, 1.0}) {
    const double ox = -dy / length * kNudge * side, oy = dx / length * kNudge * side;
    std::vector<std::pair<double, double>> parts;
    for (const auto& f : faces) clipFace(f, px + ox, py + oy, dx, dy, parts);
    std::sort(parts.begin(), parts.end());
    std::vector<std::pair<double, double>> joined;
    for (const auto& s : parts) {
      if (!joined.empty() && s.first <= joined.back().second + 0.05 / length)
        joined.back().second = std::max(joined.back().second, s.second);
      else
        joined.push_back(s);
    }
    if (total(joined) > total(best) + 1e-9) best = std::move(joined);
  }
  return best;
}

namespace {
// The underside's faces of a roof's solid as planes (roof.planes); `level` takes the level ones too, `unread` counts the ones that
// look down and are no plane with straight sides.
void readUnderside(const doc::Object& o, const doc::Document& document, const TopoDS_Shape& shape, const gp_Trsf& toFrame, bool level,
                   RoofFit& roof, std::vector<TopoDS_Face>& under, std::vector<ReadFace>& faces, int* unread) {
  const auto local = [&](gp_Pnt p) {
    const double z = p.Z();
    p.SetZ(0.0);
    p.Transform(toFrame);
    return gp_Pnt(p.X(), p.Y(), z);
  };
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) {
      if (unread) ++*unread;
      continue;
    }
    gp_Dir normal = surface.Plane().Axis().Direction();
    if (!surface.Plane().Direct()) normal.Reverse();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    if (normal.Z() > -1e-6) continue;  // looks up, or upright
    if (doc::roofOpeningSide(o, face, document.worldTransform(o))) continue;  // docs/lanes/roofparts1.md
    // Its loops, in plan; a face with a side that is not straight is not a roof plane this reads.
    ReadFace read;
    bool straight = true;
    gp_Pnt on;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More() && straight; w.Next()) {
      RoofFitLoop loop;
      for (BRepTools_WireExplorer x(TopoDS::Wire(w.Current()), face); x.More(); x.Next()) {
        if (BRepAdaptor_Curve(x.Current()).GetType() != GeomAbs_Line) {
          straight = false;
          break;
        }
        on = local(BRep_Tool::Pnt(x.CurrentVertex()));
        loop.push_back({on.X(), on.Y()});
      }
      if (loop.size() >= 3) read.loops.push_back(std::move(loop));
    }
    if (!straight || read.loops.empty()) {
      if (unread) ++*unread;
      continue;
    }
    // z = a x + b y + c in the frame: the normal turned with the plan.
    gp_Vec n(normal);
    gp_Trsf turn = toFrame;
    turn.SetTranslationPart(gp_Vec(0, 0, 0));
    n.Transform(turn);
    const double a = -n.X() / n.Z(), b = -n.Y() / n.Z(), c = on.Z() - a * on.X() - b * on.Y();
    if (!level && std::hypot(a, b) < 1e-6) continue;  // level: nothing falls on it
    int index = -1;
    for (std::size_t i = 0; i < roof.planes.size(); ++i)
      if (std::abs(roof.planes[i].a - a) < 1e-7 && std::abs(roof.planes[i].b - b) < 1e-7 &&
          std::abs(roof.planes[i].z(on.X(), on.Y()) - on.Z()) < 1e-3)
        index = static_cast<int>(i);
    if (index < 0) {
      index = static_cast<int>(roof.planes.size());
      roof.planes.push_back({a, b, c, {}});
    }
    read.plane = index;
    roof.planes[index].faces.push_back(read.loops);
    under.push_back(face);
    faces.push_back(std::move(read));
  }
}
}  // namespace

std::optional<RoofFit> roofByShape(const doc::Document& document, const doc::Object& o) {
  const TopoDS_Shape shape = document.worldShape(o);
  if (shape.IsNull()) return std::nullopt;
  RoofFit roof;
  roof.id = o.id;
  roof.name = o.name;
  std::vector<TopoDS_Face> under;
  std::vector<ReadFace> faces;
  int unread = 0;
  readUnderside(o, document, shape, gp_Trsf(), true, roof, under, faces, &unread);
  if (unread > 0 || roof.planes.empty()) return std::nullopt;
  return roof;
}

int RoofFit::planeAt(double x, double y) const {
  for (std::size_t i = 0; i < planes.size(); ++i)
    if (planes[i].covers(x, y)) return static_cast<int>(i);
  return -1;
}

std::vector<RoofFit> roofsToFit(const doc::Document& document, const gp_Trsf& toFrame) {
  std::vector<RoofFit> out;
  const auto local = [&](gp_Pnt p) {
    const double z = p.Z();
    p.SetZ(0.0);
    p.Transform(toFrame);
    return gp_Pnt(p.X(), p.Y(), z);
  };
  for (const auto& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "roof") continue;
    const auto spec = doc::Modeler::roofSpecIn(document, o.id);
    if (!spec) continue;
    RoofFit roof;
    roof.id = o.id;
    roof.name = o.name;
    roof.kind = spec->kind;
    roof.bearing = spec->height;
    for (const gp_Pnt& p : spec->outline) {
      const gp_Pnt q = local(p);
      roof.outline.push_back({q.X(), q.Y()});
    }
    const auto joins = o.attributes.find("roof_joins");
    roof.joined = joins != o.attributes.end() && !joins->second.empty();

    const TopoDS_Shape shape = document.worldShape(o);
    std::vector<TopoDS_Face> under;
    std::vector<ReadFace> faces;
    readUnderside(o, document, shape, toFrame, false, roof, under, faces, nullptr);
    if (roof.planes.empty()) continue;

    // The lines where two planes meet: the edges two underside faces of different planes share.
    TopTools_IndexedDataMapOfShapeListOfShape owners;
    TopExp::MapShapesAndAncestors(shape, TopAbs_EDGE, TopAbs_FACE, owners);
    std::vector<RoofFitLine> raw;
    for (int k = 1; k <= owners.Extent(); ++k) {
      std::vector<int> planes;
      for (const TopoDS_Shape& f : owners(k))
        for (std::size_t i = 0; i < under.size(); ++i)
          if (under[i].IsSame(f) && std::find(planes.begin(), planes.end(), faces[i].plane) == planes.end())
            planes.push_back(faces[i].plane);
      if (planes.size() != 2) continue;
      const TopoDS_Edge edge = TopoDS::Edge(owners.FindKey(k));
      if (BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) continue;
      gp_Pnt p = local(BRep_Tool::Pnt(TopExp::FirstVertex(edge))), q = local(BRep_Tool::Pnt(TopExp::LastVertex(edge)));
      const double run = std::hypot(q.X() - p.X(), q.Y() - p.Y());
      if (run < 1e-6) continue;
      // Ridge-like (the roof is the lower of the two planes beside the line) or a valley (the higher).
      const auto& first = roof.planes[planes[0]];
      const auto& second = roof.planes[planes[1]];
      const double mx = (p.X() + q.X()) / 2, my = (p.Y() + q.Y()) / 2;
      const double nx = -(q.Y() - p.Y()) / run, ny = (q.X() - p.X()) / run;
      bool convex = true, known = false;
      for (const double side : {1.0, -1.0}) {
        const double sx = mx + nx * side, sy = my + ny * side;
        if (first.covers(sx, sy)) {
          convex = first.z(sx, sy) < second.z(sx, sy);
          known = true;
          break;
        }
        if (second.covers(sx, sy)) {
          convex = second.z(sx, sy) < first.z(sx, sy);
          known = true;
          break;
        }
      }
      if (!known) continue;
      RoofFitLine line;
      line.planes[0] = std::min(planes[0], planes[1]);
      line.planes[1] = std::max(planes[0], planes[1]);
      const bool level = std::abs(p.Z() - q.Z()) < 1e-3;
      line.kind = !convex ? RoofFitLine::Kind::Valley : level ? RoofFitLine::Kind::Ridge : RoofFitLine::Kind::Hip;
      // The lower end first; a level line from the lower x, then y.
      const bool swap = level ? (q.X() < p.X() - 1e-6 || (std::abs(q.X() - p.X()) <= 1e-6 && q.Y() < p.Y())) : q.Z() < p.Z();
      line.from = swap ? q : p;
      line.to = swap ? p : q;
      raw.push_back(line);
    }
    // Pieces of one line (an edge cut where a face is in parts) joined end to end.
    std::sort(raw.begin(), raw.end(), [](const RoofFitLine& u, const RoofFitLine& v) {
      if (u.planes[0] != v.planes[0]) return u.planes[0] < v.planes[0];
      if (u.planes[1] != v.planes[1]) return u.planes[1] < v.planes[1];
      if (std::abs(u.from.X() - v.from.X()) > 1e-6) return u.from.X() < v.from.X();
      if (std::abs(u.from.Y() - v.from.Y()) > 1e-6) return u.from.Y() < v.from.Y();
      return u.from.Z() < v.from.Z();
    });
    for (bool again = true; again;) {
      again = false;
      for (std::size_t i = 0; i < raw.size() && !again; ++i)
        for (std::size_t j = 0; j < raw.size() && !again; ++j) {
          if (i == j || raw[i].kind != raw[j].kind || raw[i].planes[0] != raw[j].planes[0] ||
              raw[i].planes[1] != raw[j].planes[1] || raw[i].to.Distance(raw[j].from) > 1e-3)
            continue;
          const gp_Vec u(raw[i].from, raw[i].to), v(raw[j].from, raw[j].to);
          if (u.Crossed(v).Magnitude() > 1e-6 * u.Magnitude() * v.Magnitude()) continue;
          raw[i].to = raw[j].to;
          raw.erase(raw.begin() + static_cast<std::ptrdiff_t>(j));
          again = true;
        }
    }
    roof.lines = std::move(raw);
    out.push_back(std::move(roof));
  }
  std::sort(out.begin(), out.end(), [](const RoofFit& a, const RoofFit& b) { return a.id < b.id; });
  return out;
}

std::vector<doc::ObjectId> raftersInsideRoofs(const doc::Document& document, const std::vector<doc::ObjectId>& shown) {
  std::vector<doc::ObjectId> out;
  if (shown.empty()) return out;
  std::vector<std::pair<RoofFit, double>> roofs;  // with its thickness
  for (auto& roof : roofsToFit(document, gp_Trsf())) {
    if (std::find(shown.begin(), shown.end(), roof.id) == shown.end()) continue;
    const auto spec = doc::Modeler::roofSpecIn(document, roof.id);
    if (spec) roofs.emplace_back(std::move(roof), spec->thickness);
  }
  if (roofs.empty()) return out;
  for (const auto& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || o.shape.IsNull()) continue;
    if (kind->second != "rafter" && kind->second != "hip_rafter" && kind->second != "valley_rafter" &&
        kind->second != "roof_sheathing")  // lane roofparts1: the boards are in the roof's layers too
      continue;
    std::vector<gp_Pnt> corners;
    gp_XYZ sum(0, 0, 0);
    const TopoDS_Shape shape = document.worldShape(o);
    for (TopExp_Explorer e(shape, TopAbs_VERTEX); e.More(); e.Next()) {
      corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
      sum += corners.back().XYZ();
    }
    if (corners.empty()) continue;
    const gp_Pnt middle(sum / static_cast<double>(corners.size()));
    for (const auto& [roof, thickness] : roofs) {
      bool inside = true;
      for (const gp_Pnt& p : corners) {
        // A corner on the roof's edge is read a little towards the member's middle.
        const double dx = middle.X() - p.X(), dy = middle.Y() - p.Y(), d = std::hypot(dx, dy);
        const double qx = p.X() + (d > 1e-9 ? dx / d * 2 : 0), qy = p.Y() + (d > 1e-9 ? dy / d * 2 : 0);
        const int k = roof.planeAt(qx, qy);
        if (k < 0) {
          inside = false;
          break;
        }
        const auto& plane = roof.planes[static_cast<std::size_t>(k)];
        const double under = plane.z(p.X(), p.Y()), top = under + thickness * std::sqrt(1 + plane.slope() * plane.slope());
        if (p.Z() < under - 0.5 || p.Z() > top + 0.5) {
          inside = false;
          break;
        }
      }
      if (inside) {
        out.push_back(o.id);
        break;
      }
    }
  }
  return out;
}

std::vector<RoofCoverFinding> membersThroughRoofs(const doc::Document& document) {
  std::vector<RoofCoverFinding> out;
  const auto roofs = roofsToFit(document, gp_Trsf());
  if (roofs.empty()) return out;
  struct Part {
    const doc::Object* object;
    std::vector<gp_Pnt> corners;
  };
  std::vector<Part> parts;
  for (const auto& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const std::string& k = kind->second;
    if (k != "rafter" && k != "hip_rafter" && k != "valley_rafter" && k != "purlin" && k != "ridge" && k != "roof_post" &&
        k != "sloped_beam" && k != "eave_arm" && k != "verge_arm" && k != "roof_sheathing" && k != "blocking")  // lane nobori1: a 登り梁's top is on the roof's underside (nobori2: 転び止め)
      continue;
    Part part{&o, {}};
    const TopoDS_Shape shape = document.worldShape(o);
    for (TopExp_Explorer e(shape, TopAbs_VERTEX); e.More(); e.Next()) part.corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
    parts.push_back(std::move(part));
  }
  for (const auto& roof : roofs) {
    const auto spec = doc::Modeler::roofSpecIn(document, roof.id);
    if (!spec) continue;
    RoofCoverFinding f;
    f.roof = roof.id;
    f.roofName = roof.name;
    for (const auto& part : parts) {
      double out_ = 0;
      for (const gp_Pnt& p : part.corners) {
        const int k = roof.planeAt(p.X(), p.Y());
        if (k < 0) continue;
        const auto& plane = roof.planes[static_cast<std::size_t>(k)];
        const double top = plane.z(p.X(), p.Y()) + spec->thickness * std::sqrt(1 + plane.slope() * plane.slope());
        // Within this roof's own depth (a member of another roof higher up over the same plan is not this one's).
        if (p.Z() > top + 1 && p.Z() < top + 300) out_ = std::max(out_, p.Z() - top);
      }
      if (out_ > 0) {
        f.members.push_back(part.object->id);
        f.most = std::max(f.most, out_);
      }
    }
    if (f.members.empty()) continue;
    char text[400];
    std::snprintf(text, sizeof text,
                  "小屋組の部材 %d 本が、屋根「%s」の上面から出ています（最大 %.0f mm）。屋根ふき材の下に隠れるはずの部材で、立面図・配置図に線として出ます。"
                  "架構を作り直す（屋根に合わせる）か、屋根の厚さ・屋根の構成（垂木の層の厚さ）と垂木の断面を確かめます",
                  static_cast<int>(f.members.size()), f.roofName.c_str(), f.most);
    f.text = text;
    out.push_back(std::move(f));
  }
  return out;
}

}  // namespace sbr::construction
