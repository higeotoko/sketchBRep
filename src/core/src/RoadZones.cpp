// docs/lanes/height2.md (A4-3 の (2)): the zones of 令132条 (and 令134条2項) on a site with two or more front roads.
// See RoadZones.h.
#include "sbr/doc/RoadZones.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Zoning.h"  // lane twozones1
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {

using Polygon = std::vector<gp_Pnt>;

std::string metres(double mm, int digits = 1) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, mm / 1000.0);
  return b;
}

double area(const Polygon& p) {
  double twice = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt& a = p[i];
    const gp_Pnt& b = p[(i + 1) % p.size()];
    twice += a.X() * b.Y() - b.X() * a.Y();
  }
  return twice / 2;
}

bool inside(const Polygon& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const double xi = poly[i].X(), yi = poly[i].Y(), xj = poly[j].X(), yj = poly[j].Y();
    if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}

// Keeps the part where f >= 0 (Sutherland-Hodgman against one half-plane).
Polygon clip(const Polygon& poly, const std::function<double(const gp_Pnt&)>& f) {
  Polygon out;
  if (poly.empty()) return out;
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const gp_Pnt& a = poly[i];
    const gp_Pnt& b = poly[(i + 1) % poly.size()];
    const double fa = f(a), fb = f(b);
    if (fa >= 0) out.push_back(a);
    if ((fa >= 0) != (fb >= 0)) {
      const double t = fa / (fa - fb);
      out.emplace_back(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t, a.Z() + (b.Z() - a.Z()) * t);
    }
  }
  if (out.size() < 3 || std::abs(area(out)) < 1.0) out.clear();
  return out;
}

// The compass word of the side the road is on (its outward direction), by the true north when given.
std::string sideOf(const Document& document, const gp_Dir& inward) {
  const double x = -inward.X(), y = -inward.Y();
  double bearing = std::atan2(x, y) * 180.0 / M_PI;  // clockwise from the model's +Y
  if (document.settings().siteNorth) bearing -= document.settings().siteNorth->angle;
  bearing = std::fmod(bearing + 720.0, 360.0);
  static const char* names[] = {"北", "北東", "東", "南東", "南", "南西", "西", "北西"};
  return names[static_cast<int>(std::floor((bearing + 22.5) / 45.0)) % 8];
}

const HeightStudyRoad* studyRoad(const HeightLimitStudy& study, std::size_t index) {
  for (const auto& r : study.roads)
    if (r.road == index) return &r;
  return nullptr;
}

}  // namespace

double RoadZoneRoad::station(const gp_Pnt& p) const {
  return (p.X() - origin.X()) * inward.X() + (p.Y() - origin.Y()) * inward.Y();
}

RoadSurface roadSurfaceOf(const Document& document, const SiteRoad& road) {
  RoadSurface out;
  out.zMm = road.surfaceZ;
  const auto& site = document.settings().siteBoundary;
  if (!site) return out;
  const auto study = savedHeightStudy(document);
  if (!study) return out;
  if (site->road && *site->road == road) {
    if (study->road && study->road->range.roadWidthMm > 0 && study->road->slope > 0)
      out.startZMm = study->road->edgeHeightMm - study->road->range.roadWidthMm * study->road->slope;
  } else {
    for (std::size_t i = 0; i < site->otherRoads.size(); ++i)
      if (site->otherRoads[i] == road)
        if (const HeightStudyRoad* given = studyRoad(*study, i + 1)) out.startZMm = given->roadZMm;
  }
  if (!out.zMm && out.startZMm && study->groundZMm - *out.startZMm <= 1000.0 + 1e-6) {
    out.zMm = out.startZMm;
    out.fromStudy = true;
  }
  return out;
}

std::string roadSurfaceIssue(const Document& document, const SiteRoad& road) {
  const RoadSurface surface = roadSurfaceOf(document, road);
  if (!surface.zMm) return "路面の中心の高さ 未入力（道路・接道情報で入れます。配置図の高低差と断面図に書く値）";
  if (surface.fromStudy || !surface.startZMm) return {};
  const auto study = savedHeightStudy(document);
  if (!study) return {};
  // 令135条の2第1項: a site 1 m or more over the road: the start lifted by half of (the difference − 1 m).
  const double start = *surface.zMm + std::max(0.0, (study->groundZMm - *surface.zMm - 1000.0) / 2.0);
  if (std::abs(start - *surface.startZMm) <= 1.0) return {};
  char text[256];
  std::snprintf(text, sizeof text, "路面の中心の高さ Z %.0f mm から出る道路斜線の起点は Z %.0f mm、高さの検討は Z %.0f mm（食い違い）",
                *surface.zMm, start, *surface.startZMm);
  return text;
}

std::array<int, 3> roadZoneColor(std::size_t index) {
  static const std::array<int, 3> colors[] = {{86, 140, 214}, {232, 150, 60}, {92, 172, 102}, {170, 110, 190}, {200, 90, 90}};
  return colors[index % 5];
}

bool siteHasTwoRoads(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  return site && !site->otherRoads.empty();
}

double roadZoneLimitZ(const RoadZoning& zoning, const RoadZoneUse& use, const gp_Pnt& p) {
  const RoadZoneRoad& r = zoning.roads[use.road];
  return r.roadZMm + zoning.slope * (r.station(p) + use.widthMm + use.parkMm + r.setbackMm);
}

std::array<double, 2> roadZoneBand(const RoadZoning& zoning, const RoadZoneUse& use) {
  const RoadZoneRoad& r = zoning.roads[use.road];
  const double from = -(use.widthMm + use.parkMm + r.setbackMm);
  return {from, from + zoning.applicationMm};
}

Result<RoadZoning> roadZoning(const Document& document, const HeightLimitStudy& study) {
  using R = Result<RoadZoning>;
  const auto& site = document.settings().siteBoundary;
  if (!site || site->otherRoads.empty()) return R::failure("敷地の道路は 1 本です");
  if (!site->road) return R::failure("最初の道路（前面道路）が未登録です");
  if (!study.road) return R::failure("高さの検討に道路斜線がありません");
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return R::failure(geometry.error());
  if (!document.siteRoadsOnOutline(*geometry)) return R::failure("道路の辺が敷地境界と合いません（道路側境界を再指定）");
  RoadZoning z;
  z.slope = study.road->slope;
  z.applicationMm = study.road->range.applicationDistanceMm;
  z.siteZ = geometry->vertices.front().Z();
  Polygon outline;
  for (const gp_Pnt& p : geometry->vertices) outline.emplace_back(p.X(), p.Y(), z.siteZ);
  const double firstRoadZ = study.road->edgeHeightMm - study.road->range.roadWidthMm * study.road->slope;
  std::vector<std::string> missing;
  for (const SiteRoadEdge& e : document.siteRoadEdges(*geometry)) {
    RoadZoneRoad r;
    r.index = e.first ? 0 : static_cast<std::size_t>(e.road - site->otherRoads.data()) + 1;
    r.kind = e.road->kind;
    r.edge = e.edge;
    r.origin = gp_Pnt(e.edge[0].X(), e.edge[0].Y(), z.siteZ);
    const gp_Vec along(e.edge[1].X() - e.edge[0].X(), e.edge[1].Y() - e.edge[0].Y(), 0);
    if (along.Magnitude() < 1.0) return R::failure("道路の辺の長さがありません");
    gp_Dir n(-along.Y(), along.X(), 0);
    const gp_Pnt mid((e.edge[0].X() + e.edge[1].X()) / 2 + n.X() * 10, (e.edge[0].Y() + e.edge[1].Y()) / 2 + n.Y() * 10, 0);
    if (!inside(outline, mid.X(), mid.Y())) n.Reverse();
    r.inward = n;
    const HeightStudyRoad* given = studyRoad(study, r.index);
    if (r.index == 0) {
      r.widthMm = study.road->range.roadWidthMm;  // the study's figure, as the one-road slant
      r.roadZMm = firstRoadZ;
      r.roadZGiven = true;
      r.setbackMm = study.road->range.buildingSetbackMm;
    } else {
      r.widthMm = e.road->widthMm;
      r.roadZMm = given && given->roadZMm ? *given->roadZMm : firstRoadZ;
      r.roadZGiven = given && given->roadZMm;
      r.setbackMm = given ? given->setbackMm : 0.0;
    }
    r.parkMm = given ? given->parkMm : 0.0;
    if (!(r.widthMm > 0)) missing.push_back("道路" + std::to_string(r.index + 1) + "の幅員");
    z.roads.push_back(std::move(r));
  }
  if (!missing.empty()) {
    std::string t;
    for (const auto& m : missing) t += (t.empty() ? "" : "・") + m;
    return R::failure(t + "が未入力です（申請 › 敷地・配置図 › 道路・接道情報で入れます）");
  }
  std::sort(z.roads.begin(), z.roads.end(), [](const auto& a, const auto& b) { return a.index < b.index; });
  for (std::size_t i = 0; i < z.roads.size(); ++i) {
    RoadZoneRoad& r = z.roads[i];
    r.name = "道路" + std::to_string(r.index + 1) + "（" + sideOf(document, r.inward) + "）";
  }
  const std::size_t n = z.roads.size();

  // The reference road: the widest (令132条1項), or under 令134条2項 the one with a park across (the widest such).
  std::size_t ref = 0;
  for (std::size_t i = 1; i < n; ++i)
    if (z.roads[i].widthMm > z.roads[ref].widthMm + 1e-6) ref = i;
  for (std::size_t i = 0; i < n; ++i)
    if (i != ref && std::abs(z.roads[i].widthMm - z.roads[ref].widthMm) < 1e-6)
      z.reviews.push_back("幅員の最大な道路が 2 本あります（" + z.roads[ref].name + "・" + z.roads[i].name +
                          "）。第1項の区域は " + z.roads[ref].name + " から測りました（両方から測る読み方もあり、要確認）");
  bool park = false;
  if (study.park134) {
    std::optional<std::size_t> p;
    for (std::size_t i = 0; i < n; ++i)
      if (z.roads[i].parkMm > 0 && (!p || z.roads[i].widthMm + z.roads[i].parkMm > z.roads[*p].widthMm + z.roads[*p].parkMm)) p = i;
    if (p) {
      park = true;
      ref = *p;
      z.reviews.push_back("令134条2項：区域の幅を「公園などの反対側の境界線から敷地側の道路境界線まで（幅員＋公園などの幅）」の 2 倍（35 m 以内）で取りました（本文の「当該前面道路の境界線」の読み方は要確認）");
    } else {
      z.reviews.push_back("令134条2項を使うとしましたが、反対側に公園・水面などがある道路がありません（令132条で見ています）");
    }
  }
  z.park134 = park;
  z.reference = ref;
  if (n >= 3)
    z.reviews.push_back("道路が 3 本以上：「その他の前面道路の中心線から 10 m を超える区域」を、その他の道路の全部から 10 m を超える区域と読みました（要確認）");
  for (const auto& r : z.roads)
    if (r.index > 0 && !r.roadZGiven)
      z.reviews.push_back(r.name + "の路面の中心の高さを、道路1 と同じとみなしました（違う時は入れます：令135条の2）");
  const RoadZoneRoad& refRoad = z.roads[ref];
  const double refWidth = refRoad.widthMm, refPark = park ? refRoad.parkMm : 0.0;
  const double refReach = std::min(2.0 * (refWidth + refPark), 35000.0);
  // 令132条2項: 2 x the width (under 4 m: 10 m - width / 2), and 35 m.
  const auto reach2 = [](double w) { return std::min(w < 4000.0 ? 10000.0 - w / 2 : 2.0 * w, 35000.0); };
  const auto centreReach = [](const RoadZoneRoad& r) { return 10000.0 - r.widthMm / 2; };  // centre line 10 m

  // Every line, then each leaf of the cut with which side of every line it is on.
  struct Line {
    std::size_t road;
    double at;
  };
  std::vector<Line> lines;
  const auto addLine = [&](std::size_t road, double at) {
    for (const Line& l : lines)
      if (l.road == road && std::abs(l.at - at) < 1e-6) return;
    lines.push_back({road, at});
  };
  addLine(ref, refReach);
  for (std::size_t i = 0; i < n; ++i) {
    if (i != ref) addLine(i, centreReach(z.roads[i]));
    addLine(i, reach2(z.roads[i].widthMm));
  }
  struct Leaf {
    Polygon plan;
    std::vector<RoadZoneHalf> halves;
  };
  std::vector<Leaf> leaves{{outline, {}}};
  for (const Line& l : lines) {
    std::vector<Leaf> next;
    const RoadZoneRoad& r = z.roads[l.road];
    for (const Leaf& leaf : leaves) {
      Polygon within = clip(leaf.plan, [&](const gp_Pnt& p) { return l.at - r.station(p); });
      Polygon beyond = clip(leaf.plan, [&](const gp_Pnt& p) { return r.station(p) - l.at; });
      if (!within.empty()) {
        Leaf a{std::move(within), leaf.halves};
        a.halves.push_back({l.road, l.at, true});
        next.push_back(std::move(a));
      }
      if (!beyond.empty()) {
        Leaf b{std::move(beyond), leaf.halves};
        b.halves.push_back({l.road, l.at, false});
        next.push_back(std::move(b));
      }
    }
    leaves = std::move(next);
  }
  const auto isWithin = [](const Leaf& leaf, std::size_t road, double at) {
    for (const auto& h : leaf.halves)
      if (h.road == road && std::abs(h.atMm - at) < 1e-6) return h.within;
    return false;
  };
  bool nearMany = false;
  for (Leaf& leaf : leaves) {
    RoadZonePiece piece;
    piece.halves = leaf.halves;
    piece.plan = leaf.plan;
    piece.areaMm2 = std::abs(area(leaf.plan));
    bool allFar = true;
    for (std::size_t i = 0; i < n; ++i)
      if (i != ref && isWithin(leaf, i, centreReach(z.roads[i]))) allFar = false;
    if (isWithin(leaf, ref, refReach) || allFar) {
      piece.article = 1;  // every road at the reference road's width (and park, 令134条2項)
      for (std::size_t i = 0; i < n; ++i) piece.uses.push_back({i, refWidth, park ? refPark : z.roads[i].parkMm});
    } else {
      std::vector<std::size_t> near2;
      for (std::size_t i = 0; i < n; ++i)
        if (isWithin(leaf, i, reach2(z.roads[i].widthMm))) near2.push_back(i);
      if (near2.size() >= 2) {
        piece.article = 2;  // only these roads, the narrower at the widest of them
        double w = 0;
        for (std::size_t i : near2) w = std::max(w, z.roads[i].widthMm);
        for (std::size_t i : near2) piece.uses.push_back({i, w, z.roads[i].parkMm});
      } else {
        piece.article = 3;  // the road it is on (its centre line within 10 m), at its own width
        for (std::size_t i = 0; i < n; ++i)
          if (i != ref && isWithin(leaf, i, centreReach(z.roads[i]))) piece.uses.push_back({i, z.roads[i].widthMm, z.roads[i].parkMm});
        nearMany |= piece.uses.size() > 1;
      }
    }
    z.pieces.push_back(std::move(piece));
  }
  if (nearMany)
    z.reviews.push_back("第3項の区域で「その接する前面道路」が 2 本以上になりました。中心線から 10 m 以内の道路を全部使っています（要確認）");

  // The areas for the person: the same article and roads (and widths) together, named A, B, C ... in that order.
  const auto key = [](const RoadZonePiece& p) {
    std::string k = std::to_string(p.article);
    for (const auto& u : p.uses) k += "|" + std::to_string(u.road) + ":" + std::to_string(std::llround(u.widthMm)) + ":" + std::to_string(std::llround(u.parkMm));
    return k;
  };
  std::map<std::string, std::size_t> byKey;
  for (const RoadZonePiece& p : z.pieces) {
    const std::string k = key(p);
    auto it = byKey.find(k);
    if (it == byKey.end()) {
      RoadZoneArea a;
      a.article = p.article;
      std::string uses;
      for (const auto& u : p.uses) {
        const RoadZoneRoad& r = z.roads[u.road];
        uses += (uses.empty() ? "" : "・") + r.name + " " + metres(u.widthMm) + " m";
        if (std::abs(u.widthMm - r.widthMm) > 1e-6) uses += "（" + metres(r.widthMm) + " m を広い方の幅員とみなす）";
        if (u.parkMm > 0) uses += "＋公園など " + metres(u.parkMm) + " m";
      }
      a.uses = uses;
      it = byKey.emplace(k, z.areas.size()).first;
      z.areas.push_back(std::move(a));
    }
    RoadZoneArea& a = z.areas[it->second];
    a.plans.push_back(p.plan);
    a.areaMm2 += p.areaMm2;
  }
  std::stable_sort(z.areas.begin(), z.areas.end(), [](const auto& a, const auto& b) { return a.article < b.article; });
  for (std::size_t i = 0; i < z.areas.size(); ++i) {
    RoadZoneArea& a = z.areas[i];
    const std::string law = a.article == 1 ? (park ? "令134条2項" : "令132条1項") : a.article == 2 ? "令132条2項" : "令132条3項";
    a.name = std::string("区域") + static_cast<char>('A' + std::min<std::size_t>(i, 25)) + "（" + law + "）";
    // The label at the biggest piece's centre (its plan's average point, moved inside when it falls out).
    const Polygon* biggest = &a.plans.front();
    for (const auto& p : a.plans)
      if (std::abs(area(p)) > std::abs(area(*biggest))) biggest = &p;
    double cx = 0, cy = 0, a6 = 0;
    for (std::size_t k = 0; k < biggest->size(); ++k) {
      const gp_Pnt& p = (*biggest)[k];
      const gp_Pnt& q = (*biggest)[(k + 1) % biggest->size()];
      const double c = p.X() * q.Y() - q.X() * p.Y();
      cx += (p.X() + q.X()) * c;
      cy += (p.Y() + q.Y()) * c;
      a6 += c;
    }
    a.label = std::abs(a6) > 1e-9 ? gp_Pnt(cx / (3 * a6), cy / (3 * a6), z.siteZ) : biggest->front();
  }
  // The lines between zones, for the drawings: along each cut line, the stretches where the zones on its two sides
  // differ (a line that only cuts a zone in pieces is not drawn).
  const auto areaAt = [&](double x, double y) -> int {
    for (std::size_t i = 0; i < z.areas.size(); ++i)
      for (const auto& plan : z.areas[i].plans)
        if (inside(plan, x, y)) return static_cast<int>(i);
    return -1;
  };
  for (const Line& l : lines) {
    const RoadZoneRoad& r = z.roads[l.road];
    const gp_Dir along(-r.inward.Y(), r.inward.X(), 0);
    double lo = 1e300, hi = -1e300;
    bool crosses = false;
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const gp_Pnt& a = outline[i];
      const gp_Pnt& b = outline[(i + 1) % outline.size()];
      const double fa = r.station(a) - l.at, fb = r.station(b) - l.at;
      if ((fa > 0) == (fb > 0) || std::abs(fa - fb) < 1e-9) continue;
      const double t = fa / (fa - fb);
      const gp_Pnt x(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t, z.siteZ);
      const double s = (x.X() - r.origin.X()) * along.X() + (x.Y() - r.origin.Y()) * along.Y();
      lo = std::min(lo, s);
      hi = std::max(hi, s);
      crosses = true;
    }
    if (!crosses || hi - lo < 1.0) continue;
    const gp_Pnt base(r.origin.X() + r.inward.X() * l.at, r.origin.Y() + r.inward.Y() * l.at, z.siteZ);
    const int steps = 400;
    std::optional<double> runFrom;
    const auto close = [&](double to) {
      if (runFrom && to - *runFrom > 1.0)
        z.lines.push_back({gp_Pnt(base.X() + along.X() * *runFrom, base.Y() + along.Y() * *runFrom, z.siteZ),
                           gp_Pnt(base.X() + along.X() * to, base.Y() + along.Y() * to, z.siteZ)});
      runFrom.reset();
    };
    for (int k = 0; k <= steps; ++k) {
      const double s = lo + (hi - lo) * k / steps;
      const double x = base.X() + along.X() * s, y = base.Y() + along.Y() * s;
      const int a = areaAt(x - r.inward.X() * 5, y - r.inward.Y() * 5), b = areaAt(x + r.inward.X() * 5, y + r.inward.Y() * 5);
      const bool between = a >= 0 && b >= 0 && a != b;
      if (between && !runFrom) runFrom = s;
      if (!between && runFrom) close(s);
    }
    close(hi);
  }
  return z;
}

std::optional<RoadZoning> savedRoadZoning(const Document& document) {
  if (!siteHasTwoRoads(document)) return std::nullopt;
  const auto study = savedHeightStudy(document);
  if (!study) return std::nullopt;
  auto zoning = roadZoning(document, *study);
  if (!zoning) return std::nullopt;
  return std::move(zoning.value());
}

namespace {
// Lane lawsafe1 (法56条2項): a part's horizontal distance to the road's boundary (the edge itself, not its line): the distance to a
// wall standing on the edge over the part's whole height. None: not measured.
std::optional<double> distanceToRoadEdge(const TopoDS_Shape& part, const std::array<gp_Pnt, 2>& edge) {
  try {
    const Bnd_Box box = geom::exactBounds(part);
    if (box.IsVoid() || box.IsOpen()) return std::nullopt;
    const double lo = box.CornerMin().Z() - 1.0, hi = box.CornerMax().Z() + 1.0;
    BRepBuilderAPI_MakePolygon wire(gp_Pnt(edge[0].X(), edge[0].Y(), lo), gp_Pnt(edge[1].X(), edge[1].Y(), lo),
                                    gp_Pnt(edge[1].X(), edge[1].Y(), hi), gp_Pnt(edge[0].X(), edge[0].Y(), hi), Standard_True);
    if (!wire.IsDone()) return std::nullopt;
    BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
    if (!face.IsDone()) return std::nullopt;
    const BRepExtrema_DistShapeShape d(part, face.Face());
    if (!d.IsDone()) return std::nullopt;
    return d.Value();
  } catch (const Standard_Failure&) {
    return std::nullopt;
  }
}

PermitCheck roadZonesRow(const Document& document, const std::optional<HeightLimitStudy>& study, const CombinedHeightComparison* comparison) {
  const auto& site = document.settings().siteBoundary;
  std::string roads;
  if (site) {
    const auto line = [&](const SiteRoad& r, std::size_t i) {
      roads += "\n・道路" + std::to_string(i + 1) + "　" + (r.kind.empty() ? std::string("種別未入力") : r.kind) + "　幅員 " +
               (r.widthMm > 0 ? metres(r.widthMm, 2) + " m" : std::string("未入力"));
    };
    if (site->road) line(*site->road, 0);
    for (std::size_t i = 0; i < site->otherRoads.size(); ++i) line(site->otherRoads[i], i + 1);
  }
  const std::string law = std::string("\n根拠　建築基準法施行令 第132条・第134条、建築基準法 第56条第1項第1号・第2項（e-Gov、") +
                          kRoadZonesLawCheckedOn + " 確認）";
  if (!study)  // docs/lanes/heightstale.md: the stored study is for other roads (or another site)
    if (const auto status = heightStudyStatus(document); status.stale())
      return {kRoadZonesCheckItem, "条件変更", status.issue + roads + law, {}, true};
  if (!study || !study->road)
    return {kRoadZonesCheckItem, "未入力",
            "この敷地は道路 " + std::to_string(site ? site->otherRoads.size() + 1 : 0) +
                " 本に接します。高さの検討（合成する条件）で道路斜線の値を入れると、令132条の区域に分けて道路ごとの斜線を回し、いちばん低い物で照らします。" +
                roads + law,
            {}, true};
  const auto zoning = roadZoning(document, *study);
  if (!zoning)
    return {kRoadZonesCheckItem, "未入力", "区域に分けられません：" + zoning.error() + "。" + roads + law, {}, true};
  std::string details = "敷地を " + std::to_string(zoning->areas.size()) + " つの区域に分け、区域ごとに使う道路と幅員で道路斜線を回して、いちばん低い物を取りました" +
                        std::string(zoning->park134 ? "（令134条2項を使う）" : "") + "。";
  for (const auto& a : zoning->areas) details += "\n・" + a.name + "　" + metres(a.areaMm2 / 1000.0, 1) + " ㎡　" + a.uses;
  details += "\n道路ごと　";
  for (std::size_t i = 0; i < zoning->roads.size(); ++i) {
    const auto& r = zoning->roads[i];
    details += (i ? "、" : "") + r.name + " 幅員 " + metres(r.widthMm, 2) + " m・後退 " + metres(r.setbackMm, 2) + " m・路面 " +
               metres(r.roadZMm - zoning->siteZ, 2) + " m（敷地から）" + (r.parkMm > 0 ? "・公園など " + metres(r.parkMm, 2) + " m" : "");
  }
  std::string state = "参考値内";
  std::vector<ObjectId> targets;
  bool attention = !zoning->reviews.empty();
  // Lane lawsafe1: what keeps this row from 参考値内: the hidden parts (not compared) and, of road 2 .., a 後退 given larger than the
  // model's (road 1's: inputDiffers).
  std::vector<std::string> open;
  int hidden = 0;
  std::vector<std::pair<double, std::string>> nearest(zoning->roads.size(), {1e300, std::string()});
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (o.shape.IsNull() || k == o.attributes.end()) continue;
    if (k->second != "wall" && k->second != "roof" && k->second != "balcony" && k->second != "canopy" && k->second != "baywindow") continue;
    if (!document.isVisible(o.id)) {
      ++hidden;
      continue;
    }
    for (std::size_t i = 0; i < zoning->roads.size(); ++i) {
      if (zoning->roads[i].index == 0 || !(zoning->roads[i].setbackMm > 0)) continue;
      const auto d = distanceToRoadEdge(document.worldShape(o), zoning->roads[i].edge);
      if (d && *d < nearest[i].first) nearest[i] = {*d, o.name};
    }
  }
  if (hidden > 0) open.push_back("隠している部分 " + std::to_string(hidden) + " は比べていません。表示して確かめます");
  for (std::size_t i = 0; i < zoning->roads.size(); ++i) {
    const RoadZoneRoad& r = zoning->roads[i];
    if (nearest[i].first < 1e299 && r.setbackMm > nearest[i].first + 0.5)
      open.push_back(r.name + "の建物の後退 " + metres(r.setbackMm, 3) + " m（入力）は、モデルの建物から道路の境界線まで " + metres(nearest[i].first, 3) +
                     " m（" + nearest[i].second + "）より大きい。後退距離を入れ直すか、その部分が除ける物か（令第130条の12）を確かめます");
  }
  if (comparison) {
    int over = 0, unsure = 0;
    std::string lines;
    for (const auto& row : comparison->rows)
      if (row.state.rfind("超過", 0) == 0 && row.controllingSource == HeightLimitSource::Road) {
        ++over;
        targets.push_back(row.id);
        lines += "\n・" + row.name + "　道路斜線を " + (row.excessMm ? metres(*row.excessMm * 1000.0, 0) : std::string("?")) + " mm 超える";
      } else if (row.needsReview || row.state.rfind("超過", 0) == 0) {
        ++unsure;  // lane lawsafe1: another limit controls, or the road's one is not known there
      }
    if (unsure > 0) open.push_back("道路斜線だけでは比べていない部分 " + std::to_string(unsure) + "：「高さ制限との照合」の行を先に直します");
    if (over > 0) {
      state = "超過";
      attention = true;
      details += "\n区域ごとの道路斜線を超える部分 " + std::to_string(over) + "：" + lines;
    } else if (open.empty()) {
      details += "\n区域ごとの道路斜線を超える部分はありません（「高さ制限との照合」の行と同じ合成面）。";
    }
  } else {
    state = "未評価";
    details += "\n建物（壁・屋根）と比べていません。";
  }
  if (!open.empty()) {
    if (state == "参考値内") state = "要確認";
    attention = true;
    for (const auto& t : open) details += "\n要確認：" + t + "。";
  }
  if (!zoning->reviews.empty()) {
    if (state == "参考値内") state = "要確認";
    for (const auto& r : zoning->reviews) details += "\n要確認：" + r;
  }
  details += "\n区域の図は「高さ制限の合成」の 3D と配置図に出ます。" + law;
  return {kRoadZonesCheckItem, state, details, targets, attention};
}
}  // namespace

PermitCheck roadZonesPermitCheck(const Document& document, const std::optional<HeightLimitStudy>& study,
                                 const CombinedHeightComparison* comparison) {
  PermitCheck row = roadZonesRow(document, study, comparison);
  // Lane twozones1: the areas of 令第132条 are told by the 用途地域's slope and distance; the other zone's part is in the comparison only.
  if (row.state == "参考値内" && straddledZones(document).two) {
    row.state = "要確認";
    row.attention = true;
    row.details += "\n要確認：敷地が 2 つの用途地域にまたがります。上の区域は「用途地域」の勾配・適用距離によります（もう一つの部分は「高さ制限との照合」の行）。";
  }
  return row;
}

}  // namespace sbr::doc
