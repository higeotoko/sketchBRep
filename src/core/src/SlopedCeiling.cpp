// Lane nobori4: see sbr/doc/SlopedCeiling.h.
#include "sbr/doc/SlopedCeiling.h"
#include "KeptArguments.h"  // lane fuzz1

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Face.hxx>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/doc/Schedules.h"  // isFloorLevelName

namespace sbr::doc {
namespace {
constexpr double kTiny = 1.0;  // mm2: a sliver left by the booleans is no piece

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::optional<gp_Pnt> point(const std::string& text) {
  double x = 0, y = 0, z = 0;
  if (std::sscanf(text.c_str(), "%lf,%lf,%lf", &x, &y, &z) != 3) return std::nullopt;
  return gp_Pnt(x, y, z);
}

TopoDS_Shape planFace(const std::vector<std::pair<double, double>>& loop) {
  if (loop.size() < 3) return {};
  BRepBuilderAPI_MakePolygon poly;
  for (const auto& [x, y] : loop) poly.Add(gp_Pnt(x, y, 0));
  poly.Close();
  if (!poly.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(poly.Wire(), true);
  return face.IsDone() ? face.Shape() : TopoDS_Shape();
}
TopoDS_Shape common(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  if (a.IsNull() || b.IsNull()) return {};
  KeptArguments<BRepAlgoAPI_Common> op(a, b);
  return op.IsDone() ? op.Shape() : TopoDS_Shape();
}
TopoDS_Shape cut(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  if (a.IsNull()) return {};
  if (b.IsNull()) return a;
  KeptArguments<BRepAlgoAPI_Cut> op(a, b);
  return op.IsDone() ? op.Shape() : TopoDS_Shape();
}
double area(const TopoDS_Shape& s) {
  if (s.IsNull()) return 0.0;
  GProp_GProps props;
  BRepGProp::SurfaceProperties(s, props);
  return props.Mass();
}
// A roof plane's faces (plan) as one shape: a point is in a face inside an odd number of its loops.
TopoDS_Shape planeFaces(const construction::RoofFitPlane& plane) {
  TopoDS_Shape all;
  for (const auto& loops : plane.faces) {
    std::vector<std::pair<std::size_t, double>> order;
    for (std::size_t i = 0; i < loops.size(); ++i) {
      double twice = 0.0;
      for (std::size_t k = 0; k < loops[i].size(); ++k) {
        const auto &p = loops[i][k], &q = loops[i][(k + 1) % loops[i].size()];
        twice += p.x * q.y - q.x * p.y;
      }
      order.push_back({i, std::abs(twice)});
    }
    std::sort(order.begin(), order.end(), [](const auto& x, const auto& y) { return x.second > y.second; });
    TopoDS_Shape face;
    for (const auto& [i, unused] : order) {
      std::vector<std::pair<double, double>> loop;
      for (const auto& p : loops[i]) loop.emplace_back(p.x, p.y);
      const TopoDS_Shape f = planFace(loop);
      if (f.IsNull()) continue;
      face = face.IsNull() ? f : cut(face, f);  // the first (largest) is the outer one; the others holes
    }
    if (face.IsNull()) continue;
    if (all.IsNull()) {
      all = face;
    } else {
      TopoDS_Compound c;
      BRep_Builder b;
      b.MakeCompound(c);
      b.Add(c, all);
      b.Add(c, face);
      all = c;
    }
  }
  return all;
}
// The half-plane a x + b y + c <= 0 (plan) within a big square round (cx, cy) (Sutherland–Hodgman on the square).
TopoDS_Shape halfPlane(double a, double b, double c, double cx, double cy) {
  constexpr double R = 1e6;
  std::vector<std::pair<double, double>> in = {{cx - R, cy - R}, {cx + R, cy - R}, {cx + R, cy + R}, {cx - R, cy + R}}, out;
  const auto f = [&](const std::pair<double, double>& p) { return a * p.first + b * p.second + c; };
  for (std::size_t i = 0; i < in.size(); ++i) {
    const auto &p = in[i], &q = in[(i + 1) % in.size()];
    const double fp = f(p), fq = f(q);
    if (fp <= 0) out.push_back(p);
    if ((fp < 0) != (fq < 0) && std::abs(fp - fq) > 1e-12) {
      const double t = fp / (fp - fq);
      out.push_back({p.first + t * (q.first - p.first), p.second + t * (q.second - p.second)});
    }
  }
  return planFace(out);
}

struct Plane {
  const construction::RoofFit* roof = nullptr;
  const construction::RoofFitPlane* plane = nullptr;
  double drop = 0.0;
  double zAt = 0.0;  // its underside over the room's marker, for the order
};

// The 登り梁 on a roof plane: the plumb depth of the deepest (their top on the plane), 0 when none.
double beamDrop(const Document& document, const construction::RoofFitPlane& plane) {
  double drop = 0.0;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "sloped_beam") continue;
    const auto low = point(attr(o, "low_end_top")), high = point(attr(o, "high_end_top"));
    if (!low || !high) continue;
    const double mx = (low->X() + high->X()) / 2, my = (low->Y() + high->Y()) / 2, mz = (low->Z() + high->Z()) / 2;
    if (!plane.covers(mx, my) || std::abs(plane.z(mx, my) - mz) > 20.0) continue;
    double depth = 0.0;
    if (const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base))
      if (const auto* d = document.findDefinition(instance->definitionId))
        for (const auto& inner : d->objects)
          if (const auto* m = std::get_if<LinearMember>(&inner.recipe.base)) depth = std::max(depth, m->section.depth);
    drop = std::max(drop, depth * std::sqrt(1 + plane.slope() * plane.slope()));
  }
  return drop;
}

void addPieces(SlopedCeiling& out, const TopoDS_Shape& region, double a, double b, double c, bool flat, const std::string& roof,
               double drop) {
  if (region.IsNull()) return;
  for (TopExp_Explorer e(region, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    GProp_GProps props;
    BRepGProp::SurfaceProperties(face, props);
    const double faceArea = props.Mass();
    if (faceArea < kTiny) continue;
    SlopedCeilingPiece piece;
    for (BRepTools_WireExplorer w(BRepTools::OuterWire(face), face); w.More(); w.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(w.CurrentVertex());
      piece.outline.emplace_back(p.X(), p.Y(), 0.0);
    }
    if (piece.outline.size() < 3) continue;
    piece.a = a, piece.b = b, piece.c = c, piece.flat = flat, piece.roof = roof, piece.drop = drop;
    piece.area = faceArea;
    const gp_Pnt g = props.CentreOfMass();
    piece.mean = a * g.X() + b * g.Y() + c - out.floorZ;
    out.area += faceArea;
    out.volume += faceArea * piece.mean;
    for (const gp_Pnt& p : piece.outline) {
      const double h = a * p.X() + b * p.Y() + c - out.floorZ;
      out.lowest = std::min(out.lowest, h);
      out.highest = std::max(out.highest, h);
    }
    out.pieces.push_back(std::move(piece));
  }
}
}  // namespace

std::optional<SlopedCeiling> slopedCeiling(const Document& document, const RoomInfo& room, const RoomFinish& finish) {
  if (!finish.slopedCeiling || finish.noCeiling || !room.closed || !room.innerKnown || room.inner.size() < 3) return std::nullopt;
  SlopedCeiling out;
  out.floorZ = room.at.Z() + finish.floorOffset.value_or(0.0);  // lane lawsafe1: 「室の床面から」 (令21条2項), the room's own
  out.lowest = 1e300, out.highest = -1e300;
  std::vector<std::pair<double, double>> loop;
  double cx = 0, cy = 0;
  for (const gp_Pnt& p : room.inner) loop.emplace_back(p.X(), p.Y()), cx += p.X(), cy += p.Y();
  cx /= room.inner.size(), cy /= room.inner.size();
  TopoDS_Shape remaining = planFace(loop);
  if (remaining.IsNull()) return std::nullopt;
  // The floor level over the room (a storey's FL, not the eaves' or the like): roofs bearing well over it are another storey's (a
  // storey's roof bears a storey's height over its floor). Lane houses6a: a 下屋 bears at that level, or some 100 to 400 mm over it
  // when it is raised for its 登り梁・腕木 (roof_adjust): its room was told that no roof is over it.
  double ceilingOfStorey = 1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.elevation > out.floorZ + 1800.0) ceilingOfStorey = std::min(ceilingOfStorey, l.elevation);
  const std::vector<construction::RoofFit> roofs = construction::roofsToFit(document, gp_Trsf());
  std::vector<Plane> planes;
  for (const auto& roof : roofs) {
    // Lane houses6fix: a 小屋裏 storey's roof bears less than a metre over its own floor: that storey's rooms' (their ceiling), not
    // the storey's below, whose ceiling went up through the floor.
    std::optional<double> own;
    if (const auto spec = Modeler::roofSpecIn(document, roof.id)) own = Modeler::roofOwnFloor(document, *spec, roof.id);
    if (own && *own > out.floorZ + 1800.0) continue;
    const bool attic = own && std::abs(*own - room.at.Z()) < 300.0;
    if ((!attic && roof.bearing <= out.floorZ + 1000.0) || roof.bearing >= ceilingOfStorey + 1000.0) continue;
    for (const auto& plane : roof.planes) planes.push_back({&roof, &plane, beamDrop(document, plane), plane.z(cx, cy)});
  }
  std::sort(planes.begin(), planes.end(), [](const Plane& x, const Plane& y) { return x.zAt < y.zAt; });
  const bool capped = finish.ceilingHeight > 0;
  const double cap = out.floorZ + finish.ceilingHeight;
  for (const Plane& p : planes) {
    const TopoDS_Shape faces = planeFaces(*p.plane);
    const TopoDS_Shape under = common(remaining, faces);
    if (area(under) < kTiny) continue;
    remaining = cut(remaining, faces);
    const double a = p.plane->a, b = p.plane->b, c = p.plane->c - p.drop;
    if (p.drop > 0) out.underBeams = true;
    if (capped) {
      const TopoDS_Shape low = halfPlane(a, b, c - cap, cx, cy);
      addPieces(out, common(under, low), a, b, c, false, p.roof->id, p.drop);
      addPieces(out, cut(under, low), 0, 0, cap, true, {}, 0.0);
    } else {
      addPieces(out, under, a, b, c, false, p.roof->id, p.drop);
    }
  }
  if (out.pieces.empty()) return std::nullopt;  // no roof over it
  const double left = area(remaining);
  if (left >= kTiny) {
    if (capped) {
      addPieces(out, remaining, 0, 0, cap, true, {}, 0.0);
      out.notes.push_back("屋根の無い部分は天井高 " + std::to_string(std::llround(finish.ceilingHeight)) + " mm で水平");
    } else {
      out.uncovered = left;
      char text[160];
      std::snprintf(text, sizeof text, "屋根の下でない部分（約 %.2f m²）は天井が無い。天井高を入れると、そこは水平に張る", left / 1e6);
      out.notes.push_back(text);
    }
  }
  if (out.area <= 0) return std::nullopt;
  out.average = out.volume / out.area;
  out.notes.push_back(out.underBeams ? "登り梁の下面に沿う（登り梁の天端＝屋根の下面から、せいを鉛直に引いた線）"
                                     : "屋根の下面に沿う（登り梁の無い屋根）");
  return out;
}

TopoDS_Shape slopedCeilingBoard(const SlopedCeiling& ceiling, double thickness) {
  TopoDS_Compound all;
  BRep_Builder builder;
  builder.MakeCompound(all);
  for (const SlopedCeilingPiece& piece : ceiling.pieces) {
    BRepBuilderAPI_MakePolygon poly;
    for (const gp_Pnt& p : piece.outline) poly.Add(gp_Pnt(p.X(), p.Y(), piece.a * p.X() + piece.b * p.Y() + piece.c));
    poly.Close();
    if (!poly.IsDone()) continue;
    BRepBuilderAPI_MakeFace face(poly.Wire(), true);
    if (!face.IsDone()) continue;
    BRepPrimAPI_MakePrism prism(face.Shape(), gp_Vec(0, 0, thickness));
    if (prism.IsDone()) builder.Add(all, prism.Shape());
  }
  return all;
}

std::optional<double> slopedCeilingZ(const SlopedCeiling& ceiling, double x, double y) {
  for (const SlopedCeilingPiece& piece : ceiling.pieces) {
    bool in = false;
    const auto& poly = piece.outline;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
      const gp_Pnt &a = poly[i], &b = poly[j];
      if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
    }
    if (in) return piece.a * x + piece.b * y + piece.c;
  }
  return std::nullopt;
}

std::optional<SlopedCeiling> slopedCeilingOfRoom(const Document& document, const ObjectId& room) {
  const Object* marker = document.find(room);
  if (!marker) return std::nullopt;
  const RoomFinish finish = roomFinishOf(*marker);
  if (!finish.slopedCeiling) return std::nullopt;
  for (const RoomInfo& r : Modeler::roomsIn(document))
    if (r.id == room) return slopedCeiling(document, r, finish);
  return std::nullopt;
}
}  // namespace sbr::doc
