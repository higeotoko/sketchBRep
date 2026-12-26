// Lane tablefix (docs/lanes/tablefix.md 2): the ground of a section or an elevation from the ground the model has: the
// measured heights round the building's contact perimeter (set_site_ground), the ones the 地盤面算出表 is made of. The
// ground line was one level line at the GL, though the table gives other heights where the ground is lower.
//
// Known are the heights on the perimeter only (each edge straight between its two points, as the table reads them):
// - a section: the heights where the cut crosses the perimeter; the ground outside goes on level from there, two parts of
//   the building with the open between them are joined straight; under the building the line is the crossings' height
//   where they are the same, else the GL, with a step at the building's face (nothing says how the ground runs inside);
// - an elevation: the heights along the edges facing the viewer (the nearest one where two lie behind each other), level
//   from the ends.
// Without the datum's model height (Z) the heights cannot be put on the drawing: the GL's line, and a note names the
// missing input. A building moved since the points were confirmed: the same.
#include "DrawingInternal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>

#include "sbr/doc/Document.h"
#include "sbr/doc/GroundLevel.h"

namespace sbr::draw::detail {
namespace {
constexpr double kSame = 1.0;  // mm: heights read as one

struct At {
  double u = 0, z = 0;
};

// The crossings of the cut with the perimeter, left to right.
std::vector<At> crossings(const doc::SiteGroundReport& r, double datumZ, const gp_Ax3& frame) {
  std::vector<At> out;
  const gp_Vec n(frame.Direction()), right(frame.XDirection());
  const std::size_t count = r.vertices.size();
  const auto depth = [&](const gp_Pnt& p) { return gp_Vec(frame.Location(), p).Dot(n); };
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t j = (i + 1) % count;
    const double a = depth(r.vertices[i]), b = depth(r.vertices[j]);
    if ((a >= 0) == (b >= 0)) continue;  // half-open: a corner on the cut is counted once
    const double t = a / (a - b);
    const double u = gp_Vec(frame.Location(), r.vertices[i]).Dot(right) * (1 - t) + gp_Vec(frame.Location(), r.vertices[j]).Dot(right) * t;
    out.push_back({u, datumZ + r.heightsMm[i] * (1 - t) + r.heightsMm[j] * t});
  }
  std::sort(out.begin(), out.end(), [](const At& l, const At& m) { return l.u < m.u; });
  return out;
}

void add(std::vector<gp_Pnt2d>& line, double u, double z) {
  if (!line.empty() && std::abs(line.back().X() - u) < 1e-6 && std::abs(line.back().Y() - z) < 1e-6) return;
  if (line.size() > 1) {  // on the way of the last piece: made longer
    const gp_Pnt2d& a = line[line.size() - 2];
    gp_Pnt2d& b = line.back();
    const double cross = (b.X() - a.X()) * (z - a.Y()) - (b.Y() - a.Y()) * (u - a.X());
    const double way = (b.X() - a.X()) * (u - b.X()) + (b.Y() - a.Y()) * (z - b.Y());
    if (std::abs(cross) < 1e-3 && way >= 0) {
      b = gp_Pnt2d(u, z);
      return;
    }
  }
  line.push_back(gp_Pnt2d(u, z));
}

std::vector<gp_Pnt2d> sectionLine(const std::vector<At>& cut, double glZ, double u0, double u1) {
  std::vector<gp_Pnt2d> line;
  add(line, std::min(u0, cut.front().u), cut.front().z);
  for (std::size_t i = 0; i + 1 < cut.size(); i += 2) {
    const At &in = cut[i], &out = cut[i + 1];
    const double inside = std::abs(in.z - out.z) < kSame ? in.z : glZ;
    add(line, in.u, in.z);  // from the last part's face: straight across the open between
    add(line, in.u, inside);
    add(line, out.u, inside);
    add(line, out.u, out.z);
  }
  add(line, std::max(u1, cut.back().u), cut.back().z);
  return line;
}

std::vector<gp_Pnt2d> elevationLine(const doc::SiteGroundReport& r, double datumZ, const gp_Ax3& frame, double u0, double u1) {
  const gp_Vec n(frame.Direction()), right(frame.XDirection());
  const std::size_t count = r.vertices.size();
  double area = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const gp_Pnt &p = r.vertices[i], &q = r.vertices[(i + 1) % count];
    area += p.X() * q.Y() - q.X() * p.Y();
  }
  struct Edge {
    double ua, ub, za, zb, da, db;  // left to right
  };
  std::vector<Edge> edges;
  std::vector<double> stops;
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t j = (i + 1) % count;
    const gp_Pnt &p = r.vertices[i], &q = r.vertices[j];
    gp_Vec outward(q.Y() - p.Y(), p.X() - q.X(), 0);
    if (area < 0) outward.Reverse();
    if (outward.Dot(n) <= 1e-6 * outward.Magnitude()) continue;  // not facing the viewer
    Edge e{gp_Vec(frame.Location(), p).Dot(right), gp_Vec(frame.Location(), q).Dot(right), datumZ + r.heightsMm[i],
           datumZ + r.heightsMm[j], gp_Vec(frame.Location(), p).Dot(n), gp_Vec(frame.Location(), q).Dot(n)};
    if (std::abs(e.ua - e.ub) < 1e-6) continue;
    if (e.ua > e.ub) std::swap(e.ua, e.ub), std::swap(e.za, e.zb), std::swap(e.da, e.db);
    edges.push_back(e);
    stops.push_back(e.ua);
    stops.push_back(e.ub);
  }
  std::vector<gp_Pnt2d> line;
  std::sort(stops.begin(), stops.end());
  for (std::size_t i = 0; i + 1 < stops.size(); ++i) {
    const double a = stops[i], b = stops[i + 1], mid = (a + b) / 2;
    if (b - a < 1e-6) continue;
    const Edge* nearest = nullptr;
    double depth = 0;
    for (const Edge& e : edges) {
      if (mid < e.ua || mid > e.ub) continue;
      const double d = e.da + (e.db - e.da) * (mid - e.ua) / (e.ub - e.ua);
      if (!nearest || d > depth) nearest = &e, depth = d;
    }
    if (!nearest) continue;
    const auto z = [&](double u) { return nearest->za + (nearest->zb - nearest->za) * (u - nearest->ua) / (nearest->ub - nearest->ua); };
    if (line.empty()) add(line, std::min(u0, a), z(a));
    add(line, a, z(a));
    add(line, b, z(b));
  }
  if (!line.empty()) add(line, std::max(u1, line.back().X()), line.back().Y());
  return line;
}
}  // namespace

double GroundProfile::at(double u) const {
  if (line.empty()) return 0;
  if (u <= line.front().X()) return line.front().Y();
  for (std::size_t i = 0; i + 1 < line.size(); ++i) {
    const gp_Pnt2d &a = line[i], &b = line[i + 1];
    if (u > b.X() || b.X() - a.X() < 1e-6) continue;
    return a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X());
  }
  return line.back().Y();
}

bool groundOffLevel(const doc::Document& document) {
  const auto& site = document.settings().siteBoundary;
  if (!site || !site->ground || !site->ground->datumZ) return false;
  const doc::GroundLevelStudy study = doc::groundLevelStudy(document);
  if (!study.report || !study.glZ) return false;
  const auto& heights = study.report->heightsMm;
  return std::any_of(heights.begin(), heights.end(), [&](double h) { return std::abs(*site->ground->datumZ + h - *study.glZ) >= kSame; });
}

GroundProfile groundProfile(const doc::Document& document, const ViewSpec& spec, double glZ, double datumZ, double u0, double u1) {
  GroundProfile out;
  out.line = {gp_Pnt2d(u0, glZ), gp_Pnt2d(u1, glZ)};
  const auto& site = document.settings().siteBoundary;
  if (!site || !site->ground) return out;
  const doc::GroundLevelStudy study = doc::groundLevelStudy(document);
  if (!study.report) {
    out.note = "地盤線：レベル GL の高さの水平線（接地外周の測点の高さは使っていない：" + study.problem + "）";
    return out;
  }
  const doc::SiteGroundReport& r = *study.report;
  if (!site->ground->datumZ) {
    if (study.rangeMm() >= kSame)
      out.note = "地盤線：レベル GL の高さの水平線。測点の高さは一様でないが、基準点のモデルの高さ（Z）が未入力なので描いていない"
                 "（申請 › 敷地・配置図 › 建物の接地外周・高さ）";
    return out;
  }
  const double measured0 = *site->ground->datumZ;  // the points' ±0 in the model
  std::vector<gp_Pnt2d> line;
  if (spec.kind == ViewKind::Section) {
    const std::vector<At> cut = crossings(r, measured0, spec.frame);
    if (cut.size() >= 2 && cut.size() % 2 == 0) line = sectionLine(cut, glZ, u0, u1);
  } else {
    line = elevationLine(r, measured0, spec.frame, u0, u1);
  }
  if (line.size() < 2) return out;  // a cut past the building: nothing measured there
  // The points not at the line's own heights (a ground lower elsewhere): said, so the line and the 地盤面算出表 agree to a reader.
  const auto words = [&](double z) {
    const long long v = std::llround(z - datumZ);
    char text[32];
    std::snprintf(text, sizeof text, "%+lld", v);
    return v == 0 ? std::string("±0") : std::string(text);
  };
  std::map<long long, std::string> elsewhere, offGl;  // height -> P5・P6: not on the line; on it and not the GL's
  for (std::size_t i = 0; i < r.heightsMm.size(); ++i) {
    const double z = measured0 + r.heightsMm[i];
    const bool drawn = std::any_of(line.begin(), line.end(), [&](const gp_Pnt2d& p) { return std::abs(p.Y() - z) < kSame; });
    if (drawn && std::abs(z - glZ) < kSame) continue;
    std::string& names = (drawn ? offGl : elsewhere)[std::llround(z)];
    names += (names.empty() ? "P" : "・P") + std::to_string(i + 1);
  }
  const bool level = std::all_of(line.begin(), line.end(), [&](const gp_Pnt2d& p) { return std::abs(p.Y() - glZ) < kSame; });
  if (level && elsewhere.empty()) return out;
  const bool section = spec.kind == ViewKind::Section;
  out.note = section ? "地盤線：この断面が接地外周を横切る所の測点の高さ（地盤面算出表）。外側は測っていないので水平に延ばした"
                     : "地盤線：見える側の接地外周の測点の高さ（地盤面算出表）。建物の端より外は測っていないので水平に延ばした";
  const auto listed = [&](const std::map<long long, std::string>& heights) {
    std::string list;
    for (const auto& [z, names] : heights) list += (list.empty() ? "" : "、") + names + " は " + words(static_cast<double>(z));
    return list;
  };
  if (!offGl.empty()) out.note += "。GL と違う所：" + listed(offGl);
  if (!elsewhere.empty()) {
    const std::string list = listed(elsewhere);
    out.note += section ? "。この断面が通らない所の地盤：" + list : "。この面から見えない所の地盤：" + list;
  }
  if (level) return out;
  out.line = std::move(line);
  bool stepped = false;
  std::vector<double> named;
  for (std::size_t i = 0; i + 1 < out.line.size(); ++i) {
    const gp_Pnt2d &a = out.line[i], &b = out.line[i + 1];
    stepped = stepped || (section && b.X() - a.X() < 1e-6 && std::abs(a.Y() - b.Y()) >= kSame);
    if (std::abs(a.Y() - b.Y()) >= kSame || b.X() - a.X() < 500.0 || std::abs(a.Y() - glZ) < kSame) continue;
    if (std::any_of(named.begin(), named.end(), [&](double z) { return std::abs(z - a.Y()) < kSame; })) continue;
    named.push_back(a.Y());
    // Lane sheeteyes2 (例題F の断面・立面): the first and the last piece run on past what was measured, over the boundary into the
    // road: its middle was there, and the ground's height read as the road's. Named by the building, where it was measured.
    const double half = (b.X() - a.X()) / 2, by = std::min(half, 800.0);
    const bool first = i == 0, last = i + 2 == out.line.size();
    const double u = first == last ? a.X() + half : first ? b.X() - by : a.X() + by;
    out.labels.push_back({gp_Pnt2d(u, a.Y()), "地盤 " + words(a.Y())});
  }
  if (stepped) out.note += "。両側で高さが違うので、建物の下は GL の高さの線";
  return out;
}

}  // namespace sbr::draw::detail
