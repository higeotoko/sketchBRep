// Lane roofparts1 (docs/lanes/roofparts1.md, その 2): see ConstructionRoofParts.h.
#include "sbr/ConstructionRoofParts.h"
#include "sbr/ConstructionGuide.h"  // lane roofmat1: section()

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <stdexcept>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Ax3.hxx>
#include <gp.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConvexOverlap.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::construction {
namespace {
using nlohmann::json;
void need(bool ok, const std::string& why) {
  if (!ok) throw std::runtime_error(why);
}
std::string mm(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", std::round(v * 10) / 10);
  return buf;
}
double number(const json& o, const char* key, const std::string& where, const std::string& name, double lo, double hi) {
  need(o.contains(key) && !o.at(key).is_null(),
       where + "." + key + "：" + name + "を入れます（公共建築木造工事標準仕様書は寸法を「特記による」としていて、決まった値はありません）");
  need(o.at(key).is_number(), where + "." + key + " must be a number (mm)");
  const double v = o.at(key).get<double>();
  need(std::isfinite(v) && v >= lo && v <= hi, where + "." + key + " must be " + mm(lo) + " to " + mm(hi) + " mm (" + name + ")");
  return v;
}
std::string text(const json& o, const char* key, const std::string& where) {
  if (!o.contains(key) || o.at(key).is_null()) return {};
  need(o.at(key).is_string(), where + "." + key + " must be text");
  return o.at(key).get<std::string>();
}
void only(const json& o, const std::set<std::string>& keys, const std::string& where) {
  need(o.is_object(), where + " must be an object or null");
  std::string list;
  for (const auto& k : keys) list += (list.empty() ? "" : ", ") + k;
  for (const auto& [key, unused] : o.items()) {
    (void)unused;
    need(keys.count(key) > 0, where + "." + key + " is not a choice (" + list + ")");
  }
}
double cross(double ax, double ay, double bx, double by) { return ax * by - ay * bx; }

// A roof plane's frame in plan: g uphill (unit), s its rise per run; u across the fall, t along it.
struct Fall {
  double gx = 0, gy = 0, s = 0, cosT = 1, sinT = 0;
  explicit Fall(const RoofFitPlane& p) : s(p.slope()) {
    if (s > 1e-9) gx = p.a / s, gy = p.b / s;
    cosT = 1 / std::sqrt(1 + s * s);
    sinT = s * cosT;
  }
  double t(double x, double y) const { return gx * x + gy * y; }
  double u(double x, double y) const { return -gy * x + gx * y; }
  double x(double u_, double t_) const { return -gy * u_ + gx * t_; }
  double y(double u_, double t_) const { return gx * u_ + gy * t_; }
};

double area2(const RoofFitLoop& l) {
  double a = 0;
  for (std::size_t i = 0; i < l.size(); ++i) {
    const auto &p = l[i], &q = l[(i + 1) % l.size()];
    a += p.x * q.y - q.x * p.y;
  }
  return a;
}
// Without the points that do not turn.
RoofFitLoop cornersOf(const RoofFitLoop& given) {
  RoofFitLoop l;
  for (const auto& p : given)
    if (l.empty() || std::hypot(p.x - l.back().x, p.y - l.back().y) > .5) l.push_back(p);
  while (l.size() > 1 && std::hypot(l.front().x - l.back().x, l.front().y - l.back().y) <= .5) l.pop_back();
  for (bool again = true; again && l.size() > 3;) {
    again = false;
    for (std::size_t i = 0; i < l.size(); ++i) {
      const auto &a = l[(i + l.size() - 1) % l.size()], &b = l[i], &c = l[(i + 1) % l.size()];
      const double d = std::hypot(c.x - a.x, c.y - a.y);
      if (d > 1e-6 && std::abs(cross(b.x - a.x, b.y - a.y, c.x - a.x, c.y - a.y)) / d > .05) continue;
      l.erase(l.begin() + static_cast<std::ptrdiff_t>(i));
      again = true;
      break;
    }
  }
  return l;
}

// The loop with each side moved in by `inset` of it (towards the plane's material, which is on the left).
RoofFitLoop insetLoop(const RoofFitLoop& l, const std::vector<double>& inset) {
  RoofFitLoop out;
  const std::size_t n = l.size();
  struct Line {
    double x, y, dx, dy;
  };
  std::vector<Line> lines;
  for (std::size_t i = 0; i < n; ++i) {
    const auto &a = l[i], &b = l[(i + 1) % n];
    const double d = std::hypot(b.x - a.x, b.y - a.y), dx = (b.x - a.x) / d, dy = (b.y - a.y) / d;
    lines.push_back({a.x - dy * inset[i], a.y + dx * inset[i], dx, dy});
  }
  for (std::size_t i = 0; i < n; ++i) {
    const Line &a = lines[(i + n - 1) % n], &b = lines[i];
    const double c = cross(a.dx, a.dy, b.dx, b.dy);
    if (std::abs(c) < 1e-6) {
      out.push_back({b.x, b.y});
      continue;
    }
    const double k = cross(b.x - a.x, b.y - a.y, b.dx, b.dy) / c;
    out.push_back({a.x + a.dx * k, a.y + a.dy * k});
  }
  return out;
}

// Loops (the outer first, the material on the left) whose holes touch or cross the outer edge make no face (a wing's roof
// starting at the eave of the main one): the holes there made 1 mm larger, cut through the edge. The faces left, as loops.
// `off` (lane roofux1fix): a part of the plan with no board, taken off too.
std::vector<std::vector<RoofFitLoop>> openedAtTouches(const std::vector<RoofFitLoop>& loops, const RoofFitLoop& off = {}) {
  const auto near_ = [&](const RoofFitPoint& p, const RoofFitLoop& l) {
    for (std::size_t i = 0; i < l.size(); ++i) {
      const auto &a = l[i], &b = l[(i + 1) % l.size()];
      const double dx = b.x - a.x, dy = b.y - a.y, d2 = dx * dx + dy * dy;
      const double t = d2 > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / d2, 0.0, 1.0) : 0;
      if (std::hypot(p.x - a.x - dx * t, p.y - a.y - dy * t) < 1) return true;
    }
    return false;
  };
  RoofFitPlane whole;
  whole.faces = {{loops.front()}};
  std::vector<RoofFitLoop> inside, touching;
  for (std::size_t i = 1; i < loops.size(); ++i) {
    bool at = std::any_of(loops[i].begin(), loops[i].end(), [&](const RoofFitPoint& p) { return !whole.covers(p.x, p.y); });
    for (std::size_t o = 0; o < loops.size(); ++o)
      if (o != i)
        for (const auto& p : loops[i]) at |= near_(p, loops[o]);
    if (at) touching.push_back(insetLoop(loops[i], std::vector<double>(loops[i].size(), 1.0)));
    else inside.push_back(loops[i]);
  }
  if (!off.empty()) touching.push_back(off);
  if (touching.empty()) return {loops};
  const auto faceOf = [](const RoofFitLoop& l) {
    BRepBuilderAPI_MakePolygon wire;
    for (const auto& p : l) wire.Add(gp_Pnt(p.x, p.y, 0));
    wire.Close();
    BRepBuilderAPI_MakeFace face(gp_Pln(gp::XOY()), wire.Wire());
    if (face.Face().Orientation() == TopAbs_REVERSED) return TopoDS::Face(face.Face().Oriented(TopAbs_FORWARD));
    return face.Face();
  };
  TopoDS_Shape rest = faceOf(loops.front());
  std::vector<RoofFitLoop> holes = touching;
  holes.insert(holes.end(), inside.begin(), inside.end());
  for (const auto& h : holes) {
    BRepAlgoAPI_Cut cut(rest, faceOf(h));
    need(cut.IsDone(), "The roof's plane could not be read as boards");
    rest = cut.Shape();
  }
  std::vector<std::vector<RoofFitLoop>> out;
  for (TopExp_Explorer f(rest, TopAbs_FACE); f.More(); f.Next()) {
    std::vector<RoofFitLoop> made;
    const TopoDS_Face face = TopoDS::Face(f.Current());
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      RoofFitLoop l;
      for (BRepTools_WireExplorer v(TopoDS::Wire(w.Current()), face); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(v.CurrentVertex());
        l.push_back({p.X(), p.Y()});
      }
      l = cornersOf(l);
      if (l.size() >= 3) made.push_back(l);
    }
    if (made.empty()) continue;
    std::sort(made.begin(), made.end(), [](const RoofFitLoop& a, const RoofFitLoop& b) { return std::abs(area2(a)) > std::abs(area2(b)); });
    for (std::size_t i = 0; i < made.size(); ++i)
      if ((area2(made[i]) > 0) != (i == 0)) std::reverse(made[i].begin(), made[i].end());
    out.push_back(std::move(made));
  }
  return out;
}

struct Eave {
  std::size_t plane = 0;
  double u0 = 0, u1 = 0, t = 0;  // on its plane; the plane's material on the left going u1 -> u0
  gp_Pnt start, end;             // in that direction (z on the plane)
};
// The planes' level lowest sides (軒先): rain runs over them. A hole's sides (a トップライト) and the sides standing on the upper
// storey's wall are none.
std::vector<Eave> eavesOf(const RoofFit& fit, const RoofPartsIn& in) {
  std::vector<Eave> out;
  for (std::size_t k = 0; k < fit.planes.size(); ++k) {
    const auto& plane = fit.planes[k];
    const Fall f(plane);
    if (f.s < 1e-6) continue;
    std::vector<Eave> own;
    for (const auto& face : plane.faces) {
      std::size_t outer = 0;
      for (std::size_t i = 1; i < face.size(); ++i)
        if (std::abs(area2(face[i])) > std::abs(area2(face[outer]))) outer = i;
      if (face.empty()) continue;
      RoofFitLoop l = cornersOf(face[outer]);
      if (area2(l) < 0) std::reverse(l.begin(), l.end());
      for (std::size_t i = 0; i < l.size(); ++i) {
        const auto &a = l[i], &b = l[(i + 1) % l.size()];
        const double d = std::hypot(b.x - a.x, b.y - a.y);
        if (d < 50) continue;
        // the material (left of it) is uphill of it, and it is level
        if (cross((b.x - a.x) / d, (b.y - a.y) / d, f.gx, f.gy) < 1 - 1e-6) continue;
        const gp_Pnt p(a.x, a.y, plane.z(a.x, a.y)), q(b.x, b.y, plane.z(b.x, b.y));
        if (p.Z() > fit.bearing + 1 || (in.onUpperWall && in.onUpperWall(p, q))) continue;
        own.push_back({k, f.u(b.x, b.y), f.u(a.x, a.y), f.t(a.x, a.y), p, q});
      }
    }
    // the parts of one line end to end (a face in parts)
    std::sort(own.begin(), own.end(), [](const Eave& a, const Eave& b) { return std::abs(a.t - b.t) > .5 ? a.t < b.t : a.u0 < b.u0; });
    for (const Eave& e : own) {
      if (!out.empty() && out.back().plane == k && std::abs(out.back().t - e.t) < .5 && e.u0 - out.back().u1 < 1) {
        out.back().u1 = e.u1;
        out.back().start = e.start;
      } else {
        out.push_back(e);
      }
    }
  }
  return out;
}

// A timber lying along the fall of a plane: across (u), its lower and upper ends as cut (t).
struct Along {
  std::size_t index = 0;
  double u = 0, low = 0, high = 0;
};
std::vector<Along> alongFall(const std::vector<RoofTimber>& timbers, const RoofFitPlane& plane, const std::set<std::string>& roles, double lift) {
  std::vector<Along> out;
  const Fall f(plane);
  for (std::size_t i = 0; i < timbers.size(); ++i) {
    const auto& p = timbers[i];
    if (!roles.count(p.role)) continue;
    const double dx = p.to.X() - p.from.X(), dy = p.to.Y() - p.from.Y(), run = std::hypot(dx, dy);
    if (run < 1 || std::abs(cross(dx, dy, f.gx, f.gy)) / run > 1e-4) continue;
    const gp_Pnt middle((p.from.XYZ() + p.to.XYZ()) / 2);
    if (!plane.covers(middle.X(), middle.Y()) || std::abs(plane.z(middle.X(), middle.Y()) + lift - middle.Z()) > 2) continue;
    const double a = f.t(p.from.X(), p.from.Y()), b = f.t(p.to.X(), p.to.Y());
    // a 登り梁・腕木 cut plumb at its lower end is drawn that much longer (ConstructionFrame.cpp sloped())
    const double cut = p.role == "rafter" ? 0 : p.section.depth * f.sinT;
    out.push_back({i, f.u(middle.X(), middle.Y()), std::min(a, b) + cut, std::max(a, b)});
  }
  std::sort(out.begin(), out.end(), [](const Along& a, const Along& b) { return a.u != b.u ? a.u < b.u : a.low < b.low; });
  return out;
}

// ---- 野地板 ----
struct Lay {
  double thickness = 0, off = 0;  // off: from the roof's underside to the board's, square to the slope
  bool rafterLayerOnly = false;   // 登り梁 with a 垂木 layer over them that the frame does not make
  std::string basis;
};
using Layers = std::vector<std::pair<std::string, double>>;  // from the top
std::size_t boardLayer(const Layers& layers) {  // its size: none
  std::size_t at = 0;
  while (at < layers.size() && layers[at].first.find("野地板") == std::string::npos) ++at;
  return at;
}
double layersUnder(const Layers& layers, std::size_t at, bool nobori, bool* rafterLayer) {
  double sum = 0;
  for (std::size_t i = at + 1; i < layers.size(); ++i) {
    const bool rafters = layers[i].first.rfind("垂木", 0) == 0;
    if (rafters && !nobori) continue;  // the 垂木 themselves
    sum += layers[i].second;
    if (rafterLayer) *rafterLayer |= rafters;
  }
  return sum;
}
Lay layOf(const RoofFit& fit, const RoofPartsIn& in, std::vector<std::string>& warnings) {
  Lay lay;
  const std::size_t at = boardLayer(in.layers);
  const bool layered = at < in.layers.size();
  if (in.choice.sheathing->thickness) {
    lay.thickness = *in.choice.sheathing->thickness;
    lay.basis = "input";
    if (layered && std::abs(in.layers[at].second - lay.thickness) > .05)
      warnings.push_back("要確認：屋根「" + fit.name + "」の野地板の厚さが、屋根の構成（" + mm(in.layers[at].second) + " mm）と架構の入力（" +
                         mm(lay.thickness) + " mm）で違います。架構の部材は入力の厚さで作りました。どちらかに合わせます。");
  } else {
    need(layered, "roof_parts.sheathing.thickness：野地板の厚さを入れるか、屋根「" + fit.name +
                      "」に野地板の層のある屋根の構成（set_roof_type）を付けます（公共建築木造工事標準仕様書は厚さを「特記による」としています）");
    lay.thickness = in.layers[at].second;
    lay.basis = "roof_type";
    need(lay.thickness >= 1, "屋根「" + fit.name + "」の構成の野地板の層に厚さがありません");
  }
  lay.off = in.rafterDepth + layersUnder(in.layers, at, in.nobori, &lay.rafterLayerOnly);
  if (in.roofThickness > 0 && lay.off + lay.thickness > in.roofThickness + .5)
    warnings.push_back("要確認：屋根「" + fit.name + "」の野地板の上の面が、屋根の厚さ（" + mm(in.roofThickness) + " mm）より " +
                       mm(lay.off + lay.thickness - in.roofThickness) +
                       " mm 上に出ます。屋根の厚さ・屋根の構成（垂木の層の厚さ）を、垂木の断面と野地板に合わせます。");
  if (lay.rafterLayerOnly)
    warnings.push_back("要確認：屋根「" + fit.name +
                       "」の構成には登り梁の上に垂木の層があります。その垂木は架構の部材として作っていないので、野地板は垂木の層の上の高さに置きました。");
  return lay;
}

// The polygon given by plan stations of its fall and heights over (or under) its axis, in the member's own (along, up).
struct SideOf {
  double tLow, zLow, c, sn, s, d, length;
  bool lowFirst;
  SideOf(const RoofTimber& p, const Fall& f) {
    lowFirst = f.t(p.from.X(), p.from.Y()) <= f.t(p.to.X(), p.to.Y());
    s = std::abs(p.to.Z() - p.from.Z()) / std::hypot(p.to.X() - p.from.X(), p.to.Y() - p.from.Y());
    c = 1 / std::sqrt(1 + s * s), sn = s * c, d = p.section.depth, length = p.from.Distance(p.to);
    const gp_Pnt& low = lowFirst ? p.from : p.to;
    tLow = f.t(low.X(), low.Y()), zLow = low.Z();
  }
  std::array<double, 2> at(double t, double z) const {
    const double dt = t - tLow, dz = z - zLow, along = dt * c + dz * sn;
    return {lowFirst ? along : length - along, -dt * sn + dz * c + d / 2};
  }
};

// A 垂木 ending on a 隅棟 is cut square there: the corner of its top past the line stands in the next plane's boards. Taken off
// along their underside (its 配付け to the 隅木 is not modelled).
void trimAtHips(const RoofFit& fit, const RoofPartsIn& in, double off, std::vector<RoofTimber>& timbers) {
  for (std::size_t k = 0; !in.nobori && k < fit.planes.size(); ++k) {  // (the 登り梁 stop at the 隅木's face)
    const auto& plane = fit.planes[k];
    const Fall f(plane);
    if (f.s < 1e-6) continue;
    for (const auto& a : alongFall(timbers, plane, {"rafter"}, in.rafterDepth / f.cosT)) {
      RoofTimber& r = timbers[a.index];
      const gp_Pnt high = r.from.Z() > r.to.Z() ? r.from : r.to;
      for (const double side : {-1.0, 1.0}) {
        const double u = a.u + side * r.section.width / 2, x = f.x(u, a.high), y = f.y(u, a.high);
        const int other = fit.planeAt(x, y);
        if (other < 0 || other == static_cast<int>(k)) continue;
        const auto& next = fit.planes[static_cast<std::size_t>(other)];
        const auto under = [&](double t) { return next.z(f.x(u, t), f.y(u, t)) + off * std::sqrt(1 + next.slope() * next.slope()); };
        if (high.Z() <= under(a.high) + .05) continue;
        const SideOf own(r, f);
        const double t0 = a.high - 2 * r.section.width - 50, t1 = a.high + 50;
        r.cuts.push_back({own.at(t0, under(t0)), own.at(t1, under(t1)), own.at(t1, under(t1) + 300), own.at(t0, under(t0) + 300)});
        r.attributes["hip_end"] = "trimmed";
        r.changed = true;
        break;  // the other corner is in its own plane
      }
    }
  }
  // A 谷木 (lane roofux1fix: of a 登り梁 roof too) ending at a 棟 or at the roof's edge: the corners of its square ends are over the planes falling away there.
  for (RoofTimber& r : timbers) {
    if (r.role != "valley_rafter" || r.key.rfind(in.prefix + "/", 0) != 0) continue;
    const gp_Pnt &low = r.from.Z() < r.to.Z() ? r.from : r.to, &high = r.from.Z() < r.to.Z() ? r.to : r.from;
    const double run = std::hypot(high.X() - low.X(), high.Y() - low.Y());
    if (run < 1) continue;
    const double rise = high.Z() - low.Z();
    // of a 登り梁 roof it is cut plumb at its lower end and drawn that much longer (ConstructionFrame.cpp sloped())
    const double plumb = in.nobori ? r.section.depth * rise / std::hypot(run, rise) : 0;
    Fall f(RoofFitPlane{});
    f.gx = (high.X() - low.X()) / run, f.gy = (high.Y() - low.Y()) / run;
    const double u0 = f.u(high.X(), high.Y());
    const SideOf own(r, f);
    std::vector<geom::MemberCut> cuts;
    for (const auto& [to, side] : {std::pair{-1.0, -1.0}, {-1.0, 0.0}, {-1.0, 1.0}, {1.0, -1.0}, {1.0, 0.0}, {1.0, 1.0}}) {
      const double end = to > 0 ? f.t(high.X(), high.Y()) : f.t(low.X(), low.Y()) + plumb;
      const double u = u0 + side * r.section.width / 2;
      const int k = fit.planeAt(f.x(u, end - .5 * to), f.y(u, end - .5 * to));
      if (k < 0) continue;
      const auto& p = fit.planes[static_cast<std::size_t>(k)];
      const auto under = [&](double t) { return p.z(f.x(u, t), f.y(u, t)) + off * std::sqrt(1 + p.slope() * p.slope()); };
      if ((to > 0 ? high.Z() : low.Z() + plumb * rise / run) <= under(end) + .05) continue;
      const double in0 = 2 * r.section.width + 50, t0 = to > 0 ? end - in0 : end - 50, t1 = to > 0 ? end + 50 : end + in0;
      cuts.push_back({own.at(t0, under(t0)), own.at(t1, under(t1)), own.at(t1, under(t1) + 300), own.at(t0, under(t0) + 300)});
    }
    if (cuts.empty()) continue;
    r.cuts.insert(r.cuts.end(), cuts.begin(), cuts.end());
    r.attributes["hip_end"] = "trimmed";
    r.changed = true;
  }
}

// Lane roofux1fix: where the boards of a plane come down on the 桁 along its eave (the plan station of the fall): a roof whose
// underside is at or under the 桁's top there (登り梁 let into the 桁, 大入れ). Boards run on past it would stand in the 桁.
std::optional<double> stopOnGirder(const RoofFit& fit, const RoofFitPlane& plane, double off, const std::vector<RoofTimber>& timbers) {
  static const std::set<std::string> girders = {"eave_beam", "rim_beam", "roof_beam"};
  const Fall f(plane);
  const auto at = [&](double t) { return plane.z(f.x(0, t), f.y(0, t)); };
  std::optional<double> stop;
  for (const auto& p : timbers) {
    if (!girders.count(p.role) || std::abs(p.from.Z() - p.to.Z()) > 1e-6) continue;
    const double dx = p.to.X() - p.from.X(), dy = p.to.Y() - p.from.Y(), run = std::hypot(dx, dy);
    if (run < 1 || std::abs(dx * f.gx + dy * f.gy) / run > 1e-4) continue;
    const double t = f.t(p.from.X(), p.from.Y()), half = p.section.width / 2, top = p.from.Z();
    if (std::abs(at(t) - fit.bearing) > f.s * p.section.width + 1) continue;  // not the one the eave bears on
    const double under = at(t) + off / f.cosT;
    if (under - f.s * half >= top - .5 || under + f.s * half < top - p.section.depth) continue;  // over it, or wholly under it
    const double u0 = f.u(p.from.X(), p.from.Y()), u1 = f.u(p.to.X(), p.to.Y());
    bool below = false;  // the plane is over it
    for (const auto& [a, b] : plane.clip(f.x(0, t), f.y(0, t), -f.gy, f.gx)) below |= std::min(b, std::max(u0, u1)) - std::max(a, std::min(u0, u1)) > 50;
    if (!below) continue;
    const double here = std::min(t + (top - under) / f.s, t + half);
    stop = std::max(stop.value_or(here), here);
  }
  return stop;
}

void boards(const RoofFit& fit, const RoofPartsIn& in, std::vector<RoofTimber>& timbers, RoofPartsOut& out) {
  const auto& choice = *in.choice.sheathing;
  const Lay lay = layOf(fit, in, out.warnings);
  trimAtHips(fit, in, lay.off, timbers);
  double total = 0;
  json list = json::array(), stopped = json::array();
  for (std::size_t k = 0; k < fit.planes.size(); ++k) {
    const auto& plane = fit.planes[k];
    const Fall f(plane);
    if (f.s < 1e-6) continue;
    RoofFitLoop bare;  // the eave past the 桁 the boards come down on
    if (const auto stop = stopOnGirder(fit, plane, lay.off, timbers)) {
      double u0 = 1e300, u1 = -1e300, t0 = 1e300;
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& q : loop) u0 = std::min(u0, f.u(q.x, q.y)), u1 = std::max(u1, f.u(q.x, q.y)), t0 = std::min(t0, f.t(q.x, q.y));
      if (*stop > t0 + 1) {
        for (const auto& [u, t] : {std::pair{u0 - 100, t0 - 100}, {u1 + 100, t0 - 100}, {u1 + 100, *stop}, {u0 - 100, *stop}}) bare.push_back({f.x(u, t), f.y(u, t)});
        stopped.push_back({{"plane", k}, {"short_mm", std::round(*stop - t0)}, {"reason", "屋根の下面が桁の上端より低く、板が桁に当たる"}});
      }
    }
    const gp_Vec normal(-f.gx * f.sinT, -f.gy * f.sinT, f.cosT);
    std::size_t n = 0;  // the plane's boards
    for (const auto& face : plane.faces) {
      if (face.empty()) continue;
      std::size_t outer = 0;
      for (std::size_t i = 1; i < face.size(); ++i)
        if (std::abs(area2(face[i])) > std::abs(area2(face[outer]))) outer = i;
      std::vector<RoofFitLoop> whole;
      for (std::size_t i = 0; i < face.size(); ++i) {
        RoofFitLoop l = cornersOf(face[i]);
        if (l.size() < 3) continue;
        if ((area2(l) > 0) != (i == outer)) std::reverse(l.begin(), l.end());  // the material on the left
        std::vector<double> inset;
        for (std::size_t e = 0; e < l.size(); ++e) {
          const auto &a = l[e], &b = l[(e + 1) % l.size()];
          const double d = std::hypot(b.x - a.x, b.y - a.y);
          // The board's top lies downhill of its underside: kept inside the line there (a 谷, the eave).
          double by = std::max(0.0, -(normal.X() * -(b.y - a.y) + normal.Y() * (b.x - a.x)) / d * lay.thickness);
          if (in.onUpperWall && in.onUpperWall(gp_Pnt(a.x, a.y, 0), gp_Pnt(b.x, b.y, 0))) by += in.wallHalf + .01;  // (.01: the outline is rounded)
          inset.push_back(by);
        }
        whole.insert(i == outer ? whole.begin() : whole.end(), insetLoop(l, inset));
      }
      if (whole.empty()) continue;
      for (const auto& loops : openedAtTouches(whole, bare)) {
        if (loops.empty() || area2(loops.front()) < 2e4) continue;
        // The board as a section (its outline on the slope) as long as it is thick.
        const auto onUnder = [&](const RoofFitPoint& p) { return gp_Pnt(p.x, p.y, plane.z(p.x, p.y) + lay.off / f.cosT); };
        gp_Pnt from = onUnder(loops.front().front());
        const auto up = geom::memberUp(gp_Dir(normal));
        need(up.ok(), up.error());
        const auto frame = geom::memberFrame(from, from.Translated(normal * lay.thickness), *up, 0);
        need(frame.ok(), frame.error());
        const gp_Vec ex(frame->XDirection()), ey(frame->YDirection());
        auto outline = std::make_shared<geom::SectionOutline>();
        double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300, area = 0;
        for (const auto& l : loops) {
          std::vector<std::array<double, 3>> points;
          for (const auto& p : l) {
            const gp_Vec v(from, onUnder(p));
            points.push_back({v.Dot(ex), v.Dot(ey), 0});
            x0 = std::min(x0, points.back()[0]), x1 = std::max(x1, points.back()[0]);
            y0 = std::min(y0, points.back()[1]), y1 = std::max(y1, points.back()[1]);
          }
          area += area2(l) / 2 / f.cosT;  // the holes' are negative
          outline->loops.push_back(std::move(points));
        }
        const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        for (auto& l : outline->loops)
          for (auto& p : l) p[0] = std::round((p[0] - cx) * 1000) / 1000, p[1] = std::round((p[1] - cy) * 1000) / 1000;
        from.Translate(ex * cx + ey * cy);
        RoofTimber b;
        b.role = "roof_sheathing";
        b.key = in.prefix + "/sheathing/" + std::to_string(k) + "/" + std::to_string(n++);
        b.from = from;
        b.to = from.Translated(normal * lay.thickness);
        b.anchorUp = 0;
        b.section.kind = geom::Section::Kind::Profile;
        b.section.width = x1 - x0;
        b.section.depth = y1 - y0;
        b.section.outline = outline;
        const double m2 = std::round(area / 1e4) / 100;
        b.attributes = {{"thickness_mm", mm(lay.thickness)}, {"area_m2", mm(0)}, {"thickness_from", lay.basis}};
        char words[32];
        std::snprintf(words, sizeof words, "%.2f", m2);
        b.attributes["area_m2"] = words;
        if (!choice.material.empty()) b.attributes["part_material"] = choice.material;
        if (!choice.fixing.empty()) b.attributes["part_fixing"] = choice.fixing;
        if (!choice.finish.empty()) b.attributes["part_finish"] = choice.finish;  // lane roofmat1
        total += m2;
        list.push_back({{"key", b.key}, {"plane", k}, {"area_m2", m2}});
        out.parts.push_back(std::move(b));
      }
    }
  }
  out.note["sheathing"] = {{"status", list.empty() ? "not_made" : "made"}, {"thickness", lay.thickness}, {"thickness_from", lay.basis},
                           {"under_mm", std::round(lay.off * 10) / 10}, {"area_m2", std::round(total * 100) / 100}, {"boards", list},
                           {"material", choice.material}, {"fixing", choice.fixing}, {"strength", "not_evaluated"}};
  if (!stopped.empty()) {
    out.note["sheathing"]["eaves_not_made"] = stopped;
    double most = 0;
    for (const auto& s : stopped) most = std::max(most, s.at("short_mm").get<double>());
    out.warnings.push_back("要確認：屋根「" + fit.name + "」の軒 " + std::to_string(stopped.size()) + " か所は、野地板を桁の上で止め、軒先まで作っていません（水平に " +
                           mm(most) + " mm 手前まで）：屋根の下面が桁の上端より低く（登り梁の大入れなど）、板が桁に当たるためです。桁から外の軒には、板を受ける材もありません。" +
                           "軒先まで作るには、桁との仕口（noboribari.eave_joint）を乗せ掛け・渡り腮・腕木（arms）にします。");
  }
  std::string open;
  if (choice.material.empty()) open += "種類（合板なら接着の程度）";
  if (choice.fixing.empty()) open += (open.empty() ? "" : "・") + std::string("釘の種類と間隔");
  if (!list.empty())
    out.warnings.push_back("要確認：屋根「" + fit.name + "」に野地板 厚 " + mm(lay.thickness) + " mm、" + mm(total) + " m²（勾配なりの面積）を作りました。" +
                           (open.empty() ? std::string() : open + "は未入力です（標準仕様書では特記）。") +
                           "板の割付け・継手、たわみ、水平構面の強さは未評価です。");
}

// ---- 鼻隠し ----
// The part of the member (its axis on its top) below plan station t0 of its fall, cut away plumb.
geom::MemberCut plumbCut(const RoofTimber& p, const Fall& f, double t0) {
  const SideOf own(p, f);
  const double z = own.zLow + own.s * (t0 - own.tLow), big = 3 * own.d / own.c + 200;
  return {own.at(t0 - big, z - big), own.at(t0, z - big), own.at(t0, z + big), own.at(t0 - big, z + big)};
}

void fascias(const RoofFit& fit, const RoofPartsIn& in, std::vector<RoofTimber>& timbers, RoofPartsOut& out) {
  const auto& choice = *in.choice.fascia;
  const auto eaves = eavesOf(fit, in);
  json list = json::array();
  int pieces = 0, bare = 0, longGap = 0;
  double total = 0, widest = 0;
  std::vector<char> made(eaves.size(), 0);
  std::vector<std::vector<Along>> held(eaves.size());
  for (std::size_t e = 0; e < eaves.size(); ++e) {
    const auto& plane = fit.planes[eaves[e].plane];
    for (const auto& a : alongFall(timbers, plane, {"rafter", "sloped_beam", "eave_arm"}, in.rafterDepth * std::sqrt(1 + plane.slope() * plane.slope())))
      if (a.u > eaves[e].u0 - 1 && a.u < eaves[e].u1 + 1 && std::abs(a.low - eaves[e].t) < 3) held[e].push_back(a);
    made[e] = held[e].size() >= 2;
  }
  // Two eaves meeting at a corner: at an 出隅 the first runs on by the board's thickness and the next stops against it; at an
  // 入隅 the first stops that much short.
  const auto turnAt = [&](std::size_t a, std::size_t b) {
    const gp_Vec p(eaves[a].start, eaves[a].end), q(eaves[b].start, eaves[b].end);
    return cross(p.X(), p.Y(), q.X(), q.Y()) / (p.Magnitude() * q.Magnitude());
  };
  int odd = 0;
  for (std::size_t e = 0; e < eaves.size(); ++e) {
    const Eave& eave = eaves[e];
    const auto& plane = fit.planes[eave.plane];
    const Fall f(plane);
    const double length = eave.u1 - eave.u0;
    json row = {{"plane", eave.plane}, {"length", std::round(length)}, {"bearers", held[e].size()}};
    if (!made[e]) {
      ++bare;
      row["status"] = "not_made";
      row["reason"] = "軒先まで来ている垂木・登り梁・腕木が 2 本未満です";
      list.push_back(row);
      continue;
    }
    double more = 0;  // past the end corner
    for (std::size_t o = 0; o < eaves.size(); ++o)
      if (o != e && made[o] && eave.end.Distance(eaves[o].start) < 2) {
        const double turn = turnAt(e, o);
        if (std::abs(std::abs(turn) - 1) < 1e-3) more = turn > 0 ? choice.thickness : -choice.thickness;
        else ++odd;
      }
    // Running up to the upper storey's wall (a 下屋's hipped or gable end): stopped at that wall's face.
    double begin = 0;
    const auto intoWall = [&](const gp_Pnt& p) {
      return in.onUpperWall && in.onUpperWall(p.Translated(gp_Vec(-f.gx, -f.gy, 0) * choice.thickness), p);
    };
    if (intoWall(eave.start)) begin = in.wallHalf;
    if (intoWall(eave.end)) more = -in.wallHalf;
    if (begin > 0 || more == -in.wallHalf) row["stopped_at_wall"] = true;
    // Stations from the eave's start: its direction is that of falling u.
    std::vector<double> stations;
    for (const auto& a : held[e]) stations.push_back(eave.u1 - a.u);
    std::sort(stations.begin(), stations.end());
    const double end = length + more;
    double gap = std::max(stations.front() - begin, std::min(end, length) - stations.back());
    for (std::size_t i = 0; i + 1 < stations.size(); ++i) gap = std::max(gap, stations[i + 1] - stations[i]);
    // The joints on the 垂木's middles (標準仕様書 10.4.1(1)(ｲ) 継手位置は、垂木心), no piece longer than the stock.
    std::vector<double> cuts{begin};
    while (end - cuts.back() > in.stock + .5) {
      double at = -1, spare = -1;
      for (const double s : stations) {
        if (s <= cuts.back() + 100 || s > cuts.back() + in.stock + .5) continue;
        at = s;
        if (end - s >= 600) spare = s;  // not a scrap at the end
      }
      if (spare > 0) at = spare;
      if (at < 0) {
        ++longGap;
        break;
      }
      cuts.push_back(at);
    }
    cuts.push_back(end);
    const double z = plane.z(eave.start.X(), eave.start.Y()) + in.rafterDepth / f.cosT;
    const auto at = [&](double s) {  // on the board's top, its middle: outside the eave's line
      const double u = eave.u1 - s, t = eave.t - choice.thickness / 2;
      return gp_Pnt(f.x(u, t), f.y(u, t), z);
    };
    for (std::size_t i = 0; i + 1 < cuts.size(); ++i) {
      RoofTimber b;
      b.role = "fascia";
      b.key = in.prefix + "/fascia/" + std::to_string(eave.plane) + "/" + std::to_string(e) + (cuts.size() > 2 ? "/" + std::to_string(i) : std::string());
      b.from = at(cuts[i]);
      b.to = at(cuts[i + 1]);
      b.section.width = choice.thickness;
      b.section.depth = choice.depth;
      if (i > 0) b.attributes["joint_on"] = "垂木・登り梁の芯";
      if (!choice.material.empty()) b.attributes["part_material"] = choice.material;
      if (!choice.fixing.empty()) b.attributes["part_fixing"] = choice.fixing;
      if (!choice.finish.empty()) b.attributes["part_finish"] = choice.finish;  // lane roofmat1
      out.parts.push_back(std::move(b));
      ++pieces;
    }
    total += end - begin;
    widest = std::max(widest, gap);
    // The 垂木 behind it are cut plumb at the eave's line (they end square to their fall otherwise and only touch the
    // board at their top): run on by what the cut takes away.
    for (const auto& a : held[e]) {
      RoofTimber& r = timbers[a.index];
      if (r.role != "rafter" || !r.cuts.empty()) continue;
      const double on = r.section.depth * f.sinT;
      gp_Pnt& low = f.t(r.from.X(), r.from.Y()) <= f.t(r.to.X(), r.to.Y()) ? r.from : r.to;
      low.Translate(gp_Vec(-f.gx * on, -f.gy * on, -f.s * on));
      r.cuts.push_back(plumbCut(r, f, eave.t));
      r.attributes["plumb_end"] = "fascia";
      r.changed = true;
    }
    row["status"] = "made";
    row["pieces"] = cuts.size() - 1;
    row["widest_gap"] = std::round(gap);
    list.push_back(row);
  }
  // A 隅木 at the corner of two boards ends square to itself: its two edges would stand in the boards. Cut back to them.
  int hips = 0;
  for (std::size_t a = 0; a < eaves.size(); ++a)
    for (std::size_t b = 0; b < eaves.size(); ++b) {
      if (a == b || !made[a] || !made[b] || eaves[a].end.Distance(eaves[b].start) >= 2 || turnAt(a, b) <= 1e-3) continue;
      const gp_Pnt& corner = eaves[a].end;
      for (auto& r : timbers) {
        if (r.role != "hip_rafter") continue;
        const bool lowFirst = r.from.Z() <= r.to.Z();
        const gp_Pnt &low = lowFirst ? r.from : r.to, &high = lowFirst ? r.to : r.from;
        Fall f(RoofFitPlane{});
        const double run = std::hypot(high.X() - low.X(), high.Y() - low.Y());
        if (run < 1) continue;
        f.gx = (high.X() - low.X()) / run, f.gy = (high.Y() - low.Y()) / run;
        const double tc = f.t(corner.X(), corner.Y());
        if (std::abs(f.u(corner.X(), corner.Y()) - f.u(low.X(), low.Y())) > 2 || std::abs(f.t(low.X(), low.Y()) - tc) > r.section.depth + 5) continue;
        // how far in from the corner the timber's half width reaches the nearer eave's line
        double back = 0;
        for (const std::size_t e : {a, b}) {
          const gp_Vec along(eaves[e].start, eaves[e].end);
          const double cosA = std::abs(along.X() * f.gx + along.Y() * f.gy) / along.Magnitude(), sinA = std::sqrt(std::max(0.0, 1 - cosA * cosA));
          if (sinA > .05) back = std::max(back, r.section.width / 2 * cosA / sinA);
        }
        r.cuts.push_back(plumbCut(r, f, tc + back));
        r.attributes["plumb_end"] = "fascia";
        r.changed = true;
        ++hips;
      }
    }
  out.note["fascia"] = {{"status", pieces ? "made" : "not_made"}, {"thickness", choice.thickness}, {"depth", choice.depth},
                        {"pieces", pieces}, {"length_mm", std::round(total)}, {"eaves", list}, {"widest_gap", std::round(widest)},
                        {"hips_cut", hips}, {"material", choice.material}, {"fixing", choice.fixing},
                        {"basis", "公共建築木造工事標準仕様書 令和7年版 10.4.1(1)：寸法は特記、継手位置は垂木心"}, {"strength", "not_evaluated"}};
  if (pieces)
    out.warnings.push_back("要確認：屋根「" + fit.name + "」の軒先に鼻隠し " + mm(choice.thickness) + "×" + mm(choice.depth) + "、" +
                           std::to_string(pieces) + " 本を作りました（上端は垂木・登り梁の上端、鉛直。継手は垂木・登り梁の芯。" +
                           (in.nobori ? "" : "垂木の先は鉛直に切りました。") + "受ける材の間は最大 " + mm(widest) + " mm）。" +
                           (choice.material.empty() || choice.fixing.empty() ? "材料・釘で未入力の物があります（標準仕様書では特記）。" : "") +
                           "出隅は片方を通して突き付けました。水上の端とけらばの破風は作っていません。留め付け・雨樋の重さは未評価です。");
  if (bare)
    out.warnings.push_back("屋根「" + fit.name + "」の軒先 " + std::to_string(bare) +
                           " か所は、垂木・登り梁・腕木が軒先まで来ていないので、鼻隠しを作っていません。登り梁の屋根では、小屋組の設定の「桁との仕口」"
                           "（noboribari.eave_joint）を乗せ掛け・渡り腮・腕木（arms）にし、軒への持ち出しを屋根の軒先までにします。");
  if (odd) out.warnings.push_back("要確認：直角でない角が " + std::to_string(odd) + " か所あり、鼻隠しの角の納まりは作っていません。");
  if (longGap) out.warnings.push_back("要確認：鼻隠しの継手を置ける垂木・登り梁が無く、定尺より長い材が " + std::to_string(longGap) + " 本あります。");
}

// ---- けらばの腕木 ----
std::optional<ConvexSolid> solidOf(const RoofTimber& p) {
  const auto up = geom::memberUp(gp_Dir(gp_Vec(p.from, p.to)));
  if (!up.ok()) return std::nullopt;
  const auto made = geom::makeMember(p.from, p.to, *up, p.roll, p.section, geom::SectionAnchor{0, p.anchorUp});
  return made.ok() ? convexSolid(*made) : std::nullopt;
}

void vergeArms(const RoofFit& fit, const RoofPartsIn& in, std::vector<RoofTimber>& timbers, RoofPartsOut& out) {
  const auto& choice = *in.choice.vergeArms;
  if (!in.nobori) {
    out.note["verge_arms"] = {{"status", "not_needed"}, {"reason", "和小屋のけらばは、棟木・母屋がけらばまで出て受けます（出し母屋）"}};
    return;
  }
  const geom::Section& section = in.armSection;
  json list = json::array();
  int count = 0, skipped = 0, deepest = 0;
  double longest = 0, least = 1e300, residual = 1e300;
  std::map<std::string, std::optional<ConvexSolid>> solids;  // of the other timbers, by key
  static const std::set<std::string> others = {"eave_arm", "blocking", "ridge", "purlin", "eave_beam", "roof_post", "stud",
                                               "hip_rafter", "valley_rafter", "column", "through_column"};
  for (std::size_t k = 0; k < fit.planes.size(); ++k) {
    const auto& plane = fit.planes[k];
    const Fall f(plane);
    if (f.s < 1e-6) continue;
    double u0 = 1e300, u1 = -1e300, w0 = 1e300, w1 = -1e300;
    for (const auto& face : plane.faces)
      for (const auto& loop : face)
        for (const auto& q : loop) u0 = std::min(u0, f.u(q.x, q.y)), u1 = std::max(u1, f.u(q.x, q.y));
    for (const auto& q : fit.outline) w0 = std::min(w0, f.u(q.x, q.y)), w1 = std::max(w1, f.u(q.x, q.y));
    const auto beams = alongFall(timbers, plane, {"sloped_beam"}, 0);
    for (const int side : {0, 1}) {
      const double edge = side == 0 ? u0 : u1, wall = side == 0 ? w0 : w1, in_ = side == 0 ? 1 : -1;  // in_: into the house
      const double reach = (wall - edge) * in_;
      if (reach < 100) continue;
      // the edge runs along the fall (a 寄棟 has no けらば)
      double sloping = 0;
      for (const auto& [t0, t1] : plane.clip(f.x(edge + in_ * 2, 0), f.y(edge + in_ * 2, 0), f.gx, f.gy)) sloping += t1 - t0;
      if (sloping < 300) continue;
      json row = {{"plane", k}, {"side", side == 0 ? "start" : "end"}, {"projection", std::round(reach)}};
      const auto refuse = [&](const std::string& reason) {
        row["status"] = "not_made";
        row["reason"] = reason;
        out.warnings.push_back("屋根「" + fit.name + "」のけらば（出 " + mm(reach) + " mm）の腕木は作っていません：" + reason + "。けらばを受ける材がありません（要確認）。");
        list.push_back(row);
      };
      std::vector<Along> gable, inner;
      for (const auto& b : beams) {
        const double from = (b.u - wall) * in_;
        if (std::abs(from) < 1) gable.push_back(b);
        else if (from > 1) inner.push_back(b);
      }
      if (gable.empty()) {
        refuse("妻の壁の上に、腕木を載せる登り梁がありません（大入れ蟻掛けの時や、妻の壁が通り芯に無い時）");
        continue;
      }
      std::sort(inner.begin(), inner.end(), [&](const Along& a, const Along& b) { return (a.u - b.u) * in_ < 0; });
      std::optional<double> to;  // the 登り梁 its inner end is fastened to
      for (const auto& b : inner)
        if (!to && (b.u - wall) * in_ >= std::max(100.0, choice.back.value_or(0) - .5)) to = b.u;
      if (!to) {
        refuse(choice.back ? "引き込み " + mm(*choice.back) + " mm より内側に、奥の端を留める登り梁がありません" : std::string("内側に、奥の端を留める登り梁がありません"));
        continue;
      }
      std::vector<Along> crossed = gable, ends;
      for (const auto& b : inner) {
        if (std::abs(b.u - *to) < 1) ends.push_back(b);
        else if ((*to - b.u) * in_ > 1) crossed.push_back(b);
      }
      double beamDepth = 1e300;
      for (const auto& b : crossed) beamDepth = std::min(beamDepth, timbers[b.index].section.depth);
      need(section.depth < beamDepth - 1, "けらばの腕木（" + mm(section.width) + "×" + mm(section.depth) + "）が、載せる登り梁（せい " + mm(beamDepth) +
                                              "）と同じか深く、上を欠いて納められません。腕木を浅くするか、登り梁のせいを大きくします（roof_parts.verge_arms.section）");
      const double halfPlan = section.width / 2 * f.cosT, foot = section.depth * f.sinT;
      const double inEnd = *to - in_ * timbers[ends.front().index].section.width / 2;
      int here = 0;
      for (const auto& g : gable)
        for (const auto& e : ends) {
          double lo = std::max(g.low, e.low), hi = std::min(g.high, e.high);
          double best = 0, a0 = lo, a1 = hi;  // and on the roof at its edge
          for (const auto& [t0, t1] : plane.clip(f.x(edge + in_ * 2, 0), f.y(edge + in_ * 2, 0), f.gx, f.gy))
            if (std::min(hi, t1) - std::max(lo, t0) > best) best = std::min(hi, t1) - std::max(lo, t0), a0 = std::max(lo, t0), a1 = std::min(hi, t1);
          const double c0 = a0 + halfPlan, c1 = a1 - halfPlan - foot;
          if (best <= 0 || c1 < c0) continue;
          const double run = (c1 - c0) / f.cosT;
          const int parts = std::max(1, static_cast<int>(std::ceil(run / choice.spacing - 1e-6)));
          double last = -1e300;
          for (int i = 0; i <= parts; ++i) {
            const double wanted = c0 + (c1 - c0) * i / parts;
            RoofTimber arm;
            arm.role = "verge_arm";
            arm.section = section;
            const auto place = [&](double t) {
              const double z = plane.z(f.x(0, t), f.y(0, t));
              arm.from = gp_Pnt(f.x(edge, t), f.y(edge, t), z);
              arm.to = gp_Pnt(f.x(inEnd, t), f.y(inEnd, t), z);
            };
            place(wanted);
            // its top on the roof's underside: turned about its axis with the slope
            for (const double turn : {std::atan(f.s), -std::atan(f.s)}) {
              const auto frame = geom::memberFrame(arm.from, arm.to, gp_Dir(0, 0, 1), turn);
              if (frame.ok() && gp_Vec(frame->YDirection()).Dot(gp_Vec(-f.gx * f.sinT, -f.gy * f.sinT, f.cosT)) > 1 - 1e-6) arm.roll = turn;
            }
            const auto clear = [&](double t) {
              if (t < c0 - .01 || t > c1 + .01 || (t - last) / f.cosT < section.width + 20) return false;
              place(t);
              for (const double part : {.01, .25, .5, .75, .99})
                if (!plane.covers(f.x(edge + (inEnd - edge) * part, t), f.y(edge + (inEnd - edge) * part, t))) return false;  // a トップライト
              const auto own = solidOf(arm);
              if (!own) return false;
              for (const auto& o : timbers) {
                if (!others.count(o.role)) continue;
                auto it = solids.find(o.key);
                if (it == solids.end()) it = solids.emplace(o.key, solidOf(o)).first;
                if (it->second && convexOverlap(*own, *it->second).volume > 1) return false;
              }
              return true;
            };
            std::optional<double> at;
            for (double off = 0; off <= choice.spacing * f.cosT / 3 && !at; off += 15)
              for (const double sign : {1.0, -1.0})
                if (!at && clear(wanted + sign * off)) at = wanted + sign * off;
            if (!at) {
              ++skipped;
              continue;
            }
            place(*at);
            last = *at;
            arm.key = in.prefix + "/verge_arm/" + std::to_string(k) + "/" + std::to_string(side) + "/" + std::to_string(here++);
            const double back = (*to - wall) * in_;
            arm.attributes = {{"overhang_mm", mm(reach)}, {"back_mm", mm(back)}, {"arm_of", timbers[g.index].key}, {"arm_to", timbers[e.index].key}};
            if (!choice.hardware.empty()) arm.attributes["arm_hardware"] = choice.hardware;
            // The 登り梁 under it let in from the top, as deep as the arm.
            for (const auto& c : crossed) {
              if (*at - halfPlan < c.low - 1 || *at + halfPlan > c.high + foot + 1) continue;
              RoofTimber& b = timbers[c.index];
              const double tFrom = f.t(b.from.X(), b.from.Y()), dir = f.t(b.to.X(), b.to.Y()) > tFrom ? 1 : -1;
              const double along = (*at - tFrom) * dir / f.cosT, top = b.section.depth / 2;
              b.cuts.push_back({{along - section.width / 2, top - section.depth}, {along + section.width / 2, top - section.depth},
                                {along + section.width / 2, top + 50}, {along - section.width / 2, top + 50}});
              b.attributes["verge_notch_mm"] = mm(section.depth);
              b.changed = true;
              residual = std::min(residual, b.section.depth - section.depth);
            }
            longest = std::max(longest, reach);
            least = std::min(least, back);
            ++count;
            out.parts.push_back(std::move(arm));
          }
        }
      row["status"] = here ? "made" : "not_made";
      row["arms"] = here;
      row["back"] = std::round((*to - wall) * in_);
      row["notched_beams"] = crossed.size();
      deepest = std::max(deepest, static_cast<int>(crossed.size()));
      list.push_back(row);
      if (!here) out.warnings.push_back("屋根「" + fit.name + "」のけらば（出 " + mm(reach) + " mm）に、腕木を置ける場所がありません（要確認）。");
    }
  }
  out.note["verge_arms"] = {{"status", count ? "made" : list.empty() ? "no_verge" : "not_made"}, {"arms", count}, {"left_out", skipped},
                            {"section", section.catalog}, {"spacing", choice.spacing}, {"verges", list}, {"hardware", choice.hardware},
                            {"beam_left_mm", count ? json(std::round(residual)) : json(nullptr)}, {"basis", "慣行（要確認）"}, {"strength", "not_evaluated"}};
  if (list.empty()) return;
  if (count)
    out.warnings.push_back("要確認：屋根「" + fit.name + "」のけらばに腕木 " + std::to_string(count) + " 本（" + mm(section.width) + "×" + mm(section.depth) +
                           "、流れに沿って @" + mm(choice.spacing) + " 以下、妻の壁芯から外へ最大 " + mm(longest) + "・内へ " + mm(least) +
                           " mm）を作りました。妻の登り梁の上を " + mm(section.depth) + " mm 欠いて載せ、奥の端は内側の登り梁の側面に突き付けます（慣行）。登り梁は欠いた所で " +
                           mm(residual) + " mm 残ります。欠いた登り梁・腕木の曲げとたわみ・吹き上げ・留め付けは未評価です。");
  if (count && least < 2 * longest - 1)
    out.warnings.push_back("要確認：けらばの腕木の引き込み（" + mm(least) + " mm）が、出（" + mm(longest) +
                           " mm）の 2 倍（慣行の目安。法の値ではない）より短い所があります。roof_parts.verge_arms.back で奥の登り梁まで伸ばせます。");
  if (skipped)
    out.warnings.push_back("要確認：けらばの腕木 " + std::to_string(skipped) +
                           " 本は、軒の腕木・転び止め・屋根の開口などとぶつかるので作っていません。そこのけらばの受け方を確かめます。");
}
}  // namespace

namespace {
// {sheathing, fascia, verge_arms} read into `out`; false (by_roof only): none on that roof.
void readParts(const json& o, const std::string& at, RoofPartsChoice& out) {
  const auto given = [&](const char* key) { return o.contains(key) && !o.at(key).is_null() && !(o.at(key).is_boolean() && !o.at(key).get<bool>()); };
  if (given("sheathing")) {
    const json& s = o.at("sheathing");
    const std::string where = at + ".sheathing";
    only(s, {"thickness", "material", "fixing", "finish"}, where);
    RoofPartsChoice::Sheathing c;
    if (s.contains("thickness") && !s.at("thickness").is_null()) c.thickness = number(s, "thickness", where, "野地板の厚さ", 3, 60);
    c.material = text(s, "material", where);
    c.fixing = text(s, "fixing", where);
    c.finish = text(s, "finish", where);
    out.sheathing = c;
  }
  if (given("fascia")) {
    const json& s = o.at("fascia");
    const std::string where = at + ".fascia";
    only(s, {"thickness", "depth", "material", "fixing", "finish"}, where);
    out.fascia = RoofPartsChoice::Fascia{number(s, "thickness", where, "鼻隠しの厚さ", 5, 100), number(s, "depth", where, "鼻隠しのせい", 40, 600),
                                         text(s, "material", where), text(s, "fixing", where), text(s, "finish", where)};
  }
  if (given("verge_arms")) {
    const json& s = o.at("verge_arms");
    const std::string where = at + ".verge_arms";
    only(s, {"section", "spacing", "back", "hardware"}, where);
    RoofPartsChoice::VergeArms c;
    c.section = text(s, "section", where);
    need(!c.section.empty(), where + ".section：けらばの腕木の断面を入れます（TIMBER-45x105 など。決まった値はありません）");
    c.spacing = number(s, "spacing", where, "けらばの腕木の間隔", 150, 2000);
    if (s.contains("back") && !s.at("back").is_null()) c.back = number(s, "back", where, "けらばの腕木の引き込み", 100, 6000);
    c.hardware = text(s, "hardware", where);
    out.vergeArms = c;
  }
}
}  // namespace

RoofPartsChoice roofPartsChoice(const json& inputs) {
  RoofPartsChoice out;
  if (!inputs.is_object() || !inputs.contains("roof_parts") || inputs.at("roof_parts").is_null()) return out;
  const json& o = inputs.at("roof_parts");
  only(o, {"sheathing", "fascia", "verge_arms", "by_roof"}, "roof_parts");
  readParts(o, "roof_parts", out);
  if (o.contains("by_roof") && !o.at("by_roof").is_null()) {  // lane roofmat1
    const json& each = o.at("by_roof");
    need(each.is_object(), "roof_parts.by_roof must be {roof id: {sheathing, fascia, verge_arms}}");
    for (const auto& [roof, parts] : each.items()) {
      const std::string where = "roof_parts.by_roof." + roof;
      only(parts, {"sheathing", "fascia", "verge_arms"}, where);
      RoofPartsChoice c;
      c.roof = roof;
      c.sheathing = out.sheathing, c.fascia = out.fascia, c.vergeArms = out.vergeArms;
      if (parts.contains("sheathing")) c.sheathing.reset();
      if (parts.contains("fascia")) c.fascia.reset();
      if (parts.contains("verge_arms")) c.vergeArms.reset();
      readParts(parts, where, c);
      out.own.push_back(std::move(c));
    }
  }
  return out;
}

RoofPartsOut roofPartsOver(const RoofFit& fit, const RoofPartsIn& given, std::vector<RoofTimber>& timbers) {
  RoofPartsIn in = given;  // lane roofmat1: with this roof's own parts
  in.choice = given.choice.of(fit.id);
  if (in.choice.vergeArms && (!given.choice.vergeArms || given.choice.vergeArms->section != in.choice.vergeArms->section)) {
    in.armSection = construction::section(in.choice.vergeArms->section);
    need(in.armSection.kind == geom::Section::Kind::Rectangle, "roof_parts.verge_arms.section must be a TIMBER section");
  }
  RoofPartsOut out;
  out.note = {{"roof", fit.id}, {"roof_name", fit.name}, {"framing", in.nobori ? "noboribari" : "wagoya"}};
  if (in.choice.vergeArms) vergeArms(fit, in, timbers, out);
  if (in.choice.fascia) fascias(fit, in, timbers, out);
  if (in.choice.sheathing) boards(fit, in, timbers, out);
  return out;
}

namespace {
std::string given(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string orOpen(const std::string& s) { return s.empty() ? std::string("未入力") : s; }
std::vector<gp_Pnt> cornersOf(const TopoDS_Shape& shape) {
  std::vector<gp_Pnt> out;
  for (TopExp_Explorer e(shape, TopAbs_VERTEX); e.More(); e.Next()) out.push_back(BRep_Tool::Pnt(TopoDS::Vertex(e.Current())));
  return out;
}
bool touching(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  BRepExtrema_DistShapeShape between(a, b);
  return between.IsDone() && between.Value() <= 1.0;
}
}  // namespace

std::string roofOfFramePart(const std::string& key) {
  const std::string before = "roof/fit/";
  if (key.rfind(before, 0) != 0) return {};
  return key.substr(before.size(), key.find('/', before.size()) - before.size());
}

// Lane panelfix2: do two texts name materials, and none the same? One that names none (塗装, a metal wrapped round) says nothing.
static bool otherMaterial(const std::string& a, const std::string& b) {
  static const std::vector<std::vector<const char*>> kinds = {{"すぎ", "スギ", "杉"}, {"ひのき", "ヒノキ", "桧", "檜"}, {"まつ", "マツ", "松"},
                                                              {"ひば", "ヒバ"}, {"つが", "ツガ"}, {"窯業", "セメント", "サイディング"}, {"合板"}};
  bool inA = false, inB = false, both = false;
  for (const auto& kind : kinds) {
    const auto named = [&](const std::string& s) { return std::any_of(kind.begin(), kind.end(), [&](const char* w) { return s.find(w) != std::string::npos; }); };
    const bool x = named(a), y = named(b);
    inA |= x, inB |= y, both |= x && y;
  }
  return inA && inB && !both;
}

std::vector<RoofPartLine> roofPartLines(const doc::Document& document, const std::string& zone) {
  // per role, by what differs: the count and (野地板) the area
  struct Same {
    int count = 0;
    double area = 0;
    std::set<std::string> roofs;  // lane roofmat1
  };
  std::map<std::string, std::map<std::string, Same>> found;
  const auto outline = doc::projectOutline(document);
  const auto outside = outline.find("ext_fascia");  // lane roofmat1: 外部仕上表の「破風・鼻隠し」
  for (const doc::Object& o : document.objects()) {
    const std::string role = given(o, "kind");
    if ((role != "roof_sheathing" && role != "fascia" && role != "verge_arm") || given(o, "frame_key").empty()) continue;  // (shown or hidden: lane lowerfix2)
    if (!zone.empty() && (given(o, "roof_zone") == "lower") != (zone == "lower")) continue;
    std::string size;
    if (role == "roof_sheathing") {
      size = "厚 " + given(o, "thickness_mm");
    } else if (const auto part = frameMemberObject(document, o)) {
      const auto& m = std::get<doc::LinearMember>(part->recipe.base);
      size = mm(m.section.width) + "×" + mm(m.section.depth);
    } else {
      size = "寸法 未評価（編集した材）";
    }
    std::string words = size;
    if (role == "verge_arm")
      words += "、妻の壁芯から外へ " + given(o, "overhang_mm") + "／内へ " + given(o, "back_mm") + "、登り梁への留め付け " + orOpen(given(o, "arm_hardware"));
    else
      words += "、材料 " + orOpen(given(o, "part_material")) + "、釘 " + orOpen(given(o, "part_fixing"));
    // Lane roofmat1: the 仕上げ. The boards are hidden as a rule: theirs only when given (化粧野地板).
    if (const std::string finish = given(o, "part_finish"); !finish.empty()) words += "、仕上げ " + finish;
    else if (role == "fascia") {
      if (outside == outline.end() || outside->second.empty()) words += "、仕上げ 未入力";
      else if (otherMaterial(given(o, "part_material"), outside->second))  // lane panelfix2: 「すぎ」 with 「窯業系 破風板」 for its finish
        words += "、仕上げ 要確認（外部仕上表の「破風・鼻隠し」は「" + outside->second + "」で、材料が違う）";
      else words += "、仕上げ " + outside->second + "（外部仕上表）";
    }
    auto& at = found[role][words];
    ++at.count;
    at.roofs.insert(roofOfFramePart(given(o, "frame_key")));
    double area = 0;
    if (std::sscanf(given(o, "area_m2").c_str(), "%lf", &area) == 1) at.area += area;
  }
  std::vector<RoofPartLine> out;
  for (const auto& [role, name] : {std::pair<const char*, const char*>{"roof_sheathing", "野地板"}, {"fascia", "鼻隠し"}, {"verge_arm", "けらばの腕木"}}) {
    const auto it = found.find(role);
    if (it == found.end()) continue;
    RoofPartLine line{role, name, {}};
    // Lane roofmat1: roofs with values of their own are told apart by their names.
    std::set<std::string> all;
    for (const auto& [words, at] : it->second) all.insert(at.roofs.begin(), at.roofs.end());
    const bool named = materialWithPart(role) && it->second.size() > 1 && all.size() > 1;
    for (const auto& [words, at] : it->second) {
      char amount[48];
      if (std::string(role) == "roof_sheathing") std::snprintf(amount, sizeof amount, "（%d 面、勾配なりに %.1f m²）", at.count, at.area);
      else std::snprintf(amount, sizeof amount, "（%d 本）", at.count);
      std::string which;
      if (named)
        for (const auto& id : at.roofs)
          if (const auto* roof = document.find(id)) which += (which.empty() ? "" : "・") + doc::shownName(roof->name);
      line.words += (line.words.empty() ? "" : named ? "／" : "・") + (which.empty() ? std::string() : "［" + which + "］") + words + amount;
    }
    out.push_back(std::move(line));
  }
  return out;
}

std::vector<VergeArmRow> vergeArmRows(const doc::Document& document) {
  std::vector<VergeArmRow> out;
  struct Held {
    const doc::Object* object;
    std::string frame, key;
  };
  std::vector<Held> arms;
  std::map<std::pair<std::string, std::string>, const doc::Object*> beams;  // frame, key
  const auto frameOf = [&](const doc::Object& o) {
    std::string top = o.id;
    for (const doc::Object* p = &o; p; p = p->parent.empty() ? nullptr : document.find(p->parent)) {
      top = p->id;
      if (const auto* group = std::get_if<doc::GroupNode>(&p->recipe.base); group && !group->constructionFrame.empty()) break;
    }
    return top;
  };
  for (const doc::Object& o : document.objects()) {
    const std::string role = given(o, "kind"), key = given(o, "frame_key");
    if (o.shape.IsNull() || key.empty()) continue;
    if (role == "verge_arm") arms.push_back({&o, frameOf(o), key});
    else if (role == "sloped_beam") beams[{frameOf(o), key}] = &o;
  }
  std::set<const doc::Object*> carrying;
  for (const Held& arm : arms) {
    VergeArmRow row;
    row.frame = arm.frame;
    row.ids = {arm.object->id};
    const TopoDS_Shape shape = document.worldShape(*arm.object);
    const auto on = [&](const char* key) -> const doc::Object* {
      const auto it = beams.find({arm.frame, given(*arm.object, key)});
      if (it == beams.end() || !touching(shape, document.worldShape(*it->second))) return nullptr;
      row.ids.push_back(it->second->id);
      return it->second;
    };
    const doc::Object *under = on("arm_of"), *inner = on("arm_to");
    if (under) carrying.insert(under);
    // the beams between are let in for it too
    const auto corners = cornersOf(shape);
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300, z = 1e300;
    for (const gp_Pnt& p : corners) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y()), z = std::min(z, p.Z());
    double overhang = 0, back = 0;
    std::sscanf(given(*arm.object, "overhang_mm").c_str(), "%lf", &overhang);
    std::sscanf(given(*arm.object, "back_mm").c_str(), "%lf", &back);
    const bool enough = back >= 2 * overhang - 20;
    const std::string sizes = "妻の壁芯から外へ " + mm(overhang) + " mm、内へ " + mm(back) + " mm";
    row.status = !under || !inner ? "fail" : enough ? "pass" : "not_evaluated";
    row.reason = !under ? "verge_arm_without_beam" : !inner ? "verge_arm_loose_inside" : enough ? "verge_arm_held" : "verge_arm_short_back";
    row.message = !under   ? "けらばの腕木が、妻の壁の上の登り梁に載っていません（消したか動かした）"
                  : !inner ? "けらばの腕木の奥の端が、内側の登り梁に付いていません（妻の登り梁の上で回ります）"
                  : enough ? "けらばの腕木は妻の登り梁に載り、奥の端は内側の登り梁に付いています（" + sizes + "）。形の確かめで、欠いた登り梁・腕木の曲げ・たわみ・吹き上げ・留め付けの強さは未評価です"
                           : "けらばの腕木の引き込みが、出る長さの 2 倍（慣行の目安・要確認）より短いです（" + sizes + "）。断面と留め付けで確かめます";
    row.measured = {{"overhang", overhang}, {"back", back}, {"points", json::array({json::array({(x0 + x1) / 2, (y0 + y1) / 2, z})})}, {"unit", "mm"}};
    out.push_back(std::move(row));
  }
  // a 登り梁 let in with no arm left on it
  std::map<std::string, std::vector<const doc::Object*>> bare;
  for (const auto& [at, beam] : beams) {
    if (given(*beam, "verge_notch_mm").empty() || carrying.count(beam)) continue;
    const TopoDS_Shape shape = document.worldShape(*beam);
    if (std::none_of(arms.begin(), arms.end(), [&](const Held& arm) { return arm.frame == at.first && touching(shape, document.worldShape(*arm.object)); }))
      bare[at.first].push_back(beam);
  }
  for (const auto& [frame, list] : bare) {
    VergeArmRow row;
    row.frame = frame;
    for (const auto* b : list) row.ids.push_back(b->id);
    row.status = "fail";
    row.reason = "verge_arm_missing";
    row.message = "けらばの腕木のために上を欠いた登り梁 " + std::to_string(list.size()) + " 本に、腕木がありません（消したか動かした）。けらばが受けられません";
    row.measured = {{"without", list.size()}};
    out.push_back(std::move(row));
  }
  return out;
}

// ---- 屋根が変わった (lane roofux1fix, docs/lanes/roofux1fix.md) ----
namespace {
Layers roofLayersOf(const doc::Document& document, const std::string& roof) {
  Layers out;
  if (const auto* o = document.find(roof))
    if (const auto usage = doc::Modeler::layerUsage(document, *o))
      for (const auto& layer : usage->layers) out.emplace_back(layer.name, layer.thickness);
  return out;
}
double tenth(double v) { return std::round(v * 10) / 10; }
// A roof's underside: per plane its loops, the points [x, y, over the bearing height].
json shapeOf(const RoofFit& fit) {
  json planes = json::array();
  for (const auto& plane : fit.planes) {
    json loops = json::array();
    for (const auto& face : plane.faces)
      for (const auto& loop : face) {
        json points = json::array();
        for (const auto& p : loop) points.push_back({tenth(p.x), tenth(p.y), tenth(plane.z(p.x, p.y) - fit.bearing)});
        loops.push_back(points);
      }
    planes.push_back(loops);
  }
  return planes;
}
json boardsOf(const Layers& layers, const RoofPartsChoice::Sheathing& choice, bool nobori) {
  const std::size_t at = boardLayer(layers);
  const double thickness = choice.thickness ? *choice.thickness : at < layers.size() ? layers[at].second : 0;
  return {{"thickness", tenth(thickness)}, {"under", tenth(layersUnder(layers, at, nobori, nullptr))}};
}
using Points = std::vector<std::vector<gp_Pnt>>;  // a plane's loops
// Every corner of `a` on the edges of `b`, within 1 mm (an edge read in two parts is the same edge).
bool cornersOn(const Points& a, const Points& b) {
  for (const auto& loop : a)
    for (const gp_Pnt& p : loop) {
      bool on = false;
      for (const auto& other : b)
        for (std::size_t i = 0; i < other.size() && !on; ++i) {
          const gp_Pnt &q = other[i], &r = other[(i + 1) % other.size()];
          const gp_Vec along(q, r);
          const double d2 = along.SquareMagnitude(), t = d2 > 0 ? std::clamp(gp_Vec(q, p).Dot(along) / d2, 0.0, 1.0) : 0;
          on = p.Distance(q.Translated(along * t)) <= 1.0;
        }
      if (!on) return false;
    }
  return true;
}
std::vector<Points> planesOf(const json& shape) {
  std::vector<Points> out;
  for (const auto& loops : shape) {
    Points plane;
    for (const auto& loop : loops) {
      std::vector<gp_Pnt> points;
      for (const auto& p : loop) points.emplace_back(p.at(0).get<double>(), p.at(1).get<double>(), p.at(2).get<double>());
      if (!points.empty()) plane.push_back(std::move(points));
    }
    out.push_back(std::move(plane));
  }
  return out;
}
bool sameShape(const json& then, const json& now) {
  const auto a = planesOf(then), b = planesOf(now);
  if (a.size() != b.size()) return false;
  std::vector<char> used(b.size(), 0);
  for (const auto& plane : a) {
    bool found = false;
    for (std::size_t i = 0; i < b.size() && !found; ++i)
      if (!used[i] && plane.size() == b[i].size() && cornersOn(plane, b[i]) && cornersOn(b[i], plane)) used[i] = 1, found = true;
    if (!found) return false;
  }
  return true;
}
json written(const gp_Trsf& t) {
  json out = json::array();
  for (int r = 1; r <= 3; ++r)
    for (int c = 1; c <= 4; ++c) out.push_back(t.Value(r, c));
  return out;
}
gp_Trsf readTrsf(const json& v) {
  std::array<double, 12> a{};
  for (std::size_t i = 0; i < 12; ++i) a[i] = v.at(i).get<double>();
  gp_Trsf t;
  t.SetValues(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11]);
  return t;
}
}  // namespace

json roofsFollowed(const doc::Document& document, const std::vector<RoofFollowed>& roofs, const RoofPartsChoice& choice, const gp_Trsf& gridInRoot) {
  json list = json::array();
  for (const auto& r : roofs) {
    json row = {{"id", r.fit->id}, {"level", r.level}, {"over", tenth(r.fit->bearing - r.elevation)}, {"planes", shapeOf(*r.fit)}, {"nobori", r.nobori}};
    if (const auto& own = choice.of(r.fit->id); own.sheathing) row["boards"] = boardsOf(roofLayersOf(document, r.fit->id), *own.sheathing, r.nobori);
    list.push_back(std::move(row));
  }
  return {{"grid_in_frame", written(gridInRoot)}, {"roofs", list}};
}

std::vector<FrameOffRoof> framesOffTheirRoofs(const doc::Document& document) {
  return document.keptButDevices<std::vector<FrameOffRoof>>("roofux1fix:frames_off_their_roofs", [&] {
    std::vector<FrameOffRoof> out;
    for (const doc::Object& o : document.objects()) {
      const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base);
      if (!group || group->constructionFrame.find("\"roofs_followed\"") == std::string::npos) continue;
      try {
        const json manifest = json::parse(group->constructionFrame);
        const json &kept = manifest.at("roofs_followed"), &inputs = manifest.at("inputs");
        // The house moved, turned or raised as a whole is the same: read from its grid, or (a grid of its own, left there) from its group.
        std::vector<gp_Trsf> places;
        if (const auto* grid = document.find(manifest.value("grid", std::string()))) places.push_back(document.worldTransform(*grid));
        places.push_back(document.worldTransform(o) * readTrsf(kept.at("grid_in_frame")));
        std::vector<std::vector<RoofFit>> now;
        for (const auto& at : places) now.push_back(roofsToFit(document, at.Inverted()));
        const RoofPartsChoice choice = roofPartsChoice(inputs);
        FrameOffRoof row{o.id, doc::shownName(o.name), {}, {}, {}};
        for (const auto& was : kept.at("roofs")) {
          const std::string id = was.at("id").get<std::string>();
          std::string name = "屋根", why;
          if (const auto* roof = document.find(id)) name = doc::shownName(roof->name);
          bool found = false, same = false, level = true;
          for (const auto& fits : now)
            for (const auto& fit : fits)
              if (fit.id == id) {
                found = true;
                same |= sameShape(was.at("planes"), shapeOf(fit));
                const std::string key = manifest.at("levels").value(was.at("level").get<std::string>(), std::string());
                for (const auto& l : document.settings().levels)
                  if (l.id == key) level = std::abs(fit.bearing - l.elevation - was.at("over").get<double>()) <= 1.0;
              }
          if (!document.find(id)) why = "消した";
          else if (!found) why = "手で形を変えたか傾けたので読めない";
          else if (!same) why = "形";
          if (found && !level) why += std::string(why.empty() ? "" : "・") + "高さ";
          const RoofPartsChoice& own = choice.of(id);
          if (found && own.sheathing && was.contains("boards") &&
              boardsOf(roofLayersOf(document, id), *own.sheathing, was.value("nobori", false)) != was.at("boards"))
            why += std::string(why.empty() ? "" : "・") + "野地板の厚さか下の層";
          if (why.empty()) continue;
          row.roofs.push_back(id);
          row.changed.push_back("「" + name + "」（" + why + "）");
        }
        if (row.roofs.empty()) continue;
        std::string names;
        for (const auto& c : row.changed) names += (names.empty() ? "" : "、") + c;
        row.text = "屋根が変わりました。架構を作り直します。変わった屋根：" + names + "。小屋組" +
                   (choice.sheathing ? "・野地板" : "") + (choice.fascia ? "・鼻隠し" : "") + (choice.vergeArms ? "・けらばの腕木" : "") +
                   "とその数量は、前の屋根の物のままです。";
        out.push_back(std::move(row));
      } catch (const std::exception&) {  // a record that cannot be read says nothing
      }
    }
    return out;
  });
}

}  // namespace sbr::construction
