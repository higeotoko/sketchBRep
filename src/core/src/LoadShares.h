// Lane structfig1 (docs/lanes/structurecalc.md 13): the one reading of which member takes a load, for the beams' check (BeamCheck.cpp) and the
// columns' axial force (PostAxial.cpp; the pull, the sills and the foundation take theirs from it).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <GeomAbs_SurfaceType.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/RoofTypes.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc::shares {

// ---- a roof's rafters: each place of the roof lies on a rafter that runs up the slope; what it crosses above and below holds it, by the lever rule.
struct RoofBar {
  int index = -1;                     // the caller's
  double px = 0, py = 0, ux = 1, uy = 0, length = 0;  // its axis in plan
  bool skew = false;                  // a 隅木・谷木: the rafters end there
  bool wall = false;                  // no member of the roof: the floor's beam under the wall the roof ends at (垂木掛け)
};
struct RoofPart {
  int index = -1;
  double at = 0;     // from the bar's start
  double share = 0;  // below 0: held down (an eaves' overhang lifts the next member up the slope)
};
inline RoofBar levelBar(int index, bool alongX, double line, double a, double b, bool wall = false) {
  return {index, alongX ? a : line, alongX ? line : a, alongX ? 1.0 : 0.0, alongX ? 0.0 : 1.0, b - a, false, wall};
}

// What a level member is to a roof: 1 it carries its rafters, 2 the roof ends at the wall over it, 0 neither.
inline int roofRole(const construction::RoofFit& roof, const std::string& kind, bool alongX, double line, double a, double b, double top) {
  const auto placeAt = [&](double k) {
    const double at = a + k * (b - a);
    return std::array<double, 2>{alongX ? at : line, alongX ? line : at};
  };
  if (kind == "purlin" || kind == "ridge" || kind == "eave_beam") {
    // Under the roof at its middle or a quarter of it, and not over the roof there (docs/467 §7: a 下屋 beside the upper storey's wall gave its top
    // cells to the upper storey's 桁 on that wall's line).
    if (top < roof.bearing - 250) return 0;
    for (const double k : {0.5, 0.25, 0.75}) {
      const auto [x, y] = placeAt(k);
      if (const int plane = roof.planeAt(x, y); plane >= 0 && top <= roof.planes[static_cast<std::size_t>(plane)].z(x, y) + 250) return 1;
    }
    return 0;
  }
  if (kind != "rim_beam" && kind != "floor_beam" && kind != "beam" && kind != "girder") return 0;
  for (const double k : {0.5, 0.25, 0.75})
    for (const double side : {-300.0, 300.0}) {
      const auto [x, y] = placeAt(k);
      const double dx = alongX ? 0 : side, dy = alongX ? side : 0;
      const int in = roof.planeAt(x + dx, y + dy);
      if (in < 0 || roof.planeAt(x - dx, y - dy) >= 0) continue;
      if (const double z = roof.planes[static_cast<std::size_t>(in)].z(x + dx, y + dy); top <= z + 250 && top >= z - 1500) return 2;
    }
  return 0;
}

inline bool inOutline(const construction::RoofFitLoop& loop, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].y > y) != (loop[j].y > y) && x < (loop[j].x - loop[i].x) * (y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x) in = !in;
  return in;
}

// The members that take what lies on the roof at (x, y); the shares add up to 1. None: no member at all.
inline std::vector<RoofPart> roofParts(const construction::RoofFit& roof, const std::vector<RoofBar>& bars, double x, double y) {
  constexpr double kNear = 65, kPast = 1000;  // mm past a member's end: a joint; a けらば that goes on past the 母屋
  constexpr double kLeast = 300;              // two level members nearer than this are no lever; a 隅木 nearer is one of this length
  const auto nearest = [&]() -> std::vector<RoofPart> {
    const RoofBar* best = nullptr;
    double least = 1e300, at = 0;
    for (const RoofBar& b : bars) {
      if (b.wall) continue;
      const double s = std::clamp((x - b.px) * b.ux + (y - b.py) * b.uy, 0.0, b.length), d = std::hypot(b.px + s * b.ux - x, b.py + s * b.uy - y);
      if (d < least - 0.01) least = d, best = &b, at = s;
    }
    if (!best) return {};
    return {{best->index, at, 1.0}};
  };
  const int plane = roof.planeAt(x, y);
  if (plane < 0) return nearest();
  const auto& p = roof.planes[static_cast<std::size_t>(plane)];
  const double slope = p.slope();
  if (slope < 1e-4) return nearest();
  const double gx = p.a / slope, gy = p.b / slope;  // up the slope
  struct Hit {
    const RoofBar* bar = nullptr;
    double t = 1e300, s = 0;
  };
  bool wallEnds = false;  // over the place is the line of such a wall, past its end: no 垂木掛け there, the rafters are on what is below
  const auto ray = [&](double way, double from, const RoofBar* but, double level = 0) {
    const double dx = way * gx, dy = way * gy;
    Hit best;
    for (const double past : {kNear, kPast}) {
      for (const RoofBar& b : bars) {
        const double across = dx * b.uy - dy * b.ux;
        if (&b == but || std::abs(across) < 0.1 || (b.wall && way < 0)) continue;
        const double ex = b.px - x, ey = b.py - y, t = (ex * b.uy - ey * b.ux) / across, s = (ex * dy - ey * dx) / across;
        if (t < from + (b.skew ? 0.0 : level) - 1e-6 || t >= best.t - 0.01 || s < -past || s > b.length + past) continue;
        if (b.wall && (s < -kNear || s > b.length + kNear)) {
          wallEnds = true;
          continue;
        }
        if (b.wall && roof.planeAt(x + dx * (t + 300), y + dy * (t + 300)) >= 0) continue;  // the roof goes on over it
        best = {&b, t, std::clamp(s, 0.0, b.length)};
      }
      if (best.bar) break;
    }
    if (best.bar && best.t - from > 400) {  // over the roof all the way, not across a gap to another wing
      int off = 0;
      for (const double k : {0.23, 0.51, 0.77}) {
        const double t = from + k * (best.t - from);
        off += roof.planeAt(x + dx * t, y + dy * t) < 0;
      }
      if (off > 1) return Hit{};
    }
    return best;
  };
  const Hit up = ray(1, 0, nullptr), down = ray(-1, 0, nullptr);
  if (up.bar && down.bar) {
    if (up.bar == down.bar || up.t + down.t < 1e-6) return {{up.bar->index, up.s, 1.0}};
    const double k = down.t / (up.t + down.t);
    return {{up.bar->index, up.s, k}, {down.bar->index, down.s, 1 - k}};
  }
  if (!up.bar && !down.bar) return nearest();
  const Hit& near = up.bar ? up : down;
  // Past the last member: a rafter that goes on over it, held down by the next one (not where it ends: at a 隅木, or at a wall whose beam is not read).
  if (near.bar->skew || near.bar->wall || (!up.bar && (wallEnds || inOutline(roof.outline, x, y)))) return {{near.bar->index, near.s, 1.0}};
  const Hit next = ray(up.bar ? 1 : -1, near.t + kNear, near.bar, kLeast - kNear);
  if (!next.bar) return {{near.bar->index, near.s, 1.0}};
  const double k = near.t / std::max(kLeast, next.t - near.t);
  return {{near.bar->index, near.s, 1 + k}, {next.bar->index, next.s, -k}};
}

// ---- a roof on 登り梁 (lane structverify3, BeamCheck.cpp's before): what lies at a place goes to the nearest of them, and past the last one as a
// cantilever over it: more than itself to that one, and the next one lifted by as much (share below 0). None: `bars` is empty.
struct SlopedBar {
  int index = -1;  // the caller's
  bool alongX = true;
  double line = 0, a = 0, b = 0;
};
inline std::vector<RoofPart> slopedParts(const std::vector<SlopedBar>& bars, double x, double y) {  // `bars` by their lines; `at` is along X or Y
  const auto gap = [&](const SlopedBar& r) { return std::max({0.0, r.a - (r.alongX ? x : y), (r.alongX ? x : y) - r.b}); };
  double least = 1e300;
  for (const SlopedBar& r : bars) least = std::min(least, gap(r));
  std::vector<const SlopedBar*> here;
  for (const SlopedBar& r : bars)
    if (gap(r) <= least + 300) here.push_back(&r);
  if (here.empty()) return {};
  const double across = here.front()->alongX ? y : x;
  const auto best = *std::min_element(here.begin(), here.end(), [&](const SlopedBar* p, const SlopedBar* q) { return std::abs(p->line - across) < std::abs(q->line - across) - 0.01; });
  const auto at = [&](const SlopedBar& r) { return r.alongX ? x : y; };
  if (here.size() > 1)
    for (const bool low : {true, false}) {
      const SlopedBar &end = low ? *here.front() : *here.back(), &next = low ? *here[1] : *here[here.size() - 2];
      const double past = low ? end.line - across : across - end.line, step = std::abs(next.line - end.line);
      if (past > 0 && step > 1) return {{end.index, at(end), 1 + past / step}, {next.index, at(next), -past / step}};
    }
  return {{best->index, at(*best), 1.0}};
}

// ---- The faces of a slab that look up, in plan (the straight edges: a curved edge by its ends).
inline void topFaces(const TopoDS_Shape& shape, std::vector<std::vector<construction::RoofFitLoop>>& out) {
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    gp_Dir normal = surface.Plane().Axis().Direction();
    if (!surface.Plane().Direct()) normal.Reverse();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    if (normal.Z() < 1 - 1e-6) continue;
    std::vector<construction::RoofFitLoop> loops;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      construction::RoofFitLoop loop;
      for (BRepTools_WireExplorer v(TopoDS::Wire(w.Current()), face); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(v.CurrentVertex());
        loop.push_back({p.X(), p.Y()});
      }
      if (loop.size() >= 3) loops.push_back(std::move(loop));
    }
    if (!loops.empty()) out.push_back(std::move(loops));
  }
}

// ---- what the person weighed for the earthquake (「建物の重さと地震力」のその他の荷重), N/m2 (or each): the same thing, not asked for twice.
inline std::optional<double> otherWeight(const Document& d, const char* part) {
  const auto all = nlohmann::json::parse(d.settings().seismicInputs, nullptr, false);
  if (!all.is_object() || !all.contains("others") || !all.at("others").is_object() || !all.at("others").contains(part)) return std::nullopt;
  const auto& one = all.at("others").at(part);
  if (!one.is_object() || !one.contains("value") || !one.at("value").is_number()) return std::nullopt;
  return one.at("value").get<double>();
}
// The 断熱材 of a wall, a roof ...: is there any (a roof's own type may have it).
inline bool insulated(const Object& o, const std::string& roofType) {
  if (!Modeler::insulationText(o).empty()) return true;
  if (const auto* type = roofType.empty() ? nullptr : construction::roofType(roofType))
    for (const auto& l : type->layers)
      if (l.name.find("断熱") != std::string::npos) return true;
  return false;
}
// N/m2 of it, where the person gave it.
inline double insulationN(const Document& d, const Object& o, const char* part, const std::string& roofType = {}) {
  return insulated(o, roofType) ? otherWeight(d, part).value_or(0) : 0;
}

// ---- a 出窓・庇: the level beam of the wall it hangs on, nearest to its middle's height, from a to b; `onSill`: near the ground, the 土台.
struct HangPlace {
  int index = -1;
  double a = 0, b = 0;
  bool onSill = false;
};
struct LevelBeam {
  int index;
  bool alongX;
  double line, a, b, top;
};
inline HangPlace hangPlace(const std::vector<LevelBeam>& beams, const std::array<double, 6>& box, double ground) {  // box: x0 y0 z0 x1 y1 z1
  const double zc = (box[2] + box[5]) / 2;
  HangPlace out;
  out.onSill = ground < 1e299 && zc < ground + 1500;
  double least = out.onSill ? std::max(0.0, zc - ground) : 1e300;
  for (const LevelBeam& r : beams) {
    const double across0 = r.alongX ? box[1] : box[0], across1 = r.alongX ? box[4] : box[3], from = std::max(r.a, r.alongX ? box[0] : box[1]), to = std::min(r.b, r.alongX ? box[3] : box[4]);
    if (r.line < across0 - 300 || r.line > across1 + 300 || to - from < 50) continue;
    const double off = std::abs(r.top - zc);
    if (off > 3000 || off >= least) continue;
    least = off, out = {r.index, from, to, false};
  }
  return out;
}

}  // namespace sbr::doc::shares
