// Lane sitedraw (docs/lanes/sitedraw.md, 例題H の抜け 3・2・20): what the site plan and the elevations show of 規則第1条の3
// (e-Gov, 2026-12-06: 令和8年11月1日施行の版):
// - 表一 配置図「敷地境界線、敷地内における建築物の位置」「申請に係る建築物の各部分の高さ」: the boundary's sides' lengths,
//   the distances from each boundary line to the walls (壁芯; a 2項 road narrower than 4 m: from its setback line), the
//   eaves' overhang, the highest part with its height from the 地盤面.
// - 表二（九）法28条: 配置図「令第二十条第二項第一号に規定する水平距離」, 立面図「同 垂直距離」(★, from the model's daylight
//   estimates, Schedules.h DaylightFactorEstimate).
// - 表二（二十六）法54条: 配置図「都市計画において定められた外壁の後退距離の限度の線」(Zoning.h).
// - 表二（二十八）法56条: 配置図「法第五十六条第一項第二号に規定する水平距離のうち最小のもの」— here the north slant's (or the
//   height district's) checked point: the building's top point nearest its limit, with its distance from the line the
//   slant is measured from (the height study the person gave).
// - The fences (SiteFence.h) on the elevations, as the 熊本 作成例 0-7 draws the gate and fence.
// What is drawn comes from the model and the person's inputs; nothing here is a judgement.
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include "DrawingInternal.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/doc/Zoning.h"

namespace sbr::draw::detail {
namespace {

struct Uv {
  gp_Trsf toLocal;
  explicit Uv(const gp_Ax3& frame) { toLocal.SetTransformation(frame); }
  gp_Pnt2d operator()(const gp_Pnt& p) const {
    const gp_Pnt l = p.Transformed(toLocal);
    return {l.X(), l.Y()};
  }
  double depth(const gp_Pnt& p) const { return p.Transformed(toLocal).Z(); }
};

Item segment(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}

std::string grouped(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", std::round(mm));
  std::string d = b;
  const bool negative = !d.empty() && d[0] == '-';
  for (int i = static_cast<int>(d.size()) - 3; i > (negative ? 1 : 0); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

std::string metres3(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.3f", mm / 1000.0);
  return b;
}

std::string attributeOf(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

// A small × at `at` (paper mm `size`), as a point is marked.
void cross(View& view, const gp_Pnt2d& at, double size) {
  view.items.push_back(segment(Pen::Visible, gp_Pnt2d(at.X() - size, at.Y() - size), gp_Pnt2d(at.X() + size, at.Y() + size)));
  view.items.push_back(segment(Pen::Visible, gp_Pnt2d(at.X() - size, at.Y() + size), gp_Pnt2d(at.X() + size, at.Y() - size)));
}

// The highest points of the building's parts in plan (one per 10 mm), above `aboveZ`.
std::vector<gp_Pnt> topPoints(const doc::Document& document, double aboveZ) {
  std::map<std::pair<long long, long long>, gp_Pnt> best;
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const std::string kind = attributeOf(o, "kind");
    if (kind != "wall" && kind != "roof" && kind != "balcony" && kind != "baywindow" && kind != "canopy") continue;
    for (TopExp_Explorer v(document.worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      if (p.Z() <= aboveZ) continue;
      const auto key = std::make_pair(std::llround(p.X() / 10), std::llround(p.Y() / 10));
      const auto it = best.find(key);
      if (it == best.end() || p.Z() > it->second.Z()) best[key] = p;
    }
  }
  std::vector<gp_Pnt> out;
  for (const auto& [key, p] : best) out.push_back(p);
  return out;
}

// The daylight estimates of the openings of 居室 (rooms with a daylight kind other than none), those worked out.
std::vector<doc::DaylightFactorEstimate> habitableDaylight(const doc::Document& document) {
  std::set<std::string> openings;
  const auto inputs = doc::roomOpeningInputs(document);
  for (const auto& room : inputs.rooms) {
    if (room.room.daylightKind.empty() || room.room.daylightKind == "none") continue;
    for (const std::size_t i : room.openingIndices)
      if (i < inputs.openings.size()) openings.insert(inputs.openings[i].openingId);
  }
  std::vector<doc::DaylightFactorEstimate> out;
  if (openings.empty()) return out;
  for (auto& e : doc::daylightFactorEstimates(document))
    if (e.problem.empty() && e.factor >= 0 && openings.count(e.openingId)) out.push_back(std::move(e));
  return out;
}

}  // namespace

bool addSitePlanMarks(const doc::Document& document, const ViewSpec& spec, View& view, Bnd_Box& all) {
  const auto& site = document.settings().siteBoundary;
  if (!site) return false;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || geometry->vertices.size() < 3) return false;
  bool wallDistances = false;
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const Uv uv(spec.frame);
  const auto& v = geometry->vertices;
  const std::size_t n = v.size();
  const double z = v.front().Z();
  gp_XYZ centre(0, 0, 0);
  for (const gp_Pnt& p : v) centre += p.XYZ();
  centre /= static_cast<double>(n);
  const auto roads = document.siteRoadEdges(*geometry);
  const auto same = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()) < 1.0; };
  // The view's vector of a plan offset (the frame is the plan's: the same lengths).
  const auto offset = [&](const gp_Pnt& at, const gp_Vec& by) {
    const gp_Pnt2d a = uv(at), b = uv(at.Translated(by));
    return gp_Vec2d(b.X() - a.X(), b.Y() - a.Y());
  };
  std::vector<std::string> notes;
  std::string roadSides;

  // 1. The sides' lengths, outside the site (a road's beyond the road's far side).
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt& a = v[i];
    const gp_Pnt& b = v[(i + 1) % n];
    gp_Vec along(a, b);
    along.SetZ(0);
    const double length = along.Magnitude();
    if (length < 300.0) continue;
    along.Normalize();
    gp_Vec out(along.Y(), -along.X(), 0);
    const gp_Pnt mid((a.XYZ() + b.XYZ()) / 2);
    if (gp_Vec(gp_Pnt(centre), mid).Dot(out) < 0) out.Reverse();
    // A road's side: outside, its dimension ran through the road's own words (its name and width, a corner site's other
    // road's name and its 令132条 zones: examples F and H). Lane hfinish (docs/438): drawn as 熊本県's example 0-4 does,
    // just inside the site, clear of the road's words.
    bool road = false;
    for (const auto& r : roads)
      road = road || (r.road && ((same(a, r.edge[0]) && same(b, r.edge[1])) || (same(a, r.edge[1]) && same(b, r.edge[0]))));
    if (road) {
      roadSides += (roadSides.empty() ? "" : "・") + grouped(length);
      view.dimensions.push_back({uv(a), uv(b), offset(mid, out * -4.0 * sp), grouped(length)});
      continue;
    }
    view.dimensions.push_back({uv(a), uv(b), offset(mid, out * 6.0 * sp), grouped(length)});
    all.Add(mid.Translated(out * 9.0 * sp));
  }
  notes.push_back("敷地の辺の長さ：敷地境界（指定輪郭）の各辺" + (roadSides.empty() ? std::string() : "（道路側の辺は敷地の内側に書いた）"));

  // 2. From each boundary line (a 2項 road narrower than 4 m: its setback line) to the nearest wall line (壁芯).
  {
    // The storeys' outlines on the wall lines (壁芯), as the area table takes them (Modeler::enclosedOutlines).
    std::vector<gp_Pnt> corners;
    for (const doc::FloorLevel& l : document.settings().levels)
      for (const auto& outline : doc::Modeler::enclosedOutlines(document, l.elevation))
        for (const gp_Pnt& p : outline) corners.emplace_back(p.X(), p.Y(), z);
    // Lane hdraw (例題H の最後の比べ #5): the building's whole footprint (its roofs' eaves too, a porch, a balcony), to draw
    // each distance's dimension line clear of it: measured at the corner nearest the boundary, the line was crossed by the
    // eaves, its value stepped off its ends into the building and read as another distance.
    std::vector<gp_Pnt> footprint;
    for (const doc::Object& o : document.objects()) {
      if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const std::string kind = attributeOf(o, "kind");
      if (kind != "wall" && kind != "roof" && kind != "balcony" && kind != "canopy" && kind != "porch" && kind != "baywindow") continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      for (const double x : {x0, x1})
        for (const double y : {y0, y1}) footprint.emplace_back(x, y, z);
    }
    int drawn = 0;
    std::vector<std::pair<gp_Pnt, gp_Pnt>> distanceLines;  // the distances' lines drawn (plan), not to cross
    for (const auto& line : doc::measuredBoundaryLines(document)) {
      gp_Vec along(line[0], line[1]);
      along.SetZ(0);
      const double length = along.Magnitude();
      if (length < 300.0 || corners.empty()) continue;
      along.Normalize();
      gp_Vec in(-along.Y(), along.X(), 0);
      const gp_Pnt mid((line[0].XYZ() + line[1].XYZ()) / 2);
      if (gp_Vec(mid, gp_Pnt(centre)).Dot(in) < 0) in.Reverse();
      const auto tOf = [&](const gp_Pnt& p) { return gp_Vec(line[0], gp_Pnt(p.X(), p.Y(), line[0].Z())).Dot(along); };
      std::optional<std::pair<double, gp_Pnt>> best;
      double tLow = 1e300, tHigh = -1e300;  // the building's walls along the line
      for (const gp_Pnt& p : corners) {
        const gp_Vec w(line[0], gp_Pnt(p.X(), p.Y(), line[0].Z()));
        const double t = w.Dot(along), s = w.Dot(in);
        tLow = std::min(tLow, t);
        tHigh = std::max(tHigh, t);
        if (t < 0 || t > length || s <= 1.0) continue;
        if (!best || s < best->first - 0.5) best = std::make_pair(s, p);
      }
      if (!best) continue;
      // Of the corners as near (a side parallel to the line), the one at an end of the building, the line drawn beyond that
      // end, past the eaves (3 mm on paper beyond the footprint), where it stays on the site; else at the corner as it was.
      const double tMid = (tLow + tHigh) / 2;
      for (const gp_Pnt& p : corners) {
        const gp_Vec w(line[0], gp_Pnt(p.X(), p.Y(), line[0].Z()));
        const double t = w.Dot(along), s = w.Dot(in);
        if (t < 0 || t > length || std::abs(s - best->first) > 0.5) continue;
        if (std::abs(t - tMid) > std::abs(tOf(best->second) - tMid) + 0.5) best = std::make_pair(s, p);
      }
      const double tCorner = tOf(best->second);
      // Beyond the footprint on the corner's side, else on the other side, where that is still along the line (the site)
      // and does not cross a distance drawn before (two at one corner crossed each other). Only the footprint's corners
      // between the line and the wall count (a porch on the far side does not).
      const gp_Pnt foot0 = best->second.Translated(-in * best->first);
      const auto crosses = [&](const gp_Pnt& p, const gp_Pnt& q) {
        const auto orient = [](const gp_Pnt& a, const gp_Pnt& b, const gp_Pnt& c) {
          return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
        };
        for (const auto& [r, t] : distanceLines)
          if (orient(p, q, r) * orient(p, q, t) < 0 && orient(r, t, p) * orient(r, t, q) < 0) return true;
        // Nor the dimensions drawn before it (the sides' lengths: a road's is inside the site), on the view.
        const gp_Pnt2d pu = uv(p), qu = uv(q);
        const auto orient2 = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
          return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
        };
        for (const DimensionMark& d : view.dimensions) {
          const gp_Pnt2d r(d.a.XY() + d.offset.XY()), t(d.b.XY() + d.offset.XY());
          if (orient2(pu, qu, r) * orient2(pu, qu, t) < 0 && orient2(r, t, pu) * orient2(r, t, qu) < 0) return true;
        }
        return false;
      };
      double side = 0, shift = 0;
      std::optional<std::pair<double, double>> firstOnSite;
      for (const double trySide : {tCorner >= tMid ? 1.0 : -1.0, tCorner >= tMid ? -1.0 : 1.0}) {
        double beyond = tCorner;
        for (const gp_Pnt& p : footprint) {
          const double sAt = gp_Vec(line[0], gp_Pnt(p.X(), p.Y(), line[0].Z())).Dot(in);
          if (sAt < -1.0 || sAt > best->first + 1000.0) continue;  // what lies between the line and the wall (eaves, a porch)
          beyond = trySide > 0 ? std::max(beyond, tOf(p)) : std::min(beyond, tOf(p));
        }
        const double tryShift = std::abs(beyond - tCorner) + 3.0 * sp;
        const double tLine = tCorner + trySide * tryShift;
        if (footprint.empty() || tLine <= 0 || tLine >= length) continue;
        if (!firstOnSite) firstOnSite = std::make_pair(trySide, tryShift);
        const gp_Vec by = along * (trySide * tryShift);
        if (!crosses(foot0.Translated(by), best->second.Translated(by))) {
          side = trySide, shift = tryShift;
          break;
        }
      }
      // Where both cross another line, at the corner as it was (its value finds its own place on the sheet).
      (void)firstOnSite;
      const bool onSite = side != 0;
      const gp_Vec2d along2 = offset(best->second, along * (side * shift));
      if (onSite) distanceLines.emplace_back(foot0.Translated(along * (side * shift)), best->second.Translated(along * (side * shift)));
      const gp_Pnt foot = best->second.Translated(-in * best->first);
      view.dimensions.push_back({uv(foot), uv(gp_Pnt(best->second.X(), best->second.Y(), z)), onSite ? along2 : gp_Vec2d(0, 0),
                                 grouped(best->first)});
      ++drawn;
    }
    // Lane hdraw (例題H の最後の比べ #12, 熊本の作成例 0-4): the building's outer sizes on its wall lines (壁芯), outside the
    // site as 熊本 0-4 writes its 10,920 (inside, they ran through the distances' values and the zones' names): beyond the
    // sides' lengths (6 mm out) on a side that is not a road's.
    if (!corners.empty()) {
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300, sx0 = 1e300, sy0 = 1e300, sx1 = -1e300, sy1 = -1e300;
      for (const gp_Pnt& p : corners) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      for (const gp_Pnt& p : v) sx0 = std::min(sx0, p.X()), sy0 = std::min(sy0, p.Y()), sx1 = std::max(sx1, p.X()), sy1 = std::max(sy1, p.Y());
      // Whether the site's side at this edge of its box (x or y = at) is a road's.
      const auto roadAt = [&](bool alongX, double at) {
        for (const auto& r : roads)
          if (r.road && std::abs((alongX ? r.edge[0].Y() : r.edge[0].X()) - at) < 1000.0 &&
              std::abs((alongX ? r.edge[1].Y() : r.edge[1].X()) - at) < 1000.0)
            return true;
        return false;
      };
      if (x1 - x0 > 300.0 && y1 - y0 > 300.0) {
        const double out = 13.0 * sp;
        const bool below = !roadAt(true, sy0);
        const double yLine = below ? sy0 - out : sy1 + out;
        // Measured from the site's edge (the walls' lines carried to it): the extension lines across the site ran through
        // its words.
        const gp_Pnt a(x0, below ? sy0 : sy1, z), b(x1, below ? sy0 : sy1, z);
        view.dimensions.push_back({uv(a), uv(b), offset(a, gp_Vec(0, yLine - a.Y(), 0)), grouped(x1 - x0)});
        const bool right = !roadAt(false, sx1);
        const double xLine = right ? sx1 + out : sx0 - out;
        const gp_Pnt c(right ? sx1 : sx0, y0, z), d(right ? sx1 : sx0, y1, z);
        view.dimensions.push_back({uv(c), uv(d), offset(c, gp_Vec(xLine - c.X(), 0, 0)), grouped(y1 - y0)});
        all.Add(gp_Pnt(right ? xLine + 3.0 * sp : xLine - 3.0 * sp, below ? yLine - 3.0 * sp : yLine + 3.0 * sp, z));
        notes.push_back("建物の外形：壁芯の寸法（敷地の外に）");
      }
    }
    if (drawn > 0) notes.push_back("建物の位置：敷地境界線（2項道路は後退線）から壁芯までの最短の寸法");
    wallDistances = drawn > 0;
  }

  // 3. The eaves' overhang: each roof's longest eave side (the roof's own values).
  {
    int drawn = 0;
    for (const doc::Object& o : document.objects()) {
      if (attributeOf(o, "kind") != "roof" || !document.isVisible(o.id)) continue;
      const auto roof = doc::Modeler::roofSpecIn(document, o.id);
      if (!roof) continue;
      const auto& r = roof.value();
      const std::size_t m = r.outline.size();
      if (m < 3) continue;
      double area2 = 0;
      for (std::size_t i = 0; i < m; ++i)
        area2 += r.outline[i].X() * r.outline[(i + 1) % m].Y() - r.outline[(i + 1) % m].X() * r.outline[i].Y();
      std::vector<double> lengths(m);
      for (std::size_t i = 0; i < m; ++i) lengths[i] = std::hypot(r.outline[(i + 1) % m].X() - r.outline[i].X(), r.outline[(i + 1) % m].Y() - r.outline[i].Y());
      const auto outwardOf = [&](std::size_t i) {
        gp_Vec along(r.outline[(i + 1) % m].X() - r.outline[i].X(), r.outline[(i + 1) % m].Y() - r.outline[i].Y(), 0);
        along.Normalize();
        return area2 > 0 ? gp_Vec(along.Y(), -along.X(), 0) : gp_Vec(-along.Y(), along.X(), 0);
      };
      const auto gable = [&](std::size_t i) {
        if (r.kind == "hip") return false;
        if (r.kind == "shed") return outwardOf(i).Dot(gp_Vec(r.fallX, r.fallY, 0)) < 0.7 * std::hypot(r.fallX, r.fallY);
        if (!r.gableSides.empty()) return std::find(r.gableSides.begin(), r.gableSides.end(), static_cast<int>(i)) != r.gableSides.end();
        if (m != 4) return false;
        const bool longPair = lengths[i % 2] + lengths[i % 2 + 2] >= lengths[(i + 1) % 2] + lengths[(i + 1) % 2 + 2];
        return r.ridge == "short" ? longPair : !longPair;
      };
      std::optional<std::size_t> pick;
      for (std::size_t i = 0; i < m; ++i) {
        if (std::find(r.wallSides.begin(), r.wallSides.end(), static_cast<int>(i)) != r.wallSides.end() || gable(i)) continue;
        if (!pick || lengths[i] > lengths[*pick]) pick = i;
      }
      if (!pick) continue;
      const double over = r.sideEave.count(static_cast<int>(*pick)) ? r.sideEave.at(static_cast<int>(*pick)) : r.eave;
      if (!(over > 1.0)) continue;
      const gp_Pnt a(r.outline[*pick].X(), r.outline[*pick].Y(), z), b(r.outline[(*pick + 1) % m].X(), r.outline[(*pick + 1) % m].Y(), z);
      // A third along the side (the side's middle is where the distances and the roof's ridge lines are).
      const gp_Pnt at(a.X() + (b.X() - a.X()) / 3, a.Y() + (b.Y() - a.Y()) / 3, z);
      view.dimensions.push_back({uv(at), uv(at.Translated(outwardOf(*pick) * over)), gp_Vec2d(0, 0), grouped(over)});
      ++drawn;
    }
    if (drawn > 0) notes.push_back("軒の出：屋根ごとに一番長い軒の辺で、屋根の値（壁の上の線から）");
  }

  // 4. The highest part, with its height from the 地盤面 (as 日影規制 measures it).
  const doc::ShadowMeasure measure = doc::shadowMeasure(document);
  if (measure.known && measure.heightMm && !measure.heightPart.empty())
    if (const doc::Object* top = document.find(measure.heightPart)) {
      std::optional<gp_Pnt> highest;
      for (TopExp_Explorer e(document.worldShape(*top), TopAbs_VERTEX); e.More(); e.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current()));
        if (!highest || p.Z() > highest->Z() + 1e-6) highest = p;
      }
      if (highest) {
        const gp_Pnt2d at = uv(gp_Pnt(highest->X(), highest->Y(), z));
        cross(view, at, 1.2 * sp);
        view.bracingMarks.push_back({at, "最高部 " + metres3(*measure.heightMm) + " m", 2.5});
        notes.push_back("最高部：" + (measure.groundName.empty() ? std::string("地盤面") : measure.groundName) + "からの高さ（参考）");
      }
    }

  // 5. The north slant's (or the height district's) checked point: the top point nearest its limit.
  if (const auto study = doc::savedHeightStudy(document); study && (study->district || study->northRiseMm) && !study->boundaries.empty()) {
    const auto points = topPoints(document, study->groundZMm);
    const auto geometryAt = doc::northHeightAt(document, study->boundaries, points, study->groundZMm, study->northRiseMm.value_or(5000.0));
    std::optional<std::vector<doc::HeightDistrictSample>> district;
    if (study->district)
      if (auto d = doc::heightDistrictAt(document, study->boundaries, points, study->groundZMm, study->singleNorthRoadConfirmed)) district = d.value();
    if (geometryAt) {
      const auto& samples = geometryAt.value();
      std::optional<std::size_t> pick;
      double margin = 0;
      for (std::size_t i = 0; i < points.size() && i < samples.size(); ++i) {
        const auto& g = samples[i];
        if (!g.referencePoint || !g.distanceMm) continue;
        std::optional<double> limit = study->district ? (district && i < district->size() ? (*district)[i].slantLimitZMm : std::nullopt)
                                                      : g.limitZMm;
        if (!limit) continue;
        const double left = *limit - points[i].Z();
        if (!pick || left < margin) pick = i, margin = left;
      }
      if (pick) {
        const auto& g = samples[*pick];
        const gp_Pnt p(points[*pick].X(), points[*pick].Y(), z), ref(g.referencePoint->X(), g.referencePoint->Y(), z);
        view.items.push_back(segment(Pen::Dimension, uv(ref), uv(p)));
        cross(view, uv(p), 1.0 * sp);
        const std::string what = study->district ? "高度地区（北側の斜線）の検討位置" : "北側斜線の検討位置";
        view.bracingMarks.push_back({uv(p), what + " " + grouped(*g.distanceMm), 2.5});
        notes.push_back(what + "：屋根・壁の頂点のうち制限まで一番近い所（" + grouped(margin) + " mm）。高さの検討の入力による（参考）");
      }
    }
  }

  // 6. The daylight's horizontal distances (★), one per side and distance.
  {
    std::set<std::pair<long long, long long>> shown;
    int drawn = 0;
    for (const auto& e : habitableDaylight(document)) {
      // Facing a road: 令20条2項1号イ (to the road's far side); the neighbours' sides are the ones the 審査 reads.
      if (e.facesRoad) continue;
      const long long side = std::llround(std::atan2(e.outward.Y(), e.outward.X()) * 180.0 / std::acos(-1.0) / 5.0);
      if (!shown.insert({side, std::llround(e.horizontal / 10.0)}).second || drawn >= 12) continue;
      const gp_Pnt from(e.top.X(), e.top.Y(), z), to(e.boundaryPoint.X(), e.boundaryPoint.Y(), z);
      if (from.Distance(to) < 100.0) continue;
      // A thin line with its value placed where it is clear (a leader back when moved): the yard is full of words.
      view.items.push_back(segment(Pen::Dimension, uv(from), uv(to)));
      cross(view, uv(to), 0.6 * sp);
      view.bracingMarks.push_back({uv(gp_Pnt((from.X() + to.X()) / 2, (from.Y() + to.Y()) / 2, z)), "★D " + grouped(e.horizontal), 2.5});
      all.Add(to);
      ++drawn;
    }
    if (drawn > 0)
      notes.push_back("★：採光の水平距離（令20条2項1号：開口部の直上の建築物の部分から隣地境界線・道の反対側の境界線まで。居室の開口ごと、"
                      "同じ向き・同じ距離は 1 つ）。垂直距離は立面図");
  }

  // 7. The wall setback's limit line (法54条, Zoning.h).
  {
    const doc::WallSetbackResult setback = doc::wallSetbackCheck(document);
    if (setback.applies && setback.limitLine.size() >= 3) {
      Item limit;
      limit.kind = Item::Kind::Polyline;
      limit.pen = Pen::Hidden;
      limit.closed = true;
      for (const gp_Pnt& p : setback.limitLine) limit.points.push_back(uv(p));
      view.items.push_back(std::move(limit));
      // The words by the longest side, a quarter along.
      std::size_t longest = 0;
      double length = -1;
      for (std::size_t i = 0; i < setback.limitLine.size(); ++i) {
        const double l = setback.limitLine[i].Distance(setback.limitLine[(i + 1) % setback.limitLine.size()]);
        if (l > length) length = l, longest = i;
      }
      const gp_Pnt& a = setback.limitLine[longest];
      const gp_Pnt& b = setback.limitLine[(longest + 1) % setback.limitLine.size()];
      char text[64];
      std::snprintf(text, sizeof text, "外壁後退ライン %.1f m", setback.limitMm / 1000.0);
      view.bracingMarks.push_back({uv(gp_Pnt(a.X() + (b.X() - a.X()) * 0.75, a.Y() + (b.Y() - a.Y()) * 0.75, z)), text, 2.5});
      notes.push_back("破線：外壁後退ライン（法54条、都市計画の限度 " + setback.limitText + "）　" + setback.state + "：" + setback.summary);
    } else if (setback.state == "未入力") {
      notes.push_back("外壁の後退距離（法54条）：" + setback.summary);
    }
  }
  for (auto& note : notes) view.calculationNotes.push_back(std::move(note));
  return wallDistances;
}

void addElevationSiteMarks(const doc::Document& document, const ViewSpec& spec, double groundZ, double left, double right,
                           View& view, double& u0, double& u1) {
  if (spec.kind != ViewKind::Elevation) return;
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const Uv uv(spec.frame);
  const gp_Dir towards = spec.frame.Direction();  // to the viewer
  const auto vAt = [&](double zz) { return uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), zz)).Y(); };

  // ★ The daylight's vertical distances of the openings on this side (one per distance).
  {
    std::set<long long> shown;
    int drawn = 0;
    for (const auto& e : habitableDaylight(document)) {
      if (gp_Vec(e.outward).Dot(gp_Vec(towards)) < 0.7) continue;
      if (!shown.insert(std::llround(e.vertical / 10.0)).second || drawn >= 8) continue;
      const double u = uv(e.centre).X();
      view.items.push_back(segment(Pen::Dimension, gp_Pnt2d(u, vAt(e.centre.Z())), gp_Pnt2d(u, vAt(e.top.Z()))));
      view.bracingMarks.push_back({gp_Pnt2d(u, (vAt(e.centre.Z()) + vAt(e.top.Z())) / 2), "★H " + grouped(e.vertical), 2.5});
      ++drawn;
    }
    if (drawn > 0)
      view.calculationNotes.push_back("★：採光の垂直距離（令20条2項1号：開口部の中心から直上の建築物の部分まで）。水平距離は配置図");
  }

  // The fences (塀) as given (set_site_fences): the block part and the fence above it, from the ground line; one behind the
  // building only where it is past the building's ends. A fence to be removed (撤去) is not drawn.
  const auto fences = doc::siteFencesOf(document);
  if (fences.fences.empty()) return;
  double front = -1e300;  // the building's nearest depth to the viewer
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const std::string kind = attributeOf(o, "kind");
    if (kind != "wall" && kind != "roof") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    for (double x : {x0, x1})
      for (double y : {y0, y1}) front = std::max(front, uv.depth(gp_Pnt(x, y, z0)));
  }
  int drawn = 0;
  for (const doc::SiteFence& f : fences.fences) {
    if (f.status == "remove" || f.points.size() < 2) continue;
    const bool block = f.structure != "fence";
    const double blockTop = block ? f.wallHeightMm : 0.0;
    const double fenceTop = blockTop + (f.structure == "fence" || f.structure == "cb_fence" ? f.fenceHeightMm : 0.0);
    if (!(fenceTop > 1.0)) continue;
    double labelU = 0, labelWidth = -1;
    bool seen = false;
    for (std::size_t i = 0; i + 1 < f.points.size(); ++i) {
      const gp_Pnt a(f.points[i][0], f.points[i][1], groundZ), b(f.points[i + 1][0], f.points[i + 1][1], groundZ);
      double ua = uv(a).X(), ub = uv(b).X();
      if (ua > ub) std::swap(ua, ub);
      const double depth = std::max(uv.depth(a), uv.depth(b));
      // Behind or beside the building: only past its ends.
      std::vector<std::pair<double, double>> spans;
      // Lane sectab (例題H の 2 回目の比べ 見8): named only where it stands before the building (or there is none). One
      // behind it, seen past its ends, is drawn but named on the elevation that faces it (here it read as this side's).
      const bool before = depth >= front - 1.0 || right <= left;
      if (before) {
        spans.push_back({ua, ub});
      } else {
        if (ua < left) spans.push_back({ua, std::min(ub, left)});
        if (ub > right) spans.push_back({std::max(ua, right), ub});
      }
      for (const auto& [s0, s1] : spans) {
        const double v0 = vAt(groundZ), vb = vAt(groundZ + blockTop), vf = vAt(groundZ + fenceTop);
        if (s1 - s0 < 1.0) {  // end on: one upright
          view.items.push_back(segment(Pen::Visible, gp_Pnt2d(s0, v0), gp_Pnt2d(s0, vf)));
          continue;
        }
        view.items.push_back(segment(Pen::Visible, gp_Pnt2d(s0, v0), gp_Pnt2d(s0, vf)));
        view.items.push_back(segment(Pen::Visible, gp_Pnt2d(s1, v0), gp_Pnt2d(s1, vf)));
        view.items.push_back(segment(Pen::Visible, gp_Pnt2d(s0, vf), gp_Pnt2d(s1, vf)));
        if (block && blockTop > 1.0) {
          view.items.push_back(segment(Pen::Visible, gp_Pnt2d(s0, vb), gp_Pnt2d(s1, vb)));
          for (double h = 200.0; h < blockTop - 50.0; h += 200.0)  // the courses (CB 190 + 10)
            view.items.push_back(segment(Pen::Hidden, gp_Pnt2d(s0, vAt(groundZ + h)), gp_Pnt2d(s1, vAt(groundZ + h))));
        }
        if (fenceTop > blockTop + 1.0)  // the fence's posts, about every 2 m
          for (double u = s0 + 2000.0; u < s1 - 200.0; u += 2000.0)
            view.items.push_back(segment(Pen::Visible, gp_Pnt2d(u, vb), gp_Pnt2d(u, vf)));
        seen = true;
        if (before && s1 - s0 > labelWidth) labelWidth = s1 - s0, labelU = (s0 + s1) / 2;
        u0 = std::min(u0, s0 - 2.0 * sp);
        u1 = std::max(u1, s1 + 2.0 * sp);
      }
    }
    if (labelWidth >= 0) {
      std::string text = doc::fenceLabel(f);
      view.bracingMarks.push_back({gp_Pnt2d(labelU, vAt(groundZ + fenceTop) + 1.5 * sp), text, 2.5});
    }
    if (seen) ++drawn;
  }
  if (drawn > 0) view.calculationNotes.push_back("塀：入力した塀（set_site_fences）の高さで、地盤線から描いた（撤去する塀は描かない）");
}

}  // namespace sbr::draw::detail
