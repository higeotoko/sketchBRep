// Lane sitedraw (docs/lanes/sitedraw.md): the 計画概要's zoning rows and 法第54条 (外壁の後退距離). See Zoning.h.
#include "sbr/doc/Zoning.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

#include <BRepAdaptor_Curve.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>

#include "sbr/LimitText.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/Schedules.h"  // lane houses3
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteFence.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;

std::string attributeOf(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string fixed(double v, int digits) {
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

std::string grouped(double mm) {
  std::string d = fixed(std::round(mm), 0);
  const bool negative = !d.empty() && d[0] == '-';
  for (int i = static_cast<int>(d.size()) - 3; i > (negative ? 1 : 0); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

struct Segment2 {
  double ax, ay, bx, by;
};

// The point of segment s nearest to (x, y), and the distance.
std::pair<double, std::array<double, 2>> pointToSegment(double x, double y, const Segment2& s) {
  const double dx = s.bx - s.ax, dy = s.by - s.ay;
  const double len2 = dx * dx + dy * dy;
  double t = len2 > 1e-12 ? ((x - s.ax) * dx + (y - s.ay) * dy) / len2 : 0.0;
  t = std::clamp(t, 0.0, 1.0);
  const double px = s.ax + dx * t, py = s.ay + dy * t;
  return {std::hypot(x - px, y - py), {px, py}};
}

// Lane reviewfix1 (excheck1 §4 の 2): distances within this (mm) are one distance, and the point is told by its place, not by
// "<" alone: all of a wall along the boundary is as near, and the rounding of a saved file moved the point from one end of
// it to the other (例題H: 「面 1,300」 was drawn at another place after the file was opened again).
constexpr double kSameDistance = 0.01;
bool nearer(double d, const std::array<double, 2>& p, double best, const std::array<double, 2>& at) {
  if (d < best - kSameDistance) return true;
  if (d > best + kSameDistance) return false;
  if (std::abs(p[0] - at[0]) > 1.0) return p[0] < at[0];
  return p[1] < at[1] - 1.0;
}

// The nearest points of two segments (the distance, a's point, b's point). Segments that cross: 0.
std::tuple<double, std::array<double, 2>, std::array<double, 2>> segmentToSegment(const Segment2& a, const Segment2& b) {
  const auto cross = [](double ux, double uy, double vx, double vy) { return ux * vy - uy * vx; };
  const double d1 = cross(b.bx - b.ax, b.by - b.ay, a.ax - b.ax, a.ay - b.ay);
  const double d2 = cross(b.bx - b.ax, b.by - b.ay, a.bx - b.ax, a.by - b.ay);
  const double d3 = cross(a.bx - a.ax, a.by - a.ay, b.ax - a.ax, b.ay - a.ay);
  const double d4 = cross(a.bx - a.ax, a.by - a.ay, b.bx - a.ax, b.by - a.ay);
  if (((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) && ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0))) {
    const double t = d1 / (d1 - d2);
    const std::array<double, 2> p{a.ax + (a.bx - a.ax) * t, a.ay + (a.by - a.ay) * t};
    return {0.0, p, p};
  }
  std::tuple<double, std::array<double, 2>, std::array<double, 2>> best{1e300, {}, {}};
  const auto keep = [&](double d, std::array<double, 2> p, std::array<double, 2> q) {
    if (nearer(d, p, std::get<0>(best), std::get<1>(best))) best = {d, p, q};
  };
  {
    const auto [d, q] = pointToSegment(a.ax, a.ay, b);
    keep(d, {a.ax, a.ay}, q);
  }
  {
    const auto [d, q] = pointToSegment(a.bx, a.by, b);
    keep(d, {a.bx, a.by}, q);
  }
  {
    const auto [d, p] = pointToSegment(b.ax, b.ay, a);
    keep(d, p, {b.ax, b.ay});
  }
  {
    const auto [d, p] = pointToSegment(b.bx, b.by, a);
    keep(d, p, {b.bx, b.by});
  }
  return best;
}

// A shape's edges in plan, as segments (curves in pieces).
// (only the edges reaching above `overZ`, when given)
std::vector<Segment2> planSegments(const TopoDS_Shape& shape, double overZ = -1e300) {
  std::vector<Segment2> out;
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    try {
      BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
      const int pieces = c.GetType() == GeomAbs_Line ? 1 : 8;
      const double t0 = c.FirstParameter(), t1 = c.LastParameter();
      if (std::max({c.Value(t0).Z(), c.Value((t0 + t1) / 2).Z(), c.Value(t1).Z()}) <= overZ) continue;
      gp_Pnt prev = c.Value(t0);
      for (int i = 1; i <= pieces; ++i) {
        const gp_Pnt p = c.Value(t0 + (t1 - t0) * i / pieces);
        if (std::hypot(p.X() - prev.X(), p.Y() - prev.Y()) > 1e-6 || pieces == 1)
          out.push_back({prev.X(), prev.Y(), p.X(), p.Y()});
        prev = p;
      }
    } catch (...) {
    }
  }
  return out;
}

struct Boundary {
  std::vector<Segment2> lines;  // the lines measured from (a 2項 road's setback line in place of its edge)
  std::vector<double> inset;    // per line: how far it was moved in from the outline's edge (mm)
  std::vector<bool> road;       // per line: a road's edge (lane district: 地区計画 sets the road side apart)
  std::vector<gp_Pnt> vertices;
  double z = 0.0;
  bool ccw = true;
};

std::optional<Boundary> boundaryOf(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  if (!site) return std::nullopt;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || geometry->vertices.size() < 3) return std::nullopt;
  Boundary b;
  b.vertices = geometry->vertices;
  b.z = geometry->vertices.front().Z();
  double area2 = 0;
  const std::size_t n = b.vertices.size();
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt& p = b.vertices[i];
    const gp_Pnt& q = b.vertices[(i + 1) % n];
    area2 += p.X() * q.Y() - q.X() * p.Y();
  }
  b.ccw = area2 > 0;
  const auto roads = document.siteRoadEdges(*geometry);
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt& p = b.vertices[i];
    const gp_Pnt& q = b.vertices[(i + 1) % n];
    double inset = 0;
    bool road = false;
    // docs/304: a 法42条2項 road under 4 m: the boundary is the setback line, 2 m from the road's centre line.
    for (const auto& r : roads) {
      const auto same = [](const gp_Pnt& u, const gp_Pnt& v) { return std::hypot(u.X() - v.X(), u.Y() - v.Y()) < 1.0; };
      if (!r.road || !((same(p, r.edge[0]) && same(q, r.edge[1])) || (same(p, r.edge[1]) && same(q, r.edge[0])))) continue;
      road = true;
      if (r.road->widthMm > 0 && r.road->widthMm < 4000.0 && secondParagraphRoad(r.road->kind))
        inset = 2000.0 - r.road->widthMm / 2;
    }
    double dx = q.X() - p.X(), dy = q.Y() - p.Y();
    const double len = std::hypot(dx, dy);
    if (len < 1e-6) continue;
    dx /= len, dy /= len;
    // Inward: left of the way it runs on a counter-clockwise outline.
    const double ix = b.ccw ? -dy : dy, iy = b.ccw ? dx : -dx;
    b.lines.push_back({p.X() + ix * inset, p.Y() + iy * inset, q.X() + ix * inset, q.Y() + iy * inset});
    b.inset.push_back(inset);
    b.road.push_back(road);
  }
  return b;
}

// The outline's lines moved in, each by its own amount (plus each line's own inset), corners mitred: a closed line.
std::vector<gp_Pnt> insetOutline(const Boundary& b, const std::vector<double>& by) {
  std::vector<gp_Pnt> out;
  const std::size_t n = b.lines.size();
  if (n < 3 || by.size() != n) return out;
  std::vector<Segment2> moved;
  for (std::size_t i = 0; i < n; ++i) {
    const Segment2& s = b.lines[i];
    double dx = s.bx - s.ax, dy = s.by - s.ay;
    const double len = std::hypot(dx, dy);
    dx /= len, dy /= len;
    const double ix = b.ccw ? -dy : dy, iy = b.ccw ? dx : -dx;
    moved.push_back({s.ax + ix * by[i], s.ay + iy * by[i], s.bx + ix * by[i], s.by + iy * by[i]});
  }
  for (std::size_t i = 0; i < n; ++i) {
    const Segment2& a = moved[(i + n - 1) % n];
    const Segment2& c = moved[i];
    const double rx = a.bx - a.ax, ry = a.by - a.ay, sx = c.bx - c.ax, sy = c.by - c.ay;
    const double den = rx * sy - ry * sx;
    if (std::abs(den) < 1e-9) {
      out.emplace_back(c.ax, c.ay, b.z);
      continue;
    }
    const double t = ((c.ax - a.ax) * sy - (c.ay - a.ay) * sx) / den;
    out.emplace_back(a.ax + rx * t, a.ay + ry * t, b.z);
  }
  return out;
}

double setbackLimitOf(const std::map<std::string, std::string>& outline) {
  const auto it = outline.find("wall_setback");
  if (it == outline.end()) return -1;
  if (it->second == "none") return 0;
  try {
    return std::stod(it->second) * 1000.0;
  } catch (...) {
    return -1;
  }
}

std::string zoneNameOf(const std::string& zone) {
  for (const auto& [code, name] : heightZoneChoices())
    if (code == zone) return name;
  return zone;
}

const char* kSetbackItem = "外壁の後退距離（法54条）";
}  // namespace

bool lowRiseResidentialZone(const std::string& zone) {
  return zone == "low_1" || zone == "low_2" || zone == "rural_residential";
}

namespace {
// The stretch of `s` nearer to `line` than `reach` (one at most: the distance to a segment is convex along another).
std::optional<Segment2> nearerThan(const Segment2& s, const Segment2& line, double reach) {
  const auto at = [&](double t) { return std::array<double, 2>{s.ax + (s.bx - s.ax) * t, s.ay + (s.by - s.ay) * t}; };
  const auto away = [&](double t) {
    const auto p = at(t);
    return pointToSegment(p[0], p[1], line).first;
  };
  double lo = 0, hi = 1;
  for (int i = 0; i < 100; ++i) {
    const double a = lo + (hi - lo) / 3, b = hi - (hi - lo) / 3;
    (away(a) <= away(b) ? hi : lo) = away(a) <= away(b) ? b : a;
  }
  double nearest = (lo + hi) / 2;
  for (const double end : {0.0, 1.0})
    if (away(end) < away(nearest)) nearest = end;
  if (!(away(nearest) < reach)) return std::nullopt;
  const auto crossing = [&](double end) {
    if (away(end) < reach) return end;
    double in = nearest, out = end;
    for (int i = 0; i < 60; ++i) {
      const double mid = (in + out) / 2;
      (away(mid) < reach ? in : out) = mid;
    }
    return in;
  };
  const auto a = at(crossing(0.0)), b = at(crossing(1.0));
  return Segment2{a[0], a[1], b[0], b[1]};
}

// The stretches' length in plan, what lies over one another (the storeys' walls, two boundary lines near one wall) once: over is
// the same way and within half a thin wall's thickness across.
double lengthOnce(std::vector<Segment2> parts) {
  constexpr double across = 50.0;
  double total = 0;
  while (!parts.empty()) {
    const auto longest = std::max_element(parts.begin(), parts.end(), [](const Segment2& a, const Segment2& b) {
      return std::hypot(a.bx - a.ax, a.by - a.ay) < std::hypot(b.bx - b.ax, b.by - b.ay);
    });
    const Segment2 base = *longest;
    const double len = std::hypot(base.bx - base.ax, base.by - base.ay);
    if (len < 1e-6) break;
    const double ux = (base.bx - base.ax) / len, uy = (base.by - base.ay) / len;
    std::vector<std::pair<double, double>> along;
    parts.erase(std::remove_if(parts.begin(), parts.end(),
                               [&](const Segment2& p) {
                                 const auto off = [&](double x, double y) { return std::abs((y - base.ay) * ux - (x - base.ax) * uy); };
                                 const double l = std::hypot(p.bx - p.ax, p.by - p.ay);
                                 const double turned = l > 0 ? std::abs((p.bx - p.ax) * uy - (p.by - p.ay) * ux) / l : 0.0;
                                 if (turned > 0.01 || off(p.ax, p.ay) > across || off(p.bx, p.by) > across) return false;
                                 const double a = (p.ax - base.ax) * ux + (p.ay - base.ay) * uy, b = (p.bx - base.ax) * ux + (p.by - base.ay) * uy;
                                 along.emplace_back(std::min(a, b), std::max(a, b));
                                 return true;
                               }),
                parts.end());
    std::sort(along.begin(), along.end());
    double reach = -1e300;
    for (const auto& [a, b] : along) {
      total += std::max(0.0, b - std::max(a, reach));
      reach = std::max(reach, b);
    }
  }
  return total;
}
}  // namespace

WallSetbackResult measureWallPosition(const Document& document, double roadLimitMm, double neighborLimitMm,
                                      bool highFences) {
  WallSetbackResult r;
  r.applies = true;
  r.limitMm = std::min(roadLimitMm, neighborLimitMm);
  const auto boundary = boundaryOf(document);
  if (!boundary) {
    r.state = "未評価";
    r.summary = "敷地境界が無いので、外壁から境界線までを測れません";
    return r;
  }
  std::vector<double> limits;
  for (std::size_t i = 0; i < boundary->lines.size(); ++i) limits.push_back(boundary->road[i] ? roadLimitMm : neighborLimitMm);
  for (const Segment2& s : boundary->lines)
    r.boundaryLines.push_back({gp_Pnt(s.ax, s.ay, boundary->z), gp_Pnt(s.bx, s.by, boundary->z)});
  r.limitLine = insetOutline(*boundary, limits);
  // Per boundary line: the part's nearest; the part keeps its nearest of all and the line it falls shortest of.
  const auto measure = [&](const std::vector<Segment2>& segments) -> std::optional<WallSetbackPart> {
    if (segments.empty()) return std::nullopt;
    WallSetbackPart w;
    double best = 1e300, worst = -1e300;
    for (std::size_t i = 0; i < boundary->lines.size(); ++i) {
      const Segment2& b = boundary->lines[i];
      double lineBest = 1e300;
      std::array<gp_Pnt, 2> lineAt{};
      std::array<double, 2> placed{};
      for (const Segment2& p : segments) {
        const auto [d, at, on] = segmentToSegment(p, b);
        if (nearer(d, at, lineBest, placed)) {
          lineBest = d;
          placed = at;
          lineAt = {gp_Pnt(at[0], at[1], boundary->z), gp_Pnt(on[0], on[1], boundary->z)};
        }
      }
      if (lineBest < best - kSameDistance) {  // as near to two lines (a corner): the first line
        best = lineBest;
        w.distanceMm = lineBest;
        w.nearest = lineAt;
      }
      double& side = boundary->road[i] ? w.roadMm : w.neighborMm;
      if (side < 0 || lineBest < side - kSameDistance) {
        side = lineBest;
        (boundary->road[i] ? w.roadAt : w.neighborAt) = lineAt;
      }
      if (limits[i] - lineBest > worst + kSameDistance) {
        worst = limits[i] - lineBest;
        w.againstMm = lineBest;
        w.limitMm = limits[i];
        w.road = boundary->road[i];
        w.against = lineAt;
      }
    }
    return w;
  };
  // The walls' outer faces and the columns (法54条「外壁又はこれに代わる柱の面」); the bay windows, balconies and porches'
  // posts and wing walls apart (横浜市の取扱基準 5-6 counts the outer faces of 出窓・バルコニー等 as the wall's face; other
  // authorities: to be asked), as rows to look at.
  std::vector<WallSetbackPart> all;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull()) continue;
    const std::string kind = attributeOf(o, "kind");
    const bool wall = kind == "wall", column = kind == "column" || kind == "through_column";
    if (!wall && !column && kind != "baywindow" && kind != "balcony") continue;
    const bool shown = document.isVisible(o.id);
    if (!shown && !wall) continue;  // lane lawsafe1: a hidden wall is measured, to be said when it is under the limit
    // Lane tablefix 4: a wall with its skirt past the sill is measured to its outer face, as 延焼確認 does (FireEnvelope.cpp):
    // the 水切り (20 beyond the face, at the foot) is not the 外壁's 面 of 法54条.
    std::vector<Segment2> face;
    if (wall && o.attributes.count("sill_skirt"))
      if (const auto foot = Modeler::wallFootZ(document, o)) face = planSegments(document.worldShape(o), *foot + tolerance::kLinear);
    const auto m = measure(face.empty() ? planSegments(document.worldShape(o)) : face);
    if (!m) continue;
    WallSetbackPart part = *m;
    part.id = o.id;
    part.name = o.name;
    part.kind = wall ? "wall" : column ? "column" : kind;
    if (shown) all.push_back(part);
    else if (part.againstMm < part.limitMm - kLimitAgreementMm) r.hiddenUnder.push_back(part);
  }
  for (const PorchInfo& p : porchesIn(document)) {
    std::vector<Segment2> segments;
    for (const PorchPost& post : p.spec.posts) {
      const gp_Pnt base = p.face.Translated(gp_Vec(p.along) * post.along);
      if (post.wall) {
        const gp_Pnt end = base.Translated(gp_Vec(p.out) * post.out);
        segments.push_back({base.X(), base.Y(), end.X(), end.Y()});
      } else {
        const double h = p.spec.postSize / 2;
        const gp_Pnt c = base.Translated(gp_Vec(p.out) * post.out);
        const gp_Vec u = gp_Vec(p.along) * h, v = gp_Vec(p.out) * h;
        const gp_Pnt c1 = c.Translated(u + v), c2 = c.Translated(-u + v), c3 = c.Translated(-u - v), c4 = c.Translated(u - v);
        segments.push_back({c1.X(), c1.Y(), c2.X(), c2.Y()});
        segments.push_back({c2.X(), c2.Y(), c3.X(), c3.Y()});
        segments.push_back({c3.X(), c3.Y(), c4.X(), c4.Y()});
        segments.push_back({c4.X(), c4.Y(), c1.X(), c1.Y()});
      }
    }
    const auto m = measure(segments);
    if (!m) continue;
    WallSetbackPart part = *m;
    part.id = p.id;
    part.name = p.name;
    part.kind = "porch";
    all.push_back(part);
  }
  // Lane district (横浜市地区計画条例 第9条第1項・令第136条の2の5第1項第5号): 門・塀 over 2 m are held to the wall's line too.
  if (highFences)
    for (const SiteFence& f : siteFencesOf(document).fences) {
      if (f.status == "remove" || fenceTotalHeight(f) <= 2000.0 + kLimitAgreementMm || f.points.size() < 2) continue;
      std::vector<Segment2> segments;
      for (std::size_t i = 1; i < f.points.size(); ++i)
        segments.push_back({f.points[i - 1][0], f.points[i - 1][1], f.points[i][0], f.points[i][1]});
      const auto m = measure(segments);
      if (!m) continue;
      WallSetbackPart part = *m;
      part.name = f.name.empty() ? "塀（高さ " + besideLimitMm(fenceTotalHeight(f), 2000.0, true) + " mm）" : f.name;
      part.kind = "fence";
      all.push_back(part);
    }
  if (std::none_of(all.begin(), all.end(), [](const auto& p) { return p.kind != "fence"; })) {
    r.state = "未評価";
    r.summary = "壁が無いので、外壁から境界線までを測れません";
    return r;
  }
  // Lane reviewfix1 (excheck1 §4 の 1): of parts as near within 0.5 mm, the first in the model: by "<" alone the rounding of a
  // saved file changed which wall was named.
  constexpr double kSame = 0.5;
  for (const WallSetbackPart& p : all) {
    if ((p.kind == "wall" || p.kind == "column") && (!r.closest || p.distanceMm < r.closest->distanceMm - kSame)) r.closest = p;
    if ((p.kind == "wall" || p.kind == "column") && p.roadMm >= 0 && (!r.closestRoad || p.roadMm < r.closestRoad->roadMm - kSame)) r.closestRoad = p;
    if ((p.kind == "wall" || p.kind == "column") && p.neighborMm >= 0 &&
        (!r.closestNeighbor || p.neighborMm < r.closestNeighbor->neighborMm - kSame))
      r.closestNeighbor = p;
    if (p.againstMm < p.limitMm - kLimitAgreementMm) r.under.push_back(p);  // lane ruleedge1: 「以上」, not to the half mm
  }
  std::sort(r.under.begin(), r.under.end(), [](const auto& a, const auto& b) {
    return a.limitMm - a.againstMm > b.limitMm - b.againstMm;
  });
  // 令135条の22 第一号: the walls' centre lines nearer than the limit (their faces), in plan, once each (all storeys).
  std::vector<Segment2> shorts;  // lane ruleedge1: the stretches themselves, not 50 mm samples of them
  std::vector<double> heights;
  for (const FloorLevel& l : document.settings().levels) heights.push_back(l.elevation + 1000.0);
  if (heights.empty()) heights.push_back(1000.0);
  for (const double z : heights) {
    for (const auto& run : Modeler::wallLines(document, z)) {
      const auto found = std::find_if(all.begin(), all.end(), [&](const auto& p) { return p.id == run.wall; });
      if (found == all.end()) continue;
      // The face lies this much nearer the boundary than the centre line: from the wall's nearest points.
      double centreMin = 1e300;
      const double len = std::hypot(run.b.X() - run.a.X(), run.b.Y() - run.a.Y());
      if (len < 1.0) continue;
      const Segment2 centre{run.a.X(), run.a.Y(), run.b.X(), run.b.Y()};
      for (const Segment2& b : boundary->lines) centreMin = std::min(centreMin, std::get<0>(segmentToSegment(centre, b)));
      const double gap = std::max(0.0, centreMin - found->distanceMm);
      for (std::size_t i = 0; i < boundary->lines.size(); ++i)
        if (const auto at = nearerThan(centre, boundary->lines[i], limits[i] - kLimitAgreementMm + gap)) shorts.push_back(*at);
    }
  }
  r.underLengthMm = lengthOnce(std::move(shorts));
  for (std::size_t i = 0; i < boundary->inset.size(); ++i)
    if (boundary->inset[i] > 0) {
      r.lines.push_back("法42条2項道路の境界は、道路の中心線から 2 m の後退線（敷地の辺から " + grouped(boundary->inset[i]) + " mm）で測った。");
      break;
    }
  return r;
}

WallSetbackResult wallSetbackCheck(const Document& document) {
  WallSetbackResult r;
  const auto conditions = siteHeightConditions(document);
  r.zoneName = conditions.zone.empty() ? std::string() : zoneNameOf(conditions.zone);
  const auto outline = projectOutline(document);
  const double limit = setbackLimitOf(outline);
  if (conditions.zone.empty()) {
    r.state = "未評価";
    r.summary = "用途地域が未入力で、法54条（第一種・第二種低層住居専用地域、田園住居地域）が掛かるか分かりません";
    r.lines.push_back("入力：高さ制限の条件の「用途地域」（set_site_height_conditions）。");
    return r;
  }
  if (!lowRiseResidentialZone(conditions.zone)) {
    r.state = "対象外";
    r.summary = r.zoneName + "なので、法54条（外壁の後退距離）は掛かりません";
    return r;
  }
  if (limit < 0) {
    r.state = "未入力";
    r.summary = r.zoneName + "：都市計画の外壁の後退距離の限度（1.0 m・1.5 m、又は定めなし）が未入力です";
    r.lines.push_back("入力：計画概要の項目「外壁の後退距離の限度（法第54条）」。都市計画図・都市計画の決定の図書で確かめて入れます"
                      "（法54条2項：限度は 1.5 m 又は 1 m）。推測では入れません。");
    return r;
  }
  if (limit == 0) {
    r.state = "対象外";
    r.limitText = "定めなし（計画概要の項目）";
    r.summary = r.zoneName + "：都市計画に外壁の後退距離の限度の定めなし（入力）";
    return r;
  }
  const std::string zoneName = r.zoneName;
  const std::string limitText = fixed(limit / 1000.0, 1) + " m（計画概要の項目）";
  // Lane district: the measuring is shared with 地区計画の壁面の位置 (a limit per side); here the same on every side.
  r = measureWallPosition(document, limit, limit, false);
  r.zoneName = zoneName;
  r.limitText = limitText;
  if (!r.state.empty()) {  // 未評価: no boundary or no walls
    r.summary += "（限度 " + r.limitText + "）";
    return r;
  }
  std::vector<std::string> measured = std::move(r.lines);
  r.lines.clear();
  const bool wallsUnder = std::any_of(r.under.begin(), r.under.end(), [](const auto& p) { return p.kind == "wall" || p.kind == "column"; });
  const auto kindName = [](const std::string& k) {
    return k == "wall" ? "壁" : k == "column" ? "柱" : k == "baywindow" ? "出窓" : k == "balcony" ? "バルコニー" : "ポーチの柱・袖壁";
  };
  r.lines.push_back("限度 " + r.limitText + "（" + r.zoneName + "、法54条1項。限度は 1.5 m 又は 1 m：同条2項）。");
  if (r.closest)
    r.lines.push_back("外壁・柱の面から敷地境界線までの最短 " + besideLimitMm(r.closest->distanceMm, limit, r.closest->distanceMm < limit - kLimitAgreementMm) + " mm（" + r.closest->name + "。外壁は仕上げの面から、足元の水切りは入れない）。");
  for (auto& l : measured) r.lines.push_back(std::move(l));
  for (const WallSetbackPart& p : r.under) {
    std::string line = "・" + std::string(kindName(p.kind)) + "「" + p.name + "」 " + besideLimitMm(p.distanceMm, limit, p.distanceMm < limit) + " mm ＜ " + grouped(limit) + " mm";
    if (p.kind == "baywindow" || p.kind == "balcony" || p.kind == "porch")
      line += "（横浜市の取扱基準 5-6 は出窓・バルコニー等の外面を外壁の面とみなす。ほかの特定行政庁は取扱いを確かめる。"
              "ポーチは柱・袖壁の面から測った）";
    r.lines.push_back(line);
  }
  if (!r.under.empty() && wallsUnder) {
    r.lines.push_back("限度に満たない所の外壁の中心線の長さ（平面で、各階を重ねて） " + besideLimit(r.underLengthMm / 1000.0, 3.0, 2, r.underLengthMm > 3000.0 + kLimitAgreementMm) +
                      " m。令135条の22 第一号：外壁又はこれに代わる柱の中心線の長さの合計 3 m 以下なら除く。第二号（物置等、軒の高さ 2.3 m 以下・"
                      "床面積 5 ㎡ 以内）は用途を読まないので照らしていない。");
  }
  if (r.under.empty() && !r.hiddenUnder.empty()) {  // lane lawsafe1
    r.state = "要確認";
    r.summary = "隠している壁「" + r.hiddenUnder.front().name + "」が限度 " + grouped(limit) + " mm に満たない（" +
                besideLimitMm(r.hiddenUnder.front().distanceMm, limit, true) + " mm）：表示して確かめる。見えている外壁・柱は限度以上";
  } else if (r.under.empty()) {
    r.state = "参考値内";
    r.summary = "外壁・柱の面から境界線まで最短 " + (r.closest ? grouped(r.closest->distanceMm) : std::string("?")) + " mm ≧ 限度 " +
                grouped(limit) + " mm";
  } else if (!wallsUnder) {
    r.state = "要確認";
    r.summary = "外壁・柱は限度以上。出窓・バルコニー・ポーチの柱などが限度 " + grouped(limit) + " mm に満たない（" +
                besideLimitMm(r.under.front().distanceMm, limit, true) + " mm）：取扱いを確かめる";
  } else if (r.underLengthMm <= 3000.0 + kLimitAgreementMm) {
    r.state = "要確認";
    r.summary = "限度 " + grouped(limit) + " mm に満たない外壁・柱があり（最短 " + besideLimitMm(r.under.front().distanceMm, limit, true) +
                " mm）、中心線の長さ " + fixed(r.underLengthMm / 1000.0, 2) + " m ≦ 3 m（令135条の22 第一号の候補）";
  } else {
    r.state = "規定外";
    r.summary = "限度 " + grouped(limit) + " mm に満たない外壁・柱があり（最短 " + besideLimitMm(r.under.front().distanceMm, limit, true) +
                " mm）、中心線の長さ " + besideLimit(r.underLengthMm / 1000.0, 3.0, 2, true) + " m ＞ 3 m";
  }
  r.lines.push_back("配置図に外壁後退ライン（境界線から限度の線）と、外壁から境界線までの寸法を描きます。");
  return r;
}

std::vector<std::array<gp_Pnt, 2>> measuredBoundaryLines(const Document& document) {
  std::vector<std::array<gp_Pnt, 2>> out;
  if (const auto boundary = boundaryOf(document))
    for (const Segment2& s : boundary->lines) out.push_back({gp_Pnt(s.ax, s.ay, boundary->z), gp_Pnt(s.bx, s.by, boundary->z)});
  return out;
}

PermitCheck wallSetbackPermitCheck(const Document& document) {
  const WallSetbackResult r = wallSetbackCheck(document);
  std::string details = r.summary + "。";
  for (const auto& l : r.lines) details += "\n" + l;
  details += "\n根拠：建築基準法 第54条・同法施行令 第135条の22、規則第1条の3 表二（二十六）（e-Gov、2026-12-06 に読んだ版）。"
             "比べただけで、適合の判断ではありません。";
  std::vector<ObjectId> targets;
  for (const auto& p : r.under) targets.push_back(p.id);
  for (const auto& p : r.hiddenUnder) targets.push_back(p.id);
  if (targets.empty() && r.closest) targets.push_back(r.closest->id);
  const bool attention = r.state == "未入力" || r.state == "要確認" || r.state == "規定外";
  return {kSetbackItem, r.state, details, targets, attention};
}

std::string wallSetbackJson(const Document& document) {
  const WallSetbackResult r = wallSetbackCheck(document);
  const auto part = [](const WallSetbackPart& p) {
    return json{{"id", p.id}, {"name", p.name}, {"kind", p.kind}, {"distance_mm", std::round(p.distanceMm * 10) / 10},
                {"part_point", {p.nearest[0].X(), p.nearest[0].Y()}}, {"boundary_point", {p.nearest[1].X(), p.nearest[1].Y()}}};
  };
  json out{{"state", r.state}, {"applies", r.applies}, {"zone", r.zoneName}, {"limit_mm", r.limitMm},
           {"limit", r.limitText}, {"summary", r.summary}, {"lines", r.lines},
           {"under_length_mm", std::round(r.underLengthMm)}};
  out["closest"] = r.closest ? part(*r.closest) : json();
  json under = json::array();
  for (const auto& p : r.under) under.push_back(part(p));
  out["under"] = under;
  json line = json::array();
  for (const gp_Pnt& p : r.limitLine) line.push_back({p.X(), p.Y()});
  out["limit_line"] = line;
  out["input"] = "計画概要の項目 wall_setback（set_project_outline: \"1.0\" / \"1.5\" / \"none\"）と、高さ制限の条件の用途地域";
  return out.dump();
}

namespace {
std::string mainZoneOf(const Document& document) {
  const auto given = projectOutline(document);
  return !siteHeightConditions(document).zone.empty() ? siteHeightConditions(document).zone
         : given.count("use_district")                ? given.at("use_district")
                                                      : std::string();
}
double percentGiven(const std::map<std::string, std::string>& given, const char* key) {
  const auto it = given.find(key);
  if (it == given.end() || it->second.empty()) return 0.0;
  try {
    return std::max(0.0, std::stod(it->second));
  } catch (...) {
    return 0.0;
  }
}
// 法第52条第2項 for the part of the site in `zone`.
RoadFloorAreaRatio roadRatioIn(const Document& document, const std::string& zone) {
  RoadFloorAreaRatio out;
  out.zone = zone;
  static const std::string source =
      "建築基準法 第52条第2項（e-Gov 法令検索、令和8年法律第23号の改正 2026-11-24 施行の版、2026-12-20 取得）";
  std::vector<const SiteRoad*> left;
  const std::vector<const SiteRoad*> roads = frontRoads(document, &left);  // lane codereview3: the 第三面's own
  if (roads.empty()) {
    out.note = "前面道路が未入力（敷地 › 道路で入れます）";
    return out;
  }
  bool unknown = false, counted4 = false, anyLength = false;
  const auto widthOf = [](const SiteRoad& r) {
    const double w = r.widthMm / 1000.0;
    return w > 0 && w < 4.0 && secondParagraphRoad(r.kind) ? 4.0 : w;
  };
  for (const SiteRoad* r : roads) {
    if (r->widthMm <= 0) {
      unknown = true;
      continue;
    }
    const double w = widthOf(*r);
    counted4 = counted4 || w > r->widthMm / 1000.0;
    if (w > out.widthM) anyLength = r->frontageMm <= 0;
    out.widthM = std::max(out.widthM, w);
  }
  double wider = 0;  // the widest of those left out
  for (const SiteRoad* r : left) wider = std::max(wider, widthOf(*r));
  // The widest is taken though its length is not given: with a second road the answer may turn on it.
  out.lengthOpen = anyLength && roads.size() > 1;
  const std::string length = out.lengthOpen ? "。要確認：いちばん広い道路の接する長さが未入力（2 m 以上接している物として）" : "";
  if (out.widthM >= 12.0) {  // the widest is 12 m or more: the paragraph is not applied, whatever the others are
    out.known = true;
    out.note = "前面道路の幅員 " + fixed(out.widthM, 2) + " m（12 m 以上）：第52条第2項は掛かりません" + length + "。" + source;
    return out;
  }
  if (unknown) {
    out.note = "幅員の無い道路があります（敷地 › 道路で幅員を入れます）";
    return out;
  }
  if (zone.empty()) {
    out.note = "用途地域が未入力（計画概要か、敷地 › 高さ制限の条件で入れます）";
    return out;
  }
  out.known = out.applies = true;
  static const std::set<std::string> first{"low_1", "low_2", "rural_residential"};
  static const std::set<std::string> second{"mid_high_1", "mid_high_2", "residential_1", "residential_2", "quasi_residential"};
  out.item = first.count(zone) ? 1 : second.count(zone) ? 2 : 3;
  out.coefficient = out.item == 3 ? 0.6 : 0.4;
  out.percent = std::floor(out.widthM * 100.0 * out.coefficient * 100.0 + 1e-6) / 100.0;  // lane lawaudit1: never over the law's
  const std::string tenths = out.item == 3 ? "6/10" : "4/10";
  out.note = "法第52条第2項第" + std::string(out.item == 1 ? "一" : out.item == 2 ? "二" : "三") + "号（" + zoneNameOf(zone) + "）：前面道路 " +
             fixed(out.widthM, 2) + " m × " + tenths + " ＝ " + ratioLimitText(out.percent) + " %";
  if (counted4) out.note += "（法第42条第2項の道路：中心線から 2 m の線を境界線とみなすので、幅員 4 m として）";
  if (out.item == 2) out.note += "。特定行政庁が指定する区域では 6/10（区域は確かめていない）";
  if (out.item == 3) out.note += "。特定行政庁が指定する区域では 4/10 又は 8/10（区域は確かめていない）";
  if (out.item == 2) out.note += "。高層住居誘導地区の住宅（同号括弧書き）は見ていない";
  out.note += length;
  if (wider > out.widthM + 1e-9) {
    if (wider < 12.0) out.otherPercent = std::floor(wider * 100.0 * out.coefficient * 100.0 + 1e-6) / 100.0;
    out.otherReading = "要確認：幅員 " + fixed(wider, 2) + " m の道路は敷地に接する長さが 2 m 未満なので、前面道路に数えていません（申請書第三面の注意 4⑤と同じ）。"
                       "第52条第2項の本文に接する長さの決まりは無く、数える読み方なら" +
                       (out.otherPercent ? "限度は " + ratioLimitText(*out.otherPercent) + " %" : std::string("この項は掛かりません")) +
                       "。小さい方の限度で見ています。特定行政庁・確認検査機関に確かめます";
    out.note += "。" + out.otherReading;
  }
  out.note += "。" + source;
  return out;
}
}  // namespace

StraddledZones straddledZones(const Document& document) {
  StraddledZones out;
  const auto given = projectOutline(document);
  const auto said = given.find("zone_straddle");
  out.asked = said != given.end() && !said->second.empty();
  out.two = out.asked && said->second == "two";
  if (!out.two) return out;
  out.zone = {mainZoneOf(document), given.count("zone2_district") ? given.at("zone2_district") : std::string()};
  double main = percentGiven(given, "designated_far");
  if (!(main > 0)) main = shadowConditions(document).farPercent;
  out.coverage = {percentGiven(given, "designated_coverage"), percentGiven(given, "zone2_coverage")};
  out.designatedFar = {main, percentGiven(given, "zone2_far")};
  out.areaM2[1] = percentGiven(given, "zone2_area");
  std::string lacks;
  const auto lack = [&](bool is, const char* what) {
    if (is) lacks += (lacks.empty() ? "" : "・") + std::string(what);
  };
  lack(out.zone[0].empty(), "用途地域");
  lack(!(out.coverage[0] > 0), "指定建蔽率");
  lack(!(out.designatedFar[0] > 0), "指定容積率");
  lack(out.zone[1].empty(), "もう一つの用途地域");
  lack(!(out.areaM2[1] > 0), "もう一つの用途地域の部分の面積");
  lack(!(out.coverage[1] > 0), "もう一つの用途地域の指定建蔽率");
  lack(!(out.designatedFar[1] > 0), "もう一つの用途地域の指定容積率");
  const auto& site = document.settings().siteBoundary;
  double siteM2 = 0.0;
  if (site)
    if (const auto geometry = document.siteBoundaryGeometry(site->outline)) siteM2 = geometry->areaMm2 / 1e6;
  lack(!(siteM2 > 0), "敷地の境界");
  if (!lacks.empty()) {
    out.open = "敷地が 2 つの用途地域にまたがるので、限度は面積の割合で決まります（法第52条第7項・法第53条第2項）。まだ入っていない物：" + lacks + "（計画概要の項目）";
    return out;
  }
  if (out.areaM2[1] >= siteM2 - 1e-6) {
    out.open = "もう一つの用途地域の部分の面積 " + fixed(out.areaM2[1], 2) + " ㎡ が、敷地面積 " + fixed(siteM2, 2) + " ㎡ 以上です（計画概要の項目を直します）";
    return out;
  }
  out.areaM2[0] = siteM2 - out.areaM2[1];
  double coverage = 0, far = 0;
  for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
    const RoadFloorAreaRatio road = roadRatioIn(document, out.zone[i]);
    out.far[i] = road.applies ? std::min(out.designatedFar[i], road.percent) : out.designatedFar[i];
    coverage += out.coverage[i] * out.areaM2[i];
    far += out.far[i] * out.areaM2[i];
    const std::string part = zoneNameOf(out.zone[i]) + " " + fixed(out.areaM2[i], 2) + " ㎡ × ", sign = i == 0 ? "" : " ＋ ";
    out.coverageText += sign + part + ratioLimitText(out.coverage[i]) + " %";
    out.farText += sign + part + ratioLimitText(out.far[i]) + " %" + (out.far[i] < out.designatedFar[i] - 1e-9 ? "（前面道路の幅員による。指定 " + ratioLimitText(out.designatedFar[i]) + " %）" : "");
  }
  out.coveragePercent = std::floor(coverage / siteM2 * 100.0 + 1e-6) / 100.0;
  out.farPercent = std::floor(far / siteM2 * 100.0 + 1e-6) / 100.0;
  const std::string by = "）÷ 敷地面積 " + fixed(siteM2, 2) + " ㎡ ＝ ";
  out.coverageText = "法第53条第2項：（" + out.coverageText + by + ratioLimitText(out.coveragePercent) + " %";
  out.farText = "法第52条第7項：（" + out.farText + by + ratioLimitText(out.farPercent) + " %";
  return out;
}

double designatedFarPercent(const Document& document) {
  if (const StraddledZones zones = straddledZones(document); zones.two && zones.open.empty()) return zones.farPercent;
  const double own = percentGiven(projectOutline(document), "designated_far");
  return own > 0 ? own : static_cast<double>(shadowConditions(document).farPercent);
}

std::string oneZoneWords(const Document& document) {
  return straddledZones(document).asked ? std::string()
                                        : "\n敷地の全部が 1 つの用途地域にある物として比べました。2 つにまたがる時は、計画概要の項目「用途地域のまたがり」に入れます。";
}

RoadFloorAreaRatio roadFloorAreaRatio(const Document& document) {
  const StraddledZones zones = straddledZones(document);
  RoadFloorAreaRatio out = roadRatioIn(document, mainZoneOf(document));
  if (!zones.two) return out;
  if (!zones.open.empty()) {
    out.known = out.applies = false;
    out.straddleOpen = true;
    out.note = zones.open;
    return out;
  }
  if (!out.known || !out.applies) {  // the widths: the same for both parts
    if (out.known) out.note += "。" + zones.farText;
    return out;
  }
  const RoadFloorAreaRatio other = roadRatioIn(document, zones.zone[1]);
  out.percent = zones.farPercent;
  out.note += "／" + other.note + "。" + zones.farText;
  if (!out.otherReading.empty()) {  // the wider road counted too
    const double siteM2 = zones.areaM2[0] + zones.areaM2[1];
    const double a = std::min(zones.designatedFar[0], out.otherPercent.value_or(1e300)), b = std::min(zones.designatedFar[1], other.otherPercent.value_or(1e300));
    out.otherPercent = std::floor((a * zones.areaM2[0] + b * zones.areaM2[1]) / siteM2 * 100.0 + 1e-6) / 100.0;
  }
  return out;
}

std::string ratioLimitText(double percent) {
  std::string s = fixed(percent, 2);
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}

CoverageLimit coverageLimit(const Document& document) {
  const auto given = projectOutline(document);
  const auto number = [&](const char* key) {
    const auto it = given.find(key);
    if (it == given.end() || it->second.empty()) return 0.0;
    try {
      return std::stod(it->second);
    } catch (...) {
      return 0.0;
    }
  };
  if (const double after = number("form_coverage_special"); after > 0) return {after, true, {}, {}};
  const double own = std::max(0.0, number("designated_coverage"));
  const StraddledZones zones = straddledZones(document);  // lane wronganswer1
  if (zones.two) return {zones.open.empty() ? zones.coveragePercent : own, false, zones.open, zones.coverageText};
  return {own, false, {}, {}};
}

std::string coverageExceeded(const Document& document) {
  const CoverageLimit limit = coverageLimit(document);
  const auto& site = document.settings().siteBoundary;
  if (!(limit.percent > 0) || !site || !limit.open.empty()) return {};
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || !(geometry->areaMm2 > 0)) return {};
  const AreaTable areas = areaTable(document);
  const OtherSiteBuildings others = otherSiteBuildings(document);
  if (!areas.buildingKnown || !others.known) return {};
  const double planned = permitRatioPercent(document, areas.buildingArea + others.buildingMm2, geometry->areaMm2);
  if (planned <= limit.percent + 1e-9) return {};
  return "計画の建蔽率 " + permitRatioText(planned) + " が、" +
         (limit.relieved ? "緩和などの後の限度 " : !limit.straddle.empty() ? "用途地域ごとの面積の割合で出した限度 " : "指定建蔽率 ") + ratioLimitText(limit.percent) + " % を超えています。" +
         (limit.straddle.empty() ? std::string() : limit.straddle + "。") +
         (limit.relieved ? "建築面積を減らすか、緩和の値を確かめます。"
                         : "建築面積を減らすか、緩和（角地の指定・準防火地域の準耐火建築物等：法第53条第3項など）が使える時は、確かめた限度を"
                           "計画概要の項目「緩和などの後の建蔽率の限度」（AI は set_project_outline の form_coverage_special）に入れます。");
}

std::optional<PermitCheck> coverageOpen(const Document& document) {
  const char* const item = "建蔽率（法第53条）";
  const auto& site = document.settings().siteBoundary;
  if (!site) return std::nullopt;
  const CoverageLimit limit = coverageLimit(document);
  if (!limit.open.empty()) return PermitCheck{item, "要確認", limit.open + "。入れるまで、範囲内とも超えるとも言いません。", {}, true};
  if (!(limit.percent > 0))
    return PermitCheck{item, "未入力", "都市計画で定めた建蔽率（指定建蔽率）を計画概要に入れると、計画の建蔽率と比べます。", {}, true};
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (geometry && geometry->areaMm2 > 0 && areaTable(document).buildingKnown && otherSiteBuildings(document).known) {
    if (!setbackNotTaken(*site)) {  // docs/406 その 46, E: within it is said too
      if (!coverageExceeded(document).empty()) return std::nullopt;
      const double planned = permitRatioPercent(document, areaTable(document).buildingArea + otherSiteBuildings(document).buildingMm2, geometry->areaMm2);
      return PermitCheck{item, "参考値内", "計画の建蔽率 " + permitRatioText(planned) + " ≦ " +
                                               (limit.relieved ? "緩和などの後の限度 " : !limit.straddle.empty() ? "限度 " : "指定建蔽率 ") + ratioLimitText(limit.percent) + " %。" +
                                               (limit.straddle.empty() ? oneZoneWords(document) : "\n" + limit.straddle), {}, false};
    }
    return PermitCheck{item, "要確認", "2項道路の幅員が未入力なので、敷地面積から後退の部分を引けません。限度 " + ratioLimitText(limit.percent) +
                                           " % の範囲内とは言えません。", {}, true};
  }
  return PermitCheck{item, "要確認", "限度 " + ratioLimitText(limit.percent) +
                                         " %。計画の建蔽率は出せません（敷地の境界・面積の表の建築面積・同一敷地の他の建築物）。", {}, true};
}

std::optional<PermitCheck> lowRiseHeightCheck(const Document& document) {
  const std::string item = "高さの限度（法第55条）";
  if (!lowRiseResidentialZone(siteHeightConditions(document).zone)) {
    if (const StraddledZones zones = straddledZones(document); zones.two && lowRiseResidentialZone(zones.zone[1]))  // lane wronganswer1
      return PermitCheck{item, "要確認", "敷地の一部が" + zoneNameOf(zones.zone[1]) + "です。その部分に建つ所の高さは、都市計画で定めた 10 m 又は 12 m が限度です（法第55条第1項）。"
                                         "建物のどこがその部分に掛かるかは見ていません。", {}, true};
    return std::nullopt;
  }
  const std::string law = "\n建築基準法 第55条第1項：低層住居専用地域・田園住居地域では、都市計画で定めた 10 m 又は 12 m を超えられません"
                          "（同条第2項〜第4項の認定・許可は見ていない）。";
  const auto given = projectOutline(document);
  double limit = 0;
  try {
    if (const auto it = given.find("height_limit"); it != given.end() && !it->second.empty()) limit = std::stod(it->second) * 1000.0;
  } catch (...) {
  }
  if (!(limit > 0))
    return PermitCheck{item, "未入力", "都市計画で定めた高さの限度（10 m か 12 m）を計画概要に入れると、建物の高さと比べます。" + law, {}, true};
  const ShadowMeasure m = shadowMeasure(document);
  if (!m.known || !m.heightMm)
    return PermitCheck{item, "未評価", "建物の高さを測れないので、限度 " + grouped(limit) + " mm と比べられません。" + law, {}, true};
  std::vector<ObjectId> targets;
  if (!m.heightPart.empty()) targets.push_back(m.heightPart);
  if (*m.heightMm > limit + kLimitAgreementMm)
    return PermitCheck{item, "規定外", "建物の高さ " + besideLimitMm(*m.heightMm, limit, true) + " mm（" + m.groundName + "から）＞ 限度 " + grouped(limit) +
                                           " mm。屋上部分・棟飾の不算入（令第2条第1項第6号）は見ていないので、高い側で比べました。" + law, targets, true};
  if (m.groundUnknown)
    return PermitCheck{item, "要確認", "地盤面が決まりません：GL のレベルか、建物の接地外周・高さを入れます。" + law, targets, true};
  if (*m.mostHeightMm() > limit + kLimitAgreementMm)
    return PermitCheck{item, "要確認", "隠している部分か、いちばん低い地面・GL まで見ると高さは " + besideLimitMm(*m.mostHeightMm(), limit, true) +
                                           " mm で、限度 " + grouped(limit) + " mm を超えます。隠している部分を表示し、地盤面を確かめます。" + law, targets, true};
  return PermitCheck{item, "参考値内", "建物の高さ " + besideLimitMm(*m.mostHeightMm(), limit, false) + " mm（" + m.groundName + "から）≦ 限度 " + grouped(limit) + " mm。" + law, {}, false};
}

std::vector<std::vector<std::string>> zoningOutlineRows(const Document& document, std::optional<double> coveragePercent,
                                                         std::optional<double> floorAreaRatioPercent) {
  // Kept to a few rows (two values in a row, short notes): the 計画概要 stays on one sheet.
  std::vector<std::vector<std::string>> rows;
  const auto given = projectOutline(document);
  const auto value = [&](const char* key) { return given.count(key) ? given.at(key) : std::string(); };
  const std::string missing = "未入力";
  const auto conditions = siteHeightConditions(document);
  std::string district = conditions.district.empty() ? missing : conditions.district;
  for (const auto& [code, name] : heightDistrictChoices())
    if (code == conditions.district) district = name;
  if (conditions.district == "none") district = "指定なし";
  // Lane persona4 (F-07): the 用途地域 of the 高さ制限の条件 (the heights are measured by it), else the 計画概要's; told when the two
  // differ (A-02 read 「未入力」 with no place to give it but the heights' conditions).
  const std::string outlineZone = value("use_district");
  const std::string zone = conditions.zone.empty() ? outlineZone : conditions.zone;
  std::string zoneNote = "高さ制限の条件・入力した項目";
  const StraddledZones zones = straddledZones(document);  // lane wronganswer1
  if (!conditions.zone.empty() && !outlineZone.empty() && outlineZone != conditions.zone)
    zoneNote += "。要確認：計画概要の用途地域（" + zoneNameOf(outlineZone) + "）と違います（高さ制限の条件の物を書いています）";
  rows.push_back({"用途地域・高度地区・風致",
                  (zone.empty() ? missing : zoneNameOf(zone)) +
                      (zones.two ? "・" + (zones.zone[1].empty() ? missing : zoneNameOf(zones.zone[1])) + "（またがる）" : std::string()) + "／" + district + "／" +
                      (value("scenic_district").empty() ? missing : value("scenic_district")),
                  zoneNote});
  // 指定建蔽率・容積率 (the 容積率 also from the 日影規制's conditions when not given here), with the site's as 参考.
  // Lane draftfix (製図レビュー A-6): the plan's ratios in the content with the designated ones (27.64 % ≦ 60 %), as the
  // 申請書 and the area tables write them: the content read 「未入力／未入力」 with the plan's ratios only in the note as 参考.
  // A designated value not given reads 「（指定 未入力）」 and the note says where it is entered. One row, its cells no
  // wider than the others' (a wider one split the 計画概要 onto two sheets).
  {
    std::string coverage = value("designated_coverage"), far = value("designated_far");
    const CoverageLimit covered = coverageLimit(document);  // lane houses3 (家 C-4)
    if (covered.relieved || (!covered.straddle.empty() && covered.open.empty())) coverage = ratioLimitText(covered.percent);
    if (zones.two && zones.open.empty()) far = ratioLimitText(zones.farPercent);
    const ShadowConditions shadow = shadowConditions(document);
    if (far.empty() && shadow.farPercent > 0) far = std::to_string(shadow.farPercent);
    // Lane persona4: the 容積率 compared with the smaller of the 指定 and 法第52条第2項's (the 前面道路's width).
    const RoadFloorAreaRatio road = roadFloorAreaRatio(document);
    bool byRoad = false;
    if (road.applies && !far.empty()) {
      double l = 0;
      try {
        l = std::stod(far);
      } catch (...) {
      }
      if (l > 0 && road.percent < l - 1e-9) {
        far = ratioLimitText(road.percent);  // lane lawaudit1: as it is (218.8 %), not rounded up to 219 %
        byRoad = true;
      }
    }
    // Lane lawsafe1: the limit (or the site's area) not worked out: no 「≦」 against the 指定.
    const bool roadOpen = (!road.known || road.lengthOpen) && !far.empty();
    const auto& site = document.settings().siteBoundary;
    const bool siteOpen = site && setbackNotTaken(*site);
    const auto cell = [&](const std::string& limit, std::optional<double> actual, const char* word, bool open) {
      double l = 0;
      try {
        l = limit.empty() ? 0 : std::stod(limit);
      } catch (...) {
      }
      const std::string plan = actual ? fixed(*actual, 2) + " %" : "未計算";
      if (limit.empty()) return plan + "（" + word + " " + missing + "）";
      const std::string designated = (l > 0 ? ratioLimitText(l) : limit) + " %";
      if (!actual || !(l > 0) || (open && *actual <= l + 1e-9)) return plan + "（" + word + " " + designated + "）";
      return plan + (*actual <= l + 1e-9 ? " ≦ " : " ＞ ") + designated;
    };
    std::string basis = coverage.empty() || far.empty() ? "指定は未入力：計画概要に入れる"
                        : !coveragePercent || !floorAreaRatioPercent ? "未計算：敷地の境界・面積の表から出せない"
                                                                     : "面積 ÷ 敷地面積（参考。緩和は見ていない）";
    // Short (a wider cell splits the 計画概要 onto two sheets): the 号 and the figures are on the stage's row 「容積率（前面道路の
    // 幅員：法第52条第2項）」; here only that the limit is the road's when it is the smaller.
    if (byRoad && coveragePercent && floorAreaRatioPercent) basis = "面積 ÷ 敷地面積。容積率の限度は法第52条第2項（道路の幅員）";
    else if (byRoad) basis += "。容積率の限度は法第52条第2項（道路の幅員）";
    if (covered.relieved) basis += "。建蔽率の限度は緩和後（申請書の値）";
    if (zones.two) basis += zones.open.empty() ? "。限度は用途地域ごとの面積の割合（法第52条第7項・第53条第2項）" : "。要確認：2 つの用途地域にまたがる限度が出せない（面積・指定の値）";
    if (byRoad && !road.otherReading.empty()) basis += "。要確認：道路の数え方";  // lane codereview3: the 「道路」 row says which
    if (roadOpen && zones.open.empty()) basis += "。要確認：前面道路による容積率の限度（法第52条第2項）が定まらない";
    if (siteOpen) basis += "。要確認：2項道路の幅員が無く、敷地面積から後退部分を引いていない";
    rows.push_back({"建蔽率／容積率（計画と指定）",
                    cell(coverage, coveragePercent, covered.relieved || (zones.two && zones.open.empty()) ? "限度" : "指定", siteOpen || !covered.open.empty()) + "／" +
                        cell(far, floorAreaRatioPercent, byRoad || (zones.two && zones.open.empty()) ? "限度" : "指定", siteOpen || roadOpen), basis});
  }
  const ShadowRegulationResult shadow = shadowRegulationCheck(document);
  const ShadowMeasure& m = shadow.measure;
  // 法第55条 (10 m / 12 m) and 法第54条 (1.0 m / 1.5 m): the low-rise zones' city plan values.
  {
    const WallSetbackResult setback = wallSetbackCheck(document);
    const bool low = lowRiseResidentialZone(conditions.zone);
    const std::string height = conditions.zone.empty() ? missing : !low ? "―" : value("height_limit").empty() ? missing : value("height_limit") + " m";
    const std::string wall = conditions.zone.empty()                                ? missing
                             : !low                                                 ? "―"
                             : setback.applies                                      ? fixed(setback.limitMm / 1000.0, 1) + " m"
                             : setback.state == "対象外" && !setback.limitText.empty() ? "定めなし"
                                                                                    : missing;
    std::string shadowText = shadow.result.empty() ? missing : shadow.result;
    if (shadow.result == "対象" && prefectureOrdinanceOf(document).region) shadowText += "（市町村の条例は未確認）";  // docs/lanes/ordinance2.md §7
    std::string note = conditions.zone.empty() ? "用途地域を入れると、掛かるか分かります"
                       : !low ? "高さの限度・後退は掛からない用途地域"
                              : "入力した項目。外壁の後退：" + setback.state;
    if (low && !value("height_limit").empty() && m.known && m.heightMm) {
      double limit = 0;
      try {
        limit = std::stod(value("height_limit")) * 1000.0;
      } catch (...) {
      }
      // Lane lawsafe1: no 「≦」 while the ground is not known, or a lower ground or a hidden part may bring it over.
      if (limit > 0 && *m.heightMm <= limit + kLimitAgreementMm && (m.groundUnknown || *m.mostHeightMm() > limit + kLimitAgreementMm)) note += "。高さ 要確認（地盤面・隠した部分）";
      else if (limit > 0) note += std::string("。高さ ") + (*m.heightMm <= limit + kLimitAgreementMm ? "≦" : "＞") + " 限度";
    }
    if (shadow.result == "対象" && shadow.planeM > 0) note += "。日影の測定面 " + fixed(shadow.planeM, 1) + " m";
    rows.push_back({"高さの限度・外壁後退・日影", height + "／" + wall + "／" + shadowText, note});
  }
  // The legal heights from the 地盤面 (as the 日影規制 measures them, ShadowRegulation.h).
  rows.push_back({"最高の高さ・軒の高さ",
                  m.known ? (m.heightMm ? fixed(*m.heightMm / 1000.0, 3) + " m" : missing) + "／" +
                                (m.eaveMm ? fixed(*m.eaveMm / 1000.0, 3) + " m" : missing)
                          : std::string("未評価"),
                  (m.groundName.empty() ? std::string("地盤面") : m.groundName) + "から（参考）" +
                      (m.highWallMm ? "。片流れの高い側の壁の上端は " + fixed(*m.highWallMm / 1000.0, 3) + " m（軒の高さをその側で測るかは要確認）"
                                    : std::string())});
  return rows;
}

std::string supplyOutlineText(const Document& document) {
  const auto given = projectOutline(document);
  std::string supply;
  for (const auto& [key, label] : {std::pair{"supply_water", "給水"}, {"supply_hot_water", "給湯"},
                                   {"supply_drainage", "排水"}, {"supply_gas", "ガス"}})
    if (given.count(key)) supply += (supply.empty() ? "" : "　") + std::string(label) + "：" + given.at(key);
  return supply.empty() ? supply : "設備概要（入力した項目）　" + supply;
}

}  // namespace sbr::doc
