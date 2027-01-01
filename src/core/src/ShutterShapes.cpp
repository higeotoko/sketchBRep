// Lane sashshape3 (docs/lanes/sashshape3.md). See ShutterShapes.h.
#include "ShutterShapes.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <tuple>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>

namespace sbr::draw {
namespace {
using Loop = std::vector<gp_Pnt2d>;
constexpr double kPi = 3.14159265358979323846;
constexpr double kPlate = 2.0, kSlatPlate = 1.5;

Loop box(double a0, double a1, double b0, double b1) { return {{a0, b0}, {a1, b0}, {a1, b1}, {a0, b1}}; }
Loop circle(double a, double b, double r) {
  constexpr int kSides = 24;
  Loop out;
  for (int k = 0; k < kSides; ++k) out.push_back({a + r * std::cos(2 * kPi * k / kSides), b + r * std::sin(2 * kPi * k / kSides)});
  return out;
}
double areaOf(const Loop& l) {
  double a = 0;
  for (std::size_t i = 0; i < l.size(); ++i) a += l[i].X() * l[(i + 1) % l.size()].Y() - l[(i + 1) % l.size()].X() * l[i].Y();
  return a / 2;
}

struct Make {
  const ShutterAsk& ask;
  Shutter out;
  void across(ShutterRole role, Loop outline, double x0, double x1, std::vector<Loop> holes = {}) {
    if (x1 - x0 > 0.5 && std::abs(areaOf(outline)) > 0.5) out.parts.push_back({role, true, std::move(outline), std::move(holes), x0, x1});
  }
  void upright(ShutterRole role, const Loop& outline, double z0, double z1) {
    if (z1 - z0 < 0.5) return;
    out.parts.push_back({role, false, outline, {}, z0, z1});
    Loop other;  // the other jamb's
    for (auto p = outline.rbegin(); p != outline.rend(); ++p) other.push_back({ask.w - p->X(), p->Y()});
    out.parts.push_back({role, false, std::move(other), {}, z0, z1});
  }
  // The guide rail: a channel open to the opening, its lips at both faces of the curtain. `x0`: its back; `x1`: its mouth.
  void rail(double x0, double x1, double deep, double mouth, double top) {
    if (ask.plain) return upright(ShutterRole::Rail, box(x0, x1, 0, deep), 0, top);
    const double c = out.curtain, lip = 8.0;
    upright(ShutterRole::Rail, {{x0, 0}, {x1, 0}, {x1, c - mouth}, {x1 - lip, c - mouth}, {x1 - lip, c - mouth - kPlate}, {x1 - kPlate, c - mouth - kPlate}, {x1 - kPlate, kPlate}, {x0 + kPlate, kPlate},
                                {x0 + kPlate, deep - kPlate}, {x1 - kPlate, deep - kPlate}, {x1 - kPlate, c + mouth + kPlate}, {x1 - lip, c + mouth + kPlate}, {x1 - lip, c + mouth}, {x1, c + mouth}, {x1, deep}, {x0, deep}}, 0, top);
  }
  // The case from `z` up, open below where the curtain goes through; its two end plates.
  void boxed(double x0, double x1, double z, double half) {
    const double high = out.caseHigh, deep = out.caseDeep, c = out.curtain, t = kPlate;
    if (ask.plain || c + half > deep - 2 * t) return across(ShutterRole::Case, box(0, deep, z, z + high), x0, x1);
    for (const double x : {x0, x1 - 3.0}) across(ShutterRole::Case, box(0, deep, z, z + high), x, x + 3.0);
    across(ShutterRole::Case, {{c + half, z}, {deep, z}, {deep, z + high}, {0, z + high}, {0, z}, {c - half, z}, {c - half, z + t}, {t, z + t}, {t, z + high - t}, {deep - t, z + high - t}, {deep - t, z + t}, {c + half, z + t}},
           x0 + 3.0, x1 - 3.0);
  }
  // Slats from z0 up to z1, `pitch` high: each bowed, its upper edge hooked behind the lower edge of the next.
  void slats(double z0, double z1, double pitch, double bow, double x0, double x1) {
    const double c = out.curtain;
    const int n = static_cast<int>((z1 - z0) / pitch);
    for (int k = 0; k < n; ++k) {
      const double z = z0 + k * pitch;
      Loop front{{c + bow, z}, {c - bow * 0.8, z + pitch * 0.08}, {c - bow, z + pitch * 0.27}, {c - bow, z + pitch * 0.73}, {c - bow * 0.8, z + pitch * 0.92}, {c + bow * 0.5, z + pitch}};
      Loop all = front;
      for (auto p = front.rbegin(); p != front.rend(); ++p) all.push_back({p->X() + kSlatPlate, p->Y()});
      std::reverse(all.begin(), all.end());
      across(ShutterRole::Curtain, std::move(all), x0, x1);
    }
    if (z1 - z0 - n * pitch > 3.0) across(ShutterRole::Curtain, box(c - kSlatPlate / 2, c + kSlatPlate / 2, z0 + n * pitch + 0.5, z1), x0, x1);
  }
  // The shaft, and the curtain on it `r` from its middle.
  void wound(double shaft, double r, double x0, double x1) {
    across(ShutterRole::Shaft, circle(out.coilD, out.coilZ, shaft), x0 + 3.0, x1 - 3.0, {circle(out.coilD, out.coilZ, shaft - 3.0)});
    if (r > shaft + 2.0) across(ShutterRole::Curtain, circle(out.coilD, out.coilZ, r), x0 + 12.0, x1 - 12.0, {circle(out.coilD, out.coilZ, shaft + 0.5)});
  }

  void windows() {
    constexpr double kRail = 40.0, kShaft = 25.0, kTurn = 9.0;  // a turn of the curtain is that much thicker
    const double x0 = -ask.side - kRail, x1 = ask.w - x0, top = ask.h + ask.head;
    out.curtain = std::max(22.0, ask.nose + 12.0);
    const double full = std::sqrt(4 * kShaft * kShaft + 4 * ask.h * kTurn / kPi);
    out.caseHigh = ask.caseHigh > 0 ? ask.caseHigh : std::max(200.0, std::ceil((full + 30.0) / 10) * 10);
    out.caseDeep = ask.caseDeep > 0 ? ask.caseDeep : std::max(150.0, std::ceil((out.curtain + full + 15.0) / 10) * 10);
    boxed(x0, x1, top, 8.0);
    rail(x0, x0 + kRail, out.curtain + 16.0, 7.0, top);
    if (ask.plain) return;
    // Wound up: as much as the case given has room for.
    const double r = std::min({full, out.caseDeep - out.curtain - 8.0, out.caseHigh - 20.0}) / 2;
    if (r < kShaft + 4.0) return;
    out.coil = 2 * r, out.coilD = out.curtain + r, out.coilZ = top + out.caseHigh - 8.0 - r;
    wound(kShaft, r, x0, x1);
    across(ShutterRole::Bottom, box(out.curtain - 6.0, out.curtain + 6.0, top - 12.0, top + 24.0), x0 + 8.0, x1 - 8.0);
    across(ShutterRole::Curtain, box(out.curtain - kSlatPlate - 0.5, out.curtain - 0.5, top + 24.5, std::max(top + 25.0, out.coilZ)), x0 + 12.0, x1 - 12.0);
  }
  void garages() {
    constexpr double kShaft = 50.0, kTurn = 16.0, kAside = 70.0, kBar = 60.0;
    const double x0 = -kAside, x1 = ask.w + kAside, h = ask.h;
    out.curtain = 34.0;
    const double full = std::sqrt(4 * kShaft * kShaft + 4 * h * kTurn / kPi);
    out.caseHigh = ask.caseHigh > 0 ? ask.caseHigh : std::ceil((full + 50.0) / 10) * 10;
    out.caseDeep = ask.caseDeep > 0 ? ask.caseDeep : std::ceil((out.curtain + full + 25.0) / 10) * 10;
    boxed(x0, x1, h, 12.0);
    rail(x0, -2.0, 68.0, 11.0, h);
    if (ask.plain) {
      const int n = std::max(1, static_cast<int>(std::lround(h / 150.0)));
      for (int k = 0; k < n; ++k) across(ShutterRole::Curtain, box(out.curtain - 6.0, out.curtain + 6.0, h * k / n, h * (k + 1) / n), -1.5, ask.w + 1.5);
      return;
    }
    const double in0 = -50.0, in1 = ask.w + 50.0;
    across(ShutterRole::Bottom, box(out.curtain - 9.0, out.curtain + 9.0, 8.0, kBar), in0, in1, {box(out.curtain - 7.0, out.curtain + 7.0, 10.0, kBar - 2.0)});
    across(ShutterRole::Bottom, box(out.curtain - 6.0, out.curtain + 6.0, 0.0, 8.0), in0, in1);  // the rubber under it
    const double most = std::min({full, out.caseDeep - out.curtain - 6.0, out.caseHigh - 20.0}) / 2;
    if (most < kShaft + 8.0) return slats(kBar + 0.5, h, 75.0, 6.0, in0, in1);
    out.coil = 2 * most, out.coilD = out.curtain + most, out.coilZ = h + out.caseHigh - 10.0 - most;
    const double r = std::min(most, kShaft + kTurn), c = out.curtain, up = h + 4.0;
    slats(kBar + 0.5, up, 75.0, 6.0, in0, in1);
    wound(kShaft, r, x0, x1);
    const double a = out.coilD - r - 2.5;  // from the last slat up to the turn it leaves
    if (out.coilZ - up > 10.0) across(ShutterRole::Curtain, {{c - 0.75, up + 0.5}, {c + 0.75, up + 0.5}, {a + 1.5, out.coilZ}, {a, out.coilZ}}, in0, in1);
  }
  void overhead() {
    constexpr double kPanel = 40.0, kTurn = 300.0, kTrack = 50.0;
    out.curtain = 15.0 + kPanel / 2;
    const double h = ask.h, c = out.curtain, d0 = 15.0;
    for (int k = 0; k < 4; ++k) across(ShutterRole::Panel, box(d0, d0 + kPanel, h * k / 4 + (k ? 1.5 : 0.0), h * (k + 1) / 4), -1.0, ask.w + 1.0);
    // The track at each side: up beside the panels, round over the head and back under the ceiling as far as the door is high.
    const double end = std::max(h, c + kTurn + 100.0);
    Loop outer{{c - kTrack / 2, 0}}, inner{{c + kTrack / 2, 0}};
    constexpr int kSteps = 8;
    for (int s = 0; s <= kSteps; ++s) {
      const double a = kPi - kPi / 2 * s / kSteps;
      outer.push_back({c + kTurn + (kTurn + kTrack / 2) * std::cos(a), h + (kTurn + kTrack / 2) * std::sin(a)});
      inner.push_back({c + kTurn + (kTurn - kTrack / 2) * std::cos(a), h + (kTurn - kTrack / 2) * std::sin(a)});
    }
    outer.push_back({end, h + kTurn + kTrack / 2}), inner.push_back({end, h + kTurn - kTrack / 2});
    outer.insert(outer.end(), inner.rbegin(), inner.rend());
    std::reverse(outer.begin(), outer.end());
    across(ShutterRole::Rail, outer, -45.0, -3.0), across(ShutterRole::Rail, outer, ask.w + 3.0, ask.w + 45.0);
    if (ask.plain) return;
    // The shaft over the tracks with its springs.
    out.coilD = 70.0, out.coilZ = h + kTurn + kTrack + 50.0;
    across(ShutterRole::Shaft, circle(out.coilD, out.coilZ, 13.0), -45.0, ask.w + 45.0);
    if (ask.w > 1000.0)
      for (const double x : {ask.w / 2 - 430.0, ask.w / 2 + 30.0}) across(ShutterRole::Spring, circle(out.coilD, out.coilZ, 32.0), x, x + 400.0, {circle(out.coilD, out.coilZ, 24.0)});
  }
};

TopoDS_Shape solidOf(const ShutterPart& p) {
  const auto at = [&](const gp_Pnt2d& q) { return p.across ? gp_Pnt(p.from, q.X(), q.Y()) : gp_Pnt(q.X(), q.Y(), p.from); };
  const auto wire = [&](const Loop& l) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const gp_Pnt2d& q : l) polygon.Add(at(q));
    polygon.Close();
    return polygon.IsDone() ? polygon.Wire() : TopoDS_Wire();
  };
  // (both outlines anticlockwise about the way they run)
  Loop outline = p.outline;
  if (areaOf(outline) < 0) std::reverse(outline.begin(), outline.end());
  const TopoDS_Wire outer = wire(outline);
  if (outer.IsNull()) return {};
  BRepBuilderAPI_MakeFace face(gp_Pln(at(outline.front()), p.across ? gp_Dir(1, 0, 0) : gp_Dir(0, 0, 1)), outer, true);
  for (Loop h : p.holes) {
    if (areaOf(h) > 0) std::reverse(h.begin(), h.end());
    if (const TopoDS_Wire w = wire(h); !w.IsNull()) face.Add(w);
  }
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism prism(face.Face(), p.across ? gp_Vec(p.to - p.from, 0, 0) : gp_Vec(0, 0, p.to - p.from));
  return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
}
}  // namespace

Shutter shutterOf(const ShutterAsk& ask) {
  Make m{ask, {}};
  if (!(ask.w > 200.0 && ask.h > 200.0)) return m.out;
  ask.window ? m.windows() : ask.overhead ? m.overhead() : m.garages();
  return m.out;
}

std::shared_ptr<const std::vector<std::pair<ShutterRole, TopoDS_Shape>>> shutterSolids(const ShutterAsk& a) {
  using Solids = std::vector<std::pair<ShutterRole, TopoDS_Shape>>;
  using Key = std::tuple<int, double, double, double, double, double, double, double>;
  static std::mutex lock;
  static std::map<Key, std::shared_ptr<const Solids>> made;
  const Key key{(a.window ? 1 : 0) + (a.overhead ? 2 : 0) + (a.plain ? 4 : 0), a.w, a.h, a.side, a.head, a.nose, a.caseHigh, a.caseDeep};
  const std::lock_guard<std::mutex> hold(lock);
  if (const auto it = made.find(key); it != made.end()) return it->second;
  auto solids = std::make_shared<Solids>();
  const Shutter s = shutterOf(a);
  for (const ShutterPart& p : s.parts)
    if (TopoDS_Shape shape = solidOf(p); !shape.IsNull()) solids->push_back({p.role, std::move(shape)});
  if (made.size() > 200) made.clear();
  return made.emplace(key, std::move(solids)).first->second;
}
}  // namespace sbr::draw
