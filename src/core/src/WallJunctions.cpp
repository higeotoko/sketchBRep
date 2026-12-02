#include "sbr/geom/WallJunctions.h"

#include <algorithm>
#include <cmath>

#include <gp_Vec.hxx>

namespace sbr::geom {
namespace {

struct Line {
  gp_Pnt at;
  gp_Vec dir;
};

double cross(const gp_Vec& a, const gp_Vec& b) { return a.X() * b.Y() - a.Y() * b.X(); }

// How far from `p` along `d` the line `l` is met; none when they are parallel.
std::optional<double> hit(const gp_Pnt& p, const gp_Vec& d, const Line& l) {
  const double den = cross(d, l.dir);
  if (std::abs(den) < 1e-9) return std::nullopt;
  return cross(gp_Vec(p, l.at), l.dir) / den;
}

gp_Pnt farEnd(const WallPlanBand& w) { return w.start.Translated(gp_Vec(w.dir) * w.length); }

Line face(const WallPlanBand& w, bool leftFace) {
  return {w.start.Translated(gp_Vec(w.left) * (leftFace ? w.leftExt : -w.right)), gp_Vec(w.dir)};
}

}  // namespace

std::optional<WallEndPieces> wallButtEnd(const WallPlanBand& s, int end, const WallPlanBand& host,
                                         const WallPlanBand* corner, const std::optional<std::pair<double, double>>& keep,
                                         double keepDepth) {
  const gp_Pnt e = end == 0 ? s.start : farEnd(s);
  const gp_Vec out = gp_Vec(s.dir) * (end == 0 ? -1.0 : 1.0);  // out of the wall's body
  const gp_Vec left(s.left);
  // From the meeting place into a wall's body.
  auto body = [&](const WallPlanBand& w) { return e.Distance(w.start) < e.Distance(farEnd(w)) ? gp_Vec(w.dir) : -gp_Vec(w.dir); };
  std::vector<Line> faces;
  bool inside = true;  // cut by each face (a T, the inside of a corner); else by the two together (around a corner's point)
  const gp_Vec intoHost = body(host);
  const double turn = corner ? cross(intoHost, body(*corner)) : 0.0;
  if (corner && std::abs(turn) > 1e-9) {
    const gp_Vec intoCorner = body(*corner), own = -out;
    inside = cross(intoHost, own) * turn > 0 && cross(own, intoCorner) * turn > 0;
    // A wall's inner face is the one on the side the other wall's body is.
    const bool hostInnerLeft = intoCorner.Dot(gp_Vec(host.left)) > 0, cornerInnerLeft = intoHost.Dot(gp_Vec(corner->left)) > 0;
    faces.push_back(face(host, inside ? hostInnerLeft : !hostInnerLeft));
    faces.push_back(face(*corner, inside ? cornerInnerLeft : !cornerInnerLeft));
  } else {
    const double across = gp_Vec(host.start, e).Dot(gp_Vec(host.left));
    faces.push_back(face(host, std::abs(across - host.leftExt) < std::abs(across + host.right)));
  }
  // Where the line along the wall at `y` across it comes to those faces (from its end, outwards).
  auto reach = [&](double y) -> std::optional<double> {
    std::optional<double> best;
    for (const Line& l : faces) {
      const auto x = hit(e.Translated(left * y), out, l);
      if (!x) continue;
      best = !best ? *x : inside ? std::min(*best, *x) : std::max(*best, *x);
    }
    return best;
  };
  auto at = [&](double y, double x) { return e.Translated(left * y + out * x); };
  const double margin = 50.0, y0 = -s.right - margin, y1 = s.leftExt + margin;
  const auto r0 = reach(-s.right), r1 = reach(s.leftExt), m0 = reach(y0), m1 = reach(y1);
  if (!r0 || !r1 || !m0 || !m1) return std::nullopt;
  // Around a corner's point: where the two outer faces meet, when that is across this wall.
  std::optional<std::pair<double, double>> apex;
  if (!inside && faces.size() == 2) {
    if (const auto u = hit(faces[0].at, faces[0].dir, faces[1])) {
      const gp_Vec to(e, faces[0].at.Translated(faces[0].dir * *u));
      const double y = to.Dot(left), x = to.Dot(out);
      if (y > y0 + 1e-6 && y < y1 - 1e-6) apex = std::make_pair(y, x);
    }
  }
  const bool apexAcross = apex && apex->first > -s.right && apex->first < s.leftExt;
  const double furthest = std::max({*r0, *r1, apexAcross ? apex->second : -1e300});
  const double nearest = std::min({*r0, *r1, apexAcross ? apex->second : 1e300});
  if (std::abs(furthest) < 1e-6 && std::abs(nearest) < 1e-6) return std::nullopt;  // square to what it meets
  WallEndPieces pieces;
  // The band on to the faces, between `a` and `b` across it (beside a kept strip: that strip is
  // carried on by what keeps it, as far as that goes).
  auto fill = [&](double a, double b) {
    const auto xa = reach(a), xb = reach(b);
    if (!xa || !xb || b - a < 1e-6) return;
    const double to = std::max({*xa, *xb, apex && apex->first > a && apex->first < b ? apex->second : -1e300});
    if (to < 1e-6) return;
    const double back = -std::min(10.0, s.length / 2);
    pieces.fills.push_back({at(a, back), at(b, back), at(b, to), at(a, to)});
  };
  if (keep && faces.size() == 1) {
    fill(-s.right, std::min(keep->first, keep->second));
    fill(std::max(keep->first, keep->second), s.leftExt);
  } else {
    fill(-s.right, s.leftExt);
  }
  const double beyond = std::max({furthest, *m0, *m1, apex ? apex->second : -1e300}) + 500.0;
  if (!inside && faces.size() == 2) {
    std::vector<gp_Pnt> wedge{at(y0, *m0)};
    if (apex) wedge.push_back(at(apex->first, apex->second));
    wedge.push_back(at(y1, *m1));
    wedge.push_back(at(y1, beyond));
    wedge.push_back(at(y0, beyond));
    pieces.trims.push_back(std::move(wedge));
    return pieces;
  }
  // Beyond each face: a strip along the wall from the face on, between `a` and `b` across it.
  for (const Line& l : faces) {
    auto strip = [&](double a, double b) {
      const auto xa = hit(e.Translated(left * a), out, l), xb = hit(e.Translated(left * b), out, l);
      if (!xa || !xb || b - a < 1e-6) return;
      pieces.trims.push_back({at(a, *xa), at(b, *xb), at(b, beyond), at(a, beyond)});
    };
    if (keep && faces.size() == 1) {
      strip(y0, std::min(keep->first, keep->second));
      strip(std::max(keep->first, keep->second), y1);
      // The kept strip itself ends `keepDepth` inside the wall (its square end would reach past that on one side).
      const gp_Vec inwards = gp_Vec(host.left) * (out.Dot(gp_Vec(host.left)) > 0 ? 1.0 : -1.0);
      const Line inner{l.at.Translated(inwards * keepDepth), l.dir};
      const double a = std::min(keep->first, keep->second), b = std::max(keep->first, keep->second);
      const auto xa = hit(e.Translated(left * a), out, inner), xb = hit(e.Translated(left * b), out, inner);
      if (xa && xb && b - a > 1e-6) {
        pieces.trims.push_back({at(a, *xa), at(b, *xb), at(b, beyond + keepDepth * 10), at(a, beyond + keepDepth * 10)});
        // ...and reaches that far over all its width (its square end falls short on the other side).
        if (std::max(*xa, *xb) > 1e-6) {
          const double back = -std::min(10.0, s.length / 2);
          pieces.fills.push_back({at(a, back), at(b, back), at(b, std::max(*xa, *xb)), at(a, std::max(*xa, *xb))});
        }
      }
    } else {
      strip(y0, y1);
    }
  }
  return pieces;
}

double wallsExit(const std::vector<WallPlanBand>& walls, const gp_Pnt& at, const gp_Dir& into) {
  const gp_Vec d(into);
  auto inside = [&](const gp_Pnt& p) {
    for (const WallPlanBand& w : walls) {
      const gp_Vec to(w.start, gp_Pnt(p.X(), p.Y(), w.start.Z()));
      const double along = to.Dot(gp_Vec(w.dir)), across = to.Dot(gp_Vec(w.left));
      if (along >= -1e-6 && along <= w.length + 1e-6 && across >= -w.right - 1e-6 && across <= w.leftExt + 1e-6) return true;
    }
    return false;
  };
  std::vector<double> crossings;
  for (const WallPlanBand& w : walls) {
    const Line edges[4] = {face(w, true), face(w, false), {w.start, gp_Vec(w.left)}, {farEnd(w), gp_Vec(w.left)}};
    for (const Line& l : edges)
      if (const auto t = hit(gp_Pnt(at.X(), at.Y(), w.start.Z()), d, l); t && *t > 1e-6) crossings.push_back(*t);
  }
  std::sort(crossings.begin(), crossings.end());
  double reached = 0.0;
  for (const double t : crossings) {
    if (t - reached < 1e-6) continue;
    if (!inside(at.Translated(d * ((reached + t) / 2)))) break;
    reached = t;
  }
  return reached;
}

}  // namespace sbr::geom
