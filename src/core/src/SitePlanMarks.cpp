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
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include "DrawingInternal.h"
#include "sbr/doc/RoofPlan.h"  // lane housefix2
#include "SiteOutward.h"  // lane houses3
#include "sbr/doc/BayWindow.h"  // lane sheeteyes2
#include "sbr/doc/DistrictPlan.h"  // lane siteplan1
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"  // lane layout
#include "sbr/doc/ExteriorWorks.h"  // lane siteplan1
#include "sbr/doc/HeightGround.h"  // lane permitread2
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/RoofPlan.h"  // lane houses3
#include "sbr/doc/Region.h"  // lane auditfix1
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/draw/SheetCheck.h"  // lane siteplan1
#include "sbr/doc/SitePassage.h"  // lane refcompare1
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

}  // namespace

// The daylight estimates of the openings of 居室 (rooms with a daylight kind other than none), those worked out.
std::vector<doc::DaylightFactorEstimate> habitableDaylight(const doc::Document& document) {
  std::set<std::string> openings;
  const auto inputs = doc::roomOpeningsAlone(document);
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

// Lane refcompare1: the papers the site's inputs come from, in one note at the end (each had its own, a road's again for each
// road); two from one paper are named together.
void gatherSiteSources(std::vector<std::string>& notes) {
  static const std::vector<std::pair<std::string, std::string>> kinds{
      {"道路情報の根拠：", "道路"}, {"排水・擁壁の根拠：", "排水・擁壁"}, {"塀の根拠：", "塀"}, {"延焼ラインの基準線資料　", "延焼の基準線"}};
  std::vector<std::pair<std::string, std::string>> sources;  // paper, what for
  for (auto it = notes.begin(); it != notes.end();) {
    const auto kind = std::find_if(kinds.begin(), kinds.end(), [&](const auto& k) { return it->rfind(k.first, 0) == 0; });
    if (kind == kinds.end()) {
      ++it;
      continue;
    }
    const std::string paper = it->substr(kind->first.size());
    if (!paper.empty()) {
      const auto had = std::find_if(sources.begin(), sources.end(), [&](const auto& s) { return s.first == paper; });
      if (had == sources.end()) sources.push_back({paper, kind->second});
      else if (("・" + had->second + "・").find("・" + kind->second + "・") == std::string::npos) had->second += "・" + kind->second;
    }
    it = notes.erase(it);
  }
  if (sources.empty()) return;
  std::string words = "根拠の資料：";
  // The same set of papers with another sheet's number: 「同 0-7 西側立面図」 for the words up to the last space they share.
  std::string named;
  for (const auto& [paper, what] : sources) {
    std::size_t shared = 0;
    for (std::size_t i = 0; i < std::min(paper.size(), named.size()) && paper[i] == named[i]; ++i)
      if (paper[i] == ' ') shared = i;
    const bool same = shared >= 24;  // eight characters or more
    words += (&paper == &sources.front().first ? "" : "／") + what + "＝" + (same ? "同" + paper.substr(shared) : paper);
    if (!same) named = paper;
  }
  notes.push_back(words);
}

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
  const auto roads = document.siteRoadEdges(*geometry);
  const auto same = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()) < 1.0; };
  // The view's vector of a plan offset (the frame is the plan's: the same lengths).
  const auto offset = [&](const gp_Pnt& at, const gp_Vec& by) {
    const gp_Pnt2d a = uv(at), b = uv(at.Translated(by));
    return gp_Vec2d(b.X() - a.X(), b.Y() - a.Y());
  };
  std::vector<std::string> notes;
  std::string roadSides;
  using T = SiteDimensionTiers;  // lane sitedims: the tiers (DrawingInternal.h)
  for (const gp_Pnt& p : v) view.dimensionZone.push_back(uv(p));
  // A dimension on its tier: its value kept on that side of the site's edge (+1 inside, -1 outside).
  const auto onTier = [&](DimensionMark d, int keep) {
    d.keep = keep;
    view.dimensions.push_back(std::move(d));
  };

  // Lane refcompare1 (規則第1条の3 表一 配置図「敷地境界線」): each side's own name with its length (「隣地境界線 14,900」), where the
  // words fit along the side at the sheet's scale; the sides too short for them keep the length alone and are told in the notes.
  const auto sideWords = [&](const char* name, double length) {
    constexpr double wide = 5 * 2.5 + 7 * 1.6;  // mm on paper: five full-width characters and the figure, 2.5 mm high
    if (length / sp >= wide) return std::string(name) + " " + grouped(length);
    return grouped(length);
  };
  // 1. The sides' lengths, outside the site (a road's beyond the road's far side).
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt& a = v[i];
    const gp_Pnt& b = v[(i + 1) % n];
    gp_Vec along(a, b);
    along.SetZ(0);
    const double length = along.Magnitude();
    if (length < 300.0) continue;
    along.Normalize();
    const gp_Vec out = doc::detail::siteOutward(v, a, b);  // lane houses3
    const gp_Pnt mid((a.XYZ() + b.XYZ()) / 2);
    // A road's side: outside, its dimension ran through the road's own words (its name and width, a corner site's other
    // road's name and its 令132条 zones: examples F and H). Lane hfinish (docs/438): drawn as 熊本県's example 0-4 does,
    // just inside the site, clear of the road's words.
    bool road = false;
    for (const auto& r : roads)
      road = road || (r.road && ((same(a, r.edge[0]) && same(b, r.edge[1])) || (same(a, r.edge[1]) && same(b, r.edge[0]))));
    if (road) {
      roadSides += (roadSides.empty() ? "" : "・") + grouped(length);
      onTier({uv(a), uv(b), offset(mid, out * -T::roadSideIn * sp), sideWords("道路境界線", length)}, +1);
      continue;
    }
    onTier({uv(a), uv(b), offset(mid, out * T::sideOut * sp), sideWords("隣地境界線", length)}, -1);
    all.Add(mid.Translated(out * (T::sideOut + 3.0) * sp));
  }
  // Lane siteplan1: what the dimensions are measured to, in one short note.
  const std::string dimensionNote = "寸法：建物の位置は敷地境界線から壁芯まで（mm）";

  // 2. From each boundary line (a 2項 road narrower than 4 m: its setback line) to the nearest wall line (壁芯).
  {
    // The storeys' outlines on the wall lines (壁芯), as the area table takes them (Modeler::enclosedOutlines).
    std::vector<gp_Pnt> corners;
    for (const doc::FloorLevel& l : document.settings().levels)
      for (const auto& outline : doc::Modeler::enclosedOutlines(document, l.elevation)) {
        for (const gp_Pnt& p : outline) corners.emplace_back(p.X(), p.Y(), z);
        if (outline.size() < 3) continue;
        view.dimensionKeepOut.emplace_back();  // lane sitedims
        for (const gp_Pnt& p : outline) view.dimensionKeepOut.back().push_back(uv(gp_Pnt(p.X(), p.Y(), z)));
      }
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
    const std::size_t distancesFrom = view.dimensions.size();
    std::vector<std::pair<gp_Pnt, gp_Pnt>> distanceLines;  // the distances' lines drawn (plan), not to cross
    for (const auto& line : doc::measuredBoundaryLines(document)) {
      gp_Vec along(line[0], line[1]);
      along.SetZ(0);
      const double length = along.Magnitude();
      if (length < 300.0 || corners.empty()) continue;
      along.Normalize();
      const gp_Vec in = doc::detail::siteOutward(v, line[0], line[1]).Reversed();  // lane houses3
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
        const double tryShift = std::abs(beyond - tCorner) + T::distanceBeyond * sp;
        const double tLine = tCorner + trySide * tryShift;
        // Lane sitedims: and its value's room (段 i2) short of the line's ends: drawn at the site's corner (例題H's 1,860
        // on the east, past the porch's roof by the road), its value stood beyond the site's edge, in another tier.
        const double room = T::valueRoom * sp;
        if (footprint.empty() || tLine <= room || tLine >= length - room) continue;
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
      onTier({uv(foot), uv(gp_Pnt(best->second.X(), best->second.Y(), z)), onSite ? along2 : gp_Vec2d(0, 0), grouped(best->first)}, +1);
      ++drawn;
    }
    // Lane hdraw (例題H の最後の比べ #12, 熊本の作成例 0-4): the building's outer sizes on its wall lines (壁芯), outside the
    // site as 熊本 0-4 writes its 10,920 (inside, they ran through the distances' values and the zones' names): beyond the
    // sides' lengths (6 mm out) on a side that is not a road's.
    const std::size_t distancesTo = view.dimensions.size();
    if (!corners.empty()) {
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300, sx0 = 1e300, sy0 = 1e300, sx1 = -1e300, sy1 = -1e300;
      for (const gp_Pnt& p : corners) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      for (const gp_Pnt& p : v) sx0 = std::min(sx0, p.X()), sy0 = std::min(sy0, p.Y()), sx1 = std::max(sx1, p.X()), sy1 = std::max(sy1, p.Y());
      // Whether the site's side at this edge of its box (x or y = at) is a road's. Lane sitedims: also a side facing that
      // way that is not square to the box (a road on a slant side of an irregular site: the outer sizes' chain was put
      // beyond the road, across its words): a road's side whose outward way is within 45° of the box's edge's.
      const auto roadAt = [&](bool alongX, double at) {
        for (const auto& r : roads)
          if (r.road && std::abs((alongX ? r.edge[0].Y() : r.edge[0].X()) - at) < 1000.0 &&
              std::abs((alongX ? r.edge[1].Y() : r.edge[1].X()) - at) < 1000.0)
            return true;
        const double mid = alongX ? (sy0 + sy1) / 2 : (sx0 + sx1) / 2;
        const gp_Vec facing = alongX ? gp_Vec(0, at < mid ? -1.0 : 1.0, 0) : gp_Vec(at < mid ? -1.0 : 1.0, 0, 0);
        for (const auto& r : roads) {
          if (!r.road) continue;
          gp_Vec d(r.edge[0], r.edge[1]);
          d.SetZ(0);
          if (d.Magnitude() < 300.0) continue;
          d.Normalize();
          const gp_Vec outward = doc::detail::siteOutward(v, r.edge[0], r.edge[1]);
          if (outward.Dot(facing) >= std::sqrt(0.5)) return true;
        }
        return false;
      };
      if (x1 - x0 > 300.0 && y1 - y0 > 300.0) {
        const double out = T::outlineOut * sp;
        const bool below = !roadAt(true, sy0);
        const bool right = !roadAt(false, sx1);
        // Lane layout: beyond every dimension already on that side (a distance to the wall drawn past the building's end
        // stands out there too: 例題H's 1,860 and 2,500 on the east, under the chain), its value with it (4.5 mm). Not
        // further: a value that steps off its line's end on the sheet (docs/369) may still meet the chain, but 14 mm out
        // widened 例題H's site plan past A3 at 1:200 (the scale the owner chose, docs/406 その 11 の 1) to 1:300.
        double farOut = 0, farSide = 0;  // plan mm beyond the site's edge, below / right
        {
          const gp_Pnt2d edge = uv(gp_Pnt(right ? sx1 : sx0, below ? sy0 : sy1, z));
          for (const DimensionMark& d : view.dimensions)
            for (const gp_Pnt2d& q : {gp_Pnt2d(d.a.XY() + d.offset.XY()), gp_Pnt2d(d.b.XY() + d.offset.XY())}) {
              farOut = std::max(farOut, (below ? edge.Y() - q.Y() : q.Y() - edge.Y()));
              farSide = std::max(farSide, (right ? q.X() - edge.X() : edge.X() - q.X()));
            }
        }
        const double outY = std::max(out, farOut + T::tierGap * sp), outX = std::max(out, farSide + T::tierGap * sp);
        const double yLine = below ? sy0 - outY : sy1 + outY;
        // Measured from the site's edge (the walls' lines carried to it): the extension lines across the site ran through
        // its words.
        const double xLine = right ? sx1 + outX : sx0 - outX;
        // Lane layout (docs/406 その 14 の 1): the person's choice; by default one line each way from the site's edge to
        // the walls, at the outline's steps (the x / y where a storey's outline turns: 熊本 0-4's 1,860・2,275・5,005・
        // 1,860), and on to the other edge. Steps closer than 300 to the last are left out (a wall's own thickness, a
        // jog the dimension could not be read at).
        if (doc::drawingChoices(document).siteOutlineDims == "overall") {
          const gp_Pnt a(x0, below ? sy0 : sy1, z), b(x1, below ? sy0 : sy1, z);
          onTier({uv(a), uv(b), offset(a, gp_Vec(0, yLine - a.Y(), 0)), grouped(x1 - x0)}, -1);
          const gp_Pnt c(right ? sx1 : sx0, y0, z), d(right ? sx1 : sx0, y1, z);
          onTier({uv(c), uv(d), offset(c, gp_Vec(xLine - c.X(), 0, 0)), grouped(y1 - y0)}, -1);
        } else {
          // A step is a corner of the outline as seen from the dimension's side: just beyond it on that side is outside
          // every enclosed part (a closet's or a partition's corner inside the building is not one).
          std::vector<std::vector<gp_Pnt>> loops;
          for (const doc::FloorLevel& l : document.settings().levels)
            for (const auto& loop : doc::Modeler::enclosedOutlines(document, l.elevation)) loops.push_back(loop);
          const auto inside = [&](double px, double py) {
            for (const auto& loop : loops) {
              bool in = false;
              for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
                if ((loop[i].Y() > py) != (loop[j].Y() > py) &&
                    px < (loop[j].X() - loop[i].X()) * (py - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X())
                  in = !in;
              if (in) return true;
            }
            return false;
          };
          // Lane hlast (例題H の 3 回目の比べ 申10): the chain's ends are the ends of the site's side it is drawn along (the
          // side facing the chain), not the site's box: on a site whose far sides are not square to it (例題H: the south
          // side runs 100 lower in the west), the box's corner is another side's and the chain added up to more than the
          // side it stands by (1,480 the west side's, 14,900 for an east side of 14,800).
          const auto sideEnds = [&](bool alongX) -> std::pair<double, double> {
            const gp_Vec facing = alongX ? gp_Vec(0, below ? -1.0 : 1.0, 0) : gp_Vec(right ? 1.0 : -1.0, 0, 0);
            double lo = 1e300, hi = -1e300;
            for (std::size_t i = 0; i < n; ++i) {
              const gp_Pnt& p = v[i];
              const gp_Pnt& q = v[(i + 1) % n];
              gp_Vec d(p, q);
              d.SetZ(0);
              if (d.Magnitude() < 300.0) continue;
              d.Normalize();
              const gp_Vec outward = doc::detail::siteOutward(v, p, q);
              if (outward.Dot(facing) < 0.7) continue;
              for (const gp_Pnt& e : {p, q}) lo = std::min(lo, alongX ? e.X() : e.Y()), hi = std::max(hi, alongX ? e.X() : e.Y());
            }
            if (lo > hi) return {alongX ? sx0 : sy0, alongX ? sx1 : sy1};
            return {lo, hi};
          };
          const auto stops = [&](bool alongX) {
            const double lo = alongX ? x0 : y0, hi = alongX ? x1 : y1;
            const auto [edge0, edge1] = sideEnds(alongX);
            std::vector<double> at{edge0, lo, hi, edge1};  // the side's ends and the walls' ends, always
            std::vector<double> steps;
            // Where the outline turns: beyond the corner on the dimension's side is outside, and along the side the inside
            // changes (just in from it, or just out from it); a partition's end on an outer wall is not a turn.
            const double ox = alongX ? 0.0 : (right ? 50.0 : -50.0), oy = alongX ? (below ? -50.0 : 50.0) : 0.0;  // outward
            const double ax = alongX ? 50.0 : 0.0, ay = alongX ? 0.0 : 50.0;  // along the side
            for (const gp_Pnt& p : corners) {
              if (inside(p.X() + ox, p.Y() + oy)) continue;
              const bool turnsIn = inside(p.X() + ax - ox, p.Y() + ay - oy) != inside(p.X() - ax - ox, p.Y() - ay - oy);
              const bool turnsOut = inside(p.X() + ax + ox, p.Y() + ay + oy) != inside(p.X() - ax + ox, p.Y() - ay + oy);
              if (turnsIn || turnsOut) steps.push_back(alongX ? p.X() : p.Y());
            }
            std::sort(steps.begin(), steps.end());
            for (const double s : steps)
              if (std::all_of(at.begin(), at.end(), [&](double v) { return std::abs(s - v) >= 300.0; })) at.push_back(s);
            std::sort(at.begin(), at.end());
            at.erase(std::unique(at.begin(), at.end(), [](double a, double b) { return std::abs(a - b) < 1.0; }), at.end());
            return at;
          };
          const std::vector<double> xs = stops(true), ys = stops(false);
          // The extension lines start beyond the side's own length (6 mm out, its value over it): from the site's edge, the
          // walls' and steps' lines ran through that value.
          const double past = T::sideOut + T::valueRoom;
          const double pastY = std::max(past * sp, farOut + T::valueRoom * sp), pastX = std::max(past * sp, farSide + T::valueRoom * sp);
          const double yFrom = below ? sy0 - pastY : sy1 + pastY, xFrom = right ? sx1 + pastX : sx0 - pastX;
          for (std::size_t k = 0; k + 1 < xs.size(); ++k) {
            if (xs[k + 1] - xs[k] < 1.0) continue;
            const gp_Pnt a(xs[k], yFrom, z), b(xs[k + 1], yFrom, z);
            onTier({uv(a), uv(b), offset(a, gp_Vec(0, yLine - a.Y(), 0)), grouped(xs[k + 1] - xs[k])}, -1);
          }
          for (std::size_t k = 0; k + 1 < ys.size(); ++k) {
            if (ys[k + 1] - ys[k] < 1.0) continue;
            const gp_Pnt c(xFrom, ys[k], z), d(xFrom, ys[k + 1], z);
            onTier({uv(c), uv(d), offset(c, gp_Vec(xLine - c.X(), 0, 0)), grouped(ys[k + 1] - ys[k])}, -1);
          }
        }
        all.Add(gp_Pnt(right ? xLine + 3.0 * sp : xLine - 3.0 * sp, below ? yLine - 3.0 * sp : yLine + 3.0 * sp, z));
      }
    }
    wallDistances = drawn > 0;
    // Lane siteplan1: a distance the outer chain gives too (the same length, the same way, across the same stretch of the site) is
    // not written again between the boundary and the wall.
    for (std::size_t k = distancesTo; k-- > distancesFrom;) {
      const DimensionMark& d = view.dimensions[k];
      const gp_Vec2d way(d.a, d.b);
      if (way.Magnitude() < 1.0) continue;
      const auto along = [&](const gp_Pnt2d& p) { return gp_Vec2d(d.a, p).Dot(way) / way.Magnitude(); };
      const bool again = std::any_of(view.dimensions.begin() + static_cast<std::ptrdiff_t>(distancesTo), view.dimensions.end(), [&](const DimensionMark& c) {
        const double p = along(c.a), q = along(c.b);
        return c.text == d.text && std::abs(std::min(p, q)) < 2.0 && std::abs(std::max(p, q) - way.Magnitude()) < 2.0;
      });
      if (again) view.dimensions.erase(view.dimensions.begin() + static_cast<std::ptrdiff_t>(k));
    }
  }

  // 3. The eaves' overhang: each roof's longest eave side (the roof's own values).
  {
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
    }
  }
  if (wallDistances) notes.push_back(dimensionNote);

  // 4. (lane siteplan1) The highest part's height is with the building's name (finishSitePlan).

  // Lane twozones1: the line between the two 用途地域 (the heights, the ratios and the 日影 are told by the part on each side).
  if (const doc::ZoneBorder border = doc::zoneBorder(document); border.two) {
    const doc::StraddledZones zones = doc::straddledZones(document);
    if (!border.open.empty()) {
      notes.push_back("要確認：敷地が 2 つの用途地域にまたがる。境の線は未入力");
    } else {
      // Lane blankwalk4: the 高度地区's border too, when it is this line.
      const bool district = doc::heightDistrictBorder(document).state == "zone";
      const std::string lineName = district ? "用途地域・高度地区の境界線" : "用途地域の境界線";
      for (const auto& l : border.lines) {
        Item line;
        line.kind = Item::Kind::Polyline;
        line.pen = Pen::Grid;
        line.points = {uv(l[0]), uv(l[1])};
        view.bracingMarks.push_back({gp_Pnt2d((line.points[0].X() + line.points[1].X()) / 2, (line.points[0].Y() + line.points[1].Y()) / 2), lineName, 2.5});
        view.items.push_back(std::move(line));
      }
      notes.push_back("一点鎖線：" + lineName + "（" + border.text + "。" + doc::useZoneName(zones.zone[0]) + "と" + doc::useZoneName(zones.zone[1]) + "）");
    }
  }

  // Lane auditfix1 (審査 A-10): the site's 高度地区 and its limit's formula. Lane siteplan1: its border line, when not given, is
  // told on the 計画概要's row of it (heightCheckRow).
  if (const std::string code = doc::siteHeightConditions(document).district; !code.empty() && code != "none") {
    std::string name = "その他の高度地区", formula = "限度の式は未入力";
    if (const doc::RegionHeightDistrict* rule = doc::heightDistrictByCode(code)) {
      name = rule->name;
      formula.clear();
      if (!rule->slant.empty()) formula = "北側の斜線 " + doc::slantText(rule->slant);
      if (rule->heightCapMm > 0) formula += (formula.empty() ? "" : "、") + std::string("絶対高さ ") + metres3(rule->heightCapMm) + " m";
      if (formula.empty()) formula = "限度の式は未入力";
    }
    notes.push_back("高度地区：" + name + "（" + formula + "）");
  }

  // 5., 6. (lane siteplan1) The height study's checked point and the daylight's distances are not on the 配置図: 規則第1条の3第6項 (what
  // one paper is to show need not be on it when another attached one shows it): the 計画概要's row (heightCheckRow) and the 採光の表.

  // 7. The wall setback's limit line (法54条, Zoning.h) and the 地区計画's 壁面の位置の限度の線 (細則 別表第1 (65), lane district2). Lane
  // siteplan1: one thin line, the stricter on each side (they ran side by side, each with its own dashes, words and note).
  {
    const doc::WallSetbackResult law = doc::wallSetbackCheck(document);
    const auto district = doc::districtWallLimits(document);
    const bool lawLine = law.applies && law.limitLine.size() >= 3;
    const auto draw = [&](const std::vector<gp_Pnt>& points, bool closed, const std::string& legend, const std::string& words) {
      Item limit;
      limit.kind = Item::Kind::Polyline;
      limit.pen = Pen::Hidden;
      limit.closed = closed;
      limit.dash = 4;  // a thin chain line: the dashes are the fire spread's, the heavy chain line is the boundary's
      limit.width = 0.18;
      limit.legend = legend;
      for (const gp_Pnt& p : points) limit.points.push_back(uv(p));
      // The words by the longest side, three quarters along.
      std::size_t longest = 0;
      double length = -1;
      for (std::size_t i = 0; i + (closed ? 0 : 1) < points.size(); ++i)
        if (const double l = points[i].Distance(points[(i + 1) % points.size()]); l > length) length = l, longest = i;
      const gp_Pnt &a = points[longest], &b = points[(longest + 1) % points.size()];
      view.items.push_back(std::move(limit));
      view.bracingMarks.push_back({uv(gp_Pnt(a.X() + (b.X() - a.X()) * 0.75, a.Y() + (b.Y() - a.Y()) * 0.75, z)), words, 2.5});
    };
    const auto metres1 = [](double mm) {
      char text[32];
      std::snprintf(text, sizeof text, "%.1f m", mm / 1000.0);
      return std::string(text);
    };
    doc::WallSetbackResult both;
    double road = 0, neighbor = 0;
    if (district && law.limitPieces.empty()) {
      road = std::max(district->roadMm, lawLine ? law.limitMm : 0.0), neighbor = std::max(district->neighborMm, lawLine ? law.limitMm : 0.0);
      both = doc::measureWallPosition(document, road, neighbor, true);
    }
    if (district && both.state.empty() && both.limitLine.size() >= 3) {
      const std::string sides = std::abs(road - neighbor) < 0.5 ? metres1(road)
                                                                 : "道路側 " + (road > 0 ? metres1(road) : std::string("なし")) + "・隣地側 " +
                                                                       (neighbor > 0 ? metres1(neighbor) : std::string("なし"));
      draw(both.limitLine, true, lawLine ? std::string(kWallSetbackLegend) + "・" + kDistrictWallLimitLegend : std::string(kDistrictWallLimitLegend),
           "外壁後退ライン " + sides);
      std::string nearest;
      for (const bool toRoad : {true, false})
        if (const auto& part = toRoad ? both.closestRoad : both.closestNeighbor)
          nearest += std::string(nearest.empty() ? "" : "・") + (toRoad ? "道路側 " : "隣地側 ") + grouped(toRoad ? part->roadMm : part->neighborMm);
      notes.push_back(std::string("外壁後退ライン（") + (lawLine ? "法54条・地区計画の厳しい方" : "地区計画") + "）：" + sides +
                      (nearest.empty() ? std::string() : "。外壁・柱の面から境界線まで最短 " + nearest + " mm"));
    } else if (lawLine) {
      draw(law.limitLine, true, kWallSetbackLegend, "外壁後退ライン " + metres1(law.limitMm));
      notes.push_back("外壁後退ライン（法54条）　" + law.state + "：" + law.summary);
    } else if (law.applies && !law.limitPieces.empty()) {  // lane blankwalk4: each 用途地域's part with its own limit
      for (const auto& [points, limitMm] : law.limitPieces) draw(points, false, kWallSetbackLegend, "外壁後退ライン " + metres1(limitMm));
      notes.push_back("外壁後退ライン（法54条）　" + law.state + "：" + law.summary);
    } else if (law.state == "未入力" || law.applies) {  // (applies: in two 用途地域, and where the line runs is not given)
      notes.push_back("外壁の後退距離（法54条）：" + law.summary);
    }
  }
  // 8. Lane refcompare1: the main entrance (▲) and the way from the exits to the road (令第128条; 規則第1条の3 表二「令第五章第六節の
  // 規定が適用される建築物」配置図「敷地内における通路の幅員」).
  {
    if (const auto entrance = doc::mainEntrance(document)) {
      const gp_Pnt foot(entrance->at.X(), entrance->at.Y(), z);
      const gp_Vec side(-entrance->out.Y(), entrance->out.X(), 0);
      const auto at = [&](double out, double across) { return uv(foot.Translated(entrance->out * (out * sp) + side * (across * sp))); };
      Item mark;
      mark.kind = Item::Kind::Polyline;
      mark.pen = Pen::Visible;
      mark.closed = true;
      mark.points = {at(0.6, 0), at(3.0, 1.4), at(3.0, -1.4)};
      Item solid = mark;  // lane siteplan1: a solid ▲
      solid.kind = Item::Kind::Fill;
      solid.rgb = 0x000000;
      view.items.push_back(std::move(solid));
      view.items.push_back(std::move(mark));
      View::BracingMark words;
      words.at = at(4.8, 0), words.text = "主な出入口", words.height = 2.5;
      words.target = at(3.0, 0);
      view.bracingMarks.push_back(std::move(words));
    }
    const doc::SitePassages given = doc::sitePassagesOf(document);
    for (const doc::SitePassage& p : given.passages) {
      const double half = p.widthMm / 2;
      for (const double by : half > 0 ? std::vector<double>{half, -half} : std::vector<double>{0.0}) {
        Item edge;
        edge.kind = Item::Kind::Polyline;
        edge.pen = Pen::Hidden;
        edge.dash = 2;  // lane siteplan1: dots (two dots and a dash are the fire spread's 5 m)
        edge.width = 0.18;
        edge.legend = kSitePassageLegend;
        for (const auto& q : by == 0.0 ? p.points : doc::offsetFenceLine(p.points, by)) {
          const gp_Pnt at(q[0], q[1], z);
          all.Add(at);
          edge.points.push_back(uv(at));
        }
        view.items.push_back(std::move(edge));
      }
      std::size_t longest = 1;
      const auto length = [&](std::size_t i) { return std::hypot(p.points[i][0] - p.points[i - 1][0], p.points[i][1] - p.points[i - 1][1]); };
      for (std::size_t i = 2; i < p.points.size(); ++i)
        if (length(i) > length(longest)) longest = i;
      const gp_Pnt2d mid = uv(gp_Pnt((p.points[longest][0] + p.points[longest - 1][0]) / 2, (p.points[longest][1] + p.points[longest - 1][1]) / 2, z));
      View::BracingMark words;
      words.at = mid, words.height = 2.5, words.target = mid;
      words.text = "通路（令128条）有効幅 " + (p.widthMm > 0 ? grouped(p.widthMm) : std::string("未入力"));
      view.bracingMarks.push_back(std::move(words));
    }
    const doc::SitePassageReview review = doc::sitePassageReview(document);
    // Lane siteplan1: a passage as wide as it is to be is said on the drawing alone.
    const bool wide = !given.passages.empty() && std::all_of(given.passages.begin(), given.passages.end(), [&](const doc::SitePassage& p) {
      return p.widthMm > 0 && p.widthMm >= review.requiredMm;
    });
    if (!wide && (review.applies == "適用" || !given.passages.empty())) {
      std::string words = "敷地内の通路（令128条";
      if (review.applies == "適用") words += "、幅員 " + grouped(review.requiredMm) + " mm 以上）：";
      else words += "）：";
      if (given.passages.empty()) words += "未入力";
      for (std::size_t i = 0; i < review.words.size(); ++i) words += (i ? "／" : "") + review.words[i];
      notes.push_back(words);
    }
  }
  for (auto& note : notes) view.calculationNotes.push_back(std::move(note));
  return wallDistances;
}

}  // namespace sbr::draw::detail

namespace sbr::doc {
// Lane siteplan1: the north slant's (or the height district's) checked point, the top point nearest its limit, and the 高度地区's
// border: a row of the 計画概要 (they were drawn on the 配置図). Empty: no study kept and no 高度地区.
std::vector<std::string> heightCheckRow(const Document& document) {
  using namespace sbr::draw::detail;
  const std::string code = siteHeightConditions(document).district;
  const bool inDistrict = !code.empty() && code != "none";
  std::string name = inDistrict ? "高度地区の検討位置" : "北側斜線の検討位置", content, note;
  if (const auto study = savedHeightStudy(document); study && (study->district || study->northRiseMm) && !study->boundaries.empty()) {
    const auto points = topPoints(document, study->groundZMm);
    const auto geometryAt = northHeightAt(document, study->boundaries, points, study->groundZMm, study->northRiseMm.value_or(5000.0));
    std::optional<std::vector<HeightDistrictSample>> district;
    if (study->district)
      if (auto d = heightDistrictAt(document, study->boundaries, points, study->groundZMm, study->singleNorthRoadConfirmed)) district = d.value();
    if (geometryAt) {
      const auto& samples = geometryAt.value();
      std::optional<std::size_t> pick;
      double margin = 0;
      for (std::size_t i = 0; i < points.size() && i < samples.size(); ++i) {
        const auto& g = samples[i];
        if (!g.referencePoint || !g.distanceMm) continue;
        const std::optional<double> limit = study->district ? (district && i < district->size() ? (*district)[i].slantLimitZMm : std::nullopt) : g.limitZMm;
        if (!limit) continue;
        const double left = *limit - points[i].Z();
        if (!pick || left < margin) pick = i, margin = left;
      }
      if (pick) {
        const double height = points[*pick].Z() - study->groundZMm;
        if (!study->district) name = "北側斜線の検討位置";
        content = "北へ " + grouped(*samples[*pick].distanceMm) + " mm、高さ " + metres3(height) + " m／限度 " + metres3(height + margin) + " m";
        note = "屋根・壁の頂点で制限に一番近い所（参考）";
        if (const std::string from = heightStudyGroundNote(document); !from.empty()) note += "。" + from;
      }
    }
  }
  if (inDistrict) note += (note.empty() ? "" : "。") + heightDistrictBorder(document).words;
  if (content.empty() && !inDistrict) return {};
  return {name, content.empty() ? "未評価" : content, note};
}
}  // namespace sbr::doc

namespace sbr::draw::detail {

// Lane siteplan1 (規則1条の3 表一（い） 配置図「土地の高低」): the ground's height round the building, one mark for each stretch of one
// height; the measured points themselves are the 地盤面算出表's.
void addGroundHeights(const std::vector<gp_Pnt2d>& points, const std::vector<double>& heightsMm, View& view) {
  const std::size_t n = std::min(points.size(), heightsMm.size());
  if (n < 3) return;
  const auto key = [&](std::size_t i) { return std::llround(heightsMm[i % n] / 10.0); };
  std::vector<std::size_t> shown;
  std::size_t start = 0;
  while (start < n && key(start) == key(start + n - 1)) ++start;
  if (start == n) {
    shown.push_back(0);
  } else {
    for (std::size_t i = start; i < start + n;) {
      std::size_t end = i;
      while (end + 1 < start + n && key(end + 1) == key(i)) ++end;
      shown.push_back((i + (end - i) / 2) % n);
      i = end + 1;
    }
  }
  if (shown.size() > 6) {  // a slope: the building's four corners, the lowest and the highest
    shown.clear();
    for (const auto& [x, y] : {std::pair{-1.0, -1.0}, std::pair{1.0, -1.0}, std::pair{1.0, 1.0}, std::pair{-1.0, 1.0}}) {
      std::size_t best = 0;
      for (std::size_t i = 1; i < n; ++i)
        if (points[i].X() * x + points[i].Y() * y > points[best].X() * x + points[best].Y() * y + 1.0) best = i;
      shown.push_back(best);
    }
    const auto [low, high] = std::minmax_element(heightsMm.begin(), heightsMm.begin() + static_cast<std::ptrdiff_t>(n));
    for (const auto& at : {low, high})
      if (const auto i = static_cast<std::size_t>(at - heightsMm.begin()); std::none_of(shown.begin(), shown.end(), [&](std::size_t k) { return key(k) == key(i); }))
        shown.push_back(i);
    std::sort(shown.begin(), shown.end());
    shown.erase(std::unique(shown.begin(), shown.end()), shown.end());
  }
  for (const std::size_t i : shown) {
    const long long h = std::llround(heightsMm[i]);
    char text[48];
    std::snprintf(text, sizeof text, "地盤 %s%.3f", h > 0 ? "+" : h < 0 ? "-" : "±", std::llabs(h) / 1000.0);
    view.bracingMarks.push_back(View::BracingMark::led(points[i], points[i], text, 2.5));
  }
}

// Lane siteplan1: the site plan's own words, the drawing else finished: the fire spread lines and the road's centre named on the
// line (it stops at them), the building's name, storeys and heights in it (規則1条の3 表一（い）「申請に係る建築物と他の建築物との別」「申請に係る
// 建築物の各部分の高さ」). The roofs' thin lines stop at these words.
void finishSitePlan(const doc::Document& document, const ViewSpec& spec, View& view) {
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  constexpr double kHigh = 2.5;
  const auto widthOf = [&](const std::string& words) {
    double w = 0;
    for (const char c : words)
      if (const auto u = static_cast<unsigned char>(c); (u & 0xC0) != 0x80) w += u >= 0xE0 ? 1.0 : 0.6;
    return w * kHigh * sp;
  };
  const auto isRoof = [](const Item& i) { return i.pen == Pen::Visible && i.dash == 5; };
  const auto isSetback = [](const Item& i) { return i.pen == Pen::Hidden && i.dash == 4 && !i.legend.empty(); };
  const auto isFire = [](const Item& i) { return i.pen == Pen::FireLimit3 || i.pen == Pen::FireLimit5; };
  std::vector<Item> dimensionLines;
  for (const DimensionMark& d : view.dimensions) {
    const gp_Pnt2d a(d.a.XY() + d.offset.XY()), b(d.b.XY() + d.offset.XY());
    dimensionLines.push_back(segment(Pen::Dimension, a, b));
    dimensionLines.push_back(segment(Pen::Dimension, d.a, a));
    dimensionLines.push_back(segment(Pen::Dimension, d.b, b));
  }
  std::vector<Item> words;
  // The building: the largest of its filled outlines.
  const std::vector<gp_Pnt2d>* outline = nullptr;
  double largest = 0;
  for (const Item& i : view.items) {
    if (i.kind != Item::Kind::Fill || i.rgb != kSiteBuildingFill || i.points.size() < 3) continue;
    double twice = 0;
    for (std::size_t k = 0; k < i.points.size(); ++k) {
      const gp_Pnt2d &p = i.points[k], &q = i.points[(k + 1) % i.points.size()];
      twice += p.X() * q.Y() - q.X() * p.Y();
    }
    if (std::abs(twice) > largest) largest = std::abs(twice), outline = &i.points;
  }
  if (outline) {
    std::vector<std::string> lines{"申請建物"};
    const auto given = doc::projectOutline(document);
    const auto structure = given.find("structure");
    const std::size_t storeys = doc::storeysAboveGround(document).size();
    std::string kind = structure != given.end() ? structure->second : std::string();
    if (storeys > 0) kind += (kind.empty() ? "" : " ") + (storeys == 1 ? std::string("平家建") : std::to_string(storeys) + " 階建");
    if (!kind.empty()) lines.push_back(kind);
    const doc::ShadowMeasure measure = doc::shadowMeasure(document);
    if (measure.known && measure.heightMm) lines.push_back("最高の高さ " + metres3(*measure.heightMm) + " m");
    if (measure.known && measure.eaveMm) lines.push_back("軒の高さ " + metres3(*measure.eaveMm) + " m");
    double wide = 0;
    for (const std::string& l : lines) wide = std::max(wide, widthOf(l));
    const double step = 4.0 * sp, high = step * static_cast<double>(lines.size());
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt2d& p : *outline) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    std::optional<gp_Pnt2d> best;
    std::size_t fewest = 0;
    for (const double v : {0.5, 0.42, 0.58, 0.34, 0.66, 0.26, 0.74, 0.18, 0.82})
      for (const double u : {0.5, 0.42, 0.58, 0.34, 0.66, 0.26, 0.74}) {
        const gp_Pnt2d c(x0 + (x1 - x0) * u, y0 + (y1 - y0) * v);
        std::size_t crossed = 0;
        bool fits = true;
        for (std::size_t k = 0; k < lines.size() && fits; ++k) {
          Item label;
          label.kind = Item::Kind::Text, label.text = std::string(), label.height = kHigh, label.hAlign = 1, label.vAlign = 1;
          label.text = lines[k];
          label.points = {gp_Pnt2d(c.X(), c.Y() + high / 2 - step * (static_cast<double>(k) + 0.5))};
          fits = textFitsInside(label, *outline, sp, 1.0);
          for (const Item& i : view.items)
            if (!isRoof(i) && !(i.kind == Item::Kind::Fill && i.rgb == kSiteBuildingFill) && !textIsClear(label, {i}, sp, 0.5)) crossed += isFire(i) ? 1 : 20;
          for (const Item& i : dimensionLines)
            if (!textIsClear(label, {i}, sp, 0.5)) crossed += 20;
        }
        if (fits && (!best || crossed < fewest)) best = c, fewest = crossed;
      }
    if (best)
      for (std::size_t k = 0; k < lines.size(); ++k) {
        Item label;
        label.kind = Item::Kind::Text, label.pen = Pen::Text, label.text = lines[k], label.height = kHigh, label.hAlign = 1, label.vAlign = 1;
        label.points = {gp_Pnt2d(best->X(), best->Y() + high / 2 - step * (static_cast<double>(k) + 0.5))};
        words.push_back(std::move(label));
      }
  }
  // Names on lines: the longest stretches first, at the place along them clear of everything but the line itself and the roofs.
  const auto nameOn = [&](const std::string& text, const auto& own, bool led, double beside = 0.0) {
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> stretches;
    for (const Item& i : view.items) {
      if ((i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) || !own(i)) continue;
      for (std::size_t k = 0; k + 1 < i.points.size(); ++k) stretches.emplace_back(i.points[k], i.points[k + 1]);
      if (i.closed && i.points.size() > 2) stretches.emplace_back(i.points.back(), i.points.front());
    }
    if (stretches.empty()) return false;
    // (the ones lying along the paper first: read without turning it)
    const auto level = [](const auto& s) { return std::abs(s.second.Y() - s.first.Y()) < 0.2 * std::abs(s.second.X() - s.first.X()); };
    std::stable_sort(stretches.begin(), stretches.end(), [&](const auto& a, const auto& b) {
      if (level(a) != level(b)) return level(a);
      return a.first.Distance(a.second) > b.first.Distance(b.second) + 1.0;
    });
    std::vector<Item> others = dimensionLines;
    for (const Item& i : view.items)
      if (!own(i) && !isRoof(i)) others.push_back(i);
    others.insert(others.end(), words.begin(), words.end());
    const double wide = widthOf(text);
    for (const auto& [a, b] : stretches) {
      const double length = a.Distance(b);
      if (length < wide + 4.0 * sp) continue;
      Item label;
      label.kind = Item::Kind::Text, label.pen = Pen::Text, label.text = text, label.height = kHigh, label.hAlign = 1, label.vAlign = 1;
      label.angle = std::atan2(b.Y() - a.Y(), b.X() - a.X());
      if (label.angle > M_PI / 2 + 1e-6) label.angle -= M_PI;
      if (label.angle <= -M_PI / 2 + 1e-6) label.angle += M_PI;
      for (int k = 0; k <= 20; ++k) {
        const double t = 0.5 + (k % 2 ? 1 : -1) * ((k + 1) / 2) * 0.045;
        if (std::min(t, 1 - t) * length < wide / 2 + 2.0 * sp) break;
        const gp_Pnt2d on(a.XY() + (b.XY() - a.XY()) * t);
        const gp_Vec2d across = gp_Vec2d(a.Y() - b.Y(), b.X() - a.X()) / length * (beside * sp);
        for (const double way : beside > 0 ? std::vector<double>{1.0, -1.0} : std::vector<double>{0.0}) {
          label.points = {on.Translated(across * way)};
          if (!textIsClear(label, others, sp, beside > 0 ? 0.3 : 0.5)) continue;
          words.push_back(std::move(label));
          return true;
        }
      }
    }
    if (!led) return false;
    const gp_Pnt2d mid((stretches.front().first.XY() + stretches.front().second.XY()) / 2);
    view.bracingMarks.push_back(View::BracingMark::led(mid, mid, text, kHigh));
    return true;
  };
  nameOn("延焼ライン 1階 3m", [](const Item& i) { return i.pen == Pen::FireLimit3; }, true);
  nameOn("延焼ライン 2階 5m", [](const Item& i) { return i.pen == Pen::FireLimit5; }, true);
  nameOn("道路中心線", [](const Item& i) { return i.pen == Pen::Grid && i.kind == Item::Kind::Line; }, false);
  const auto words1 = [&](const auto& which) {  // the one mark of these words
    auto found = view.bracingMarks.end();
    for (auto it = view.bracingMarks.begin(); it != view.bracingMarks.end(); ++it)
      if (which(*it)) {
        if (found != view.bracingMarks.end()) return view.bracingMarks.end();
        found = it;
      }
    return found;
  };
  if (const auto it = words1([](const View::BracingMark& m) { return m.text.rfind("外壁後退ライン ", 0) == 0; }); it != view.bracingMarks.end())
    if (nameOn(it->text, isSetback, false)) view.bracingMarks.erase(it);
  // A pipe's words along the pipe, beside it: once for the pipes with the same words (each 竪樋's short pipe had its own leader).
  const auto pipeOf = [&](const View::BracingMark& m) {
    std::pair<const Item*, double> pipe{nullptr, 0.0};
    if (m.target)
      for (const Item& i : view.items) {
        if (i.legend != kDrainRouteLegend) continue;
        for (std::size_t p = 0; p + 1 < i.points.size(); ++p) {
          const gp_Pnt2d &a = i.points[p], &b = i.points[p + 1];
          if (a.Distance(*m.target) + b.Distance(*m.target) - a.Distance(b) < 1.0 && std::min(a.Distance(*m.target), b.Distance(*m.target)) > 1.0) pipe = {&i, a.Distance(b)};
        }
      }
    return pipe;
  };
  std::map<std::string, std::vector<std::pair<double, std::size_t>>> pipes;  // the words: the pipes, by length
  for (std::size_t k = 0; k < view.bracingMarks.size(); ++k)
    if (const auto pipe = pipeOf(view.bracingMarks[k]); pipe.first) pipes[view.bracingMarks[k].text].emplace_back(pipe.second, k);
  std::set<std::size_t> gone;
  for (auto& [text, of] : pipes) {
    std::stable_sort(of.begin(), of.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    const std::string said = of.size() > 1 ? text + "（各所）" : text;
    bool named = false;
    for (const auto& [length, k] : of) {
      const Item* pipe = pipeOf(view.bracingMarks[k]).first;
      if (!named) named = nameOn(said, [&](const Item& i) { return &i == pipe; }, false, 2.0);
    }
    for (std::size_t n = named ? 0 : 1; n < of.size(); ++n) gone.insert(of[n].second);
    if (!named) view.bracingMarks[of.front().second].text = said;
  }
  for (auto it = gone.rbegin(); it != gone.rend(); ++it) view.bracingMarks.erase(view.bracingMarks.begin() + static_cast<std::ptrdiff_t>(*it));
  // The parking and the other works' words in them, where there is room.
  for (std::size_t k = view.bracingMarks.size(); k-- > 0;) {
    const View::BracingMark m = view.bracingMarks[k];
    if (!m.area) continue;
    const auto isWork = [](const Item& i) { return i.pen == Pen::Visible && i.rgb == 0x707070 && i.closed && i.points.size() > 2; };
    const auto within = [&](const Item& i) {
      bool in = false;
      for (std::size_t a = 0, b = i.points.size() - 1; a < i.points.size(); b = a++)
        if ((i.points[a].Y() > m.at.Y()) != (i.points[b].Y() > m.at.Y()) &&
            m.at.X() < (i.points[b].X() - i.points[a].X()) * (m.at.Y() - i.points[a].Y()) / (i.points[b].Y() - i.points[a].Y()) + i.points[a].X())
          in = !in;
      return in;
    };
    const auto it = std::find_if(view.items.begin(), view.items.end(), [&](const Item& i) { return isWork(i) && within(i); });
    if (it == view.items.end()) continue;
    std::vector<Item> others = dimensionLines;
    for (const Item& i : view.items)
      if (&i != &*it && !isRoof(i)) others.push_back(i);
    others.insert(others.end(), words.begin(), words.end());
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt2d& p : it->points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    bool put = false;
    for (const double angle : {0.0, M_PI / 2})
      for (const double v : {0.5, 0.4, 0.6, 0.3, 0.7, 0.2, 0.8, 0.1, 0.9})
        for (const double u : {0.5, 0.4, 0.6, 0.3, 0.7, 0.2, 0.8}) {
          if (put) continue;
          Item label;
          label.kind = Item::Kind::Text, label.pen = Pen::Text, label.text = m.text, label.height = kHigh, label.hAlign = 1, label.vAlign = 1, label.angle = angle;
          label.points = {gp_Pnt2d(x0 + (x1 - x0) * u, y0 + (y1 - y0) * v)};
          if (!textFitsInside(label, it->points, sp, 0.5) || !textIsClear(label, others, sp, 0.5)) continue;
          words.push_back(std::move(label));
          put = true;
        }
    if (put || m.text.rfind("アプローチ", 0) == 0) view.bracingMarks.erase(view.bracingMarks.begin() + static_cast<std::ptrdiff_t>(k));
  }
  // The road is for its own words (its kind, width, level, the public sewer), the building for its name and heights: every other
  // word beside what it names, or in the room left and right of the site.
  std::vector<std::vector<gp_Pnt2d>> roads, off;
  if (const auto& site = document.settings().siteBoundary)
    if (const auto geometry = document.siteBoundaryGeometry(site->outline)) {
      const gp_Pnt o = spec.frame.Location();
      const auto uv = [&](const gp_Pnt& p) { return gp_Pnt2d(gp_Vec(o, p).Dot(gp_Vec(spec.frame.XDirection())), gp_Vec(o, p).Dot(gp_Vec(spec.frame.YDirection()))); };
      for (const auto& r : document.siteRoadEdges(*geometry)) {
        gp_Vec along(r.edge[0], r.edge[1]);
        along.SetZ(0);
        if (!r.road || r.road->widthMm <= 0 || along.Magnitude() < 1.0) continue;
        along.Normalize();
        const gp_Vec out = doc::detail::siteOutward(geometry->vertices, r.edge[0], r.edge[1]) * r.road->widthMm;
        const gp_Pnt a = r.edge[0].Translated(along * -1500.0), b = r.edge[1].Translated(along * 1500.0);
        roads.push_back({uv(a), uv(b), uv(b.Translated(out)), uv(a.Translated(out))});
      }
    }
  const auto inside = [](const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& ring) {
    bool in = false;
    for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
      if ((ring[i].Y() > p.Y()) != (ring[j].Y() > p.Y()) &&
          p.X() < (ring[j].X() - ring[i].X()) * (p.Y() - ring[i].Y()) / (ring[j].Y() - ring[i].Y()) + ring[i].X())
        in = !in;
    return in;
  };
  for (const Item& i : view.items)
    if (i.kind == Item::Kind::Fill && i.rgb == kSiteBuildingFill && i.points.size() > 2) off.push_back(i.points);
  for (View::BracingMark& m : view.bracingMarks) {
    if (m.beside) {  // a porch or outside steps: led from it as the others (its words went out over the road on a long leader)
      m.beside = false, m.area = true;
      m.at = gp_Pnt2d((m.lo.XY() + m.hi.XY()) / 2);
      m.target = m.at;
    }
    const gp_Pnt2d tip = m.target.value_or(m.at);
    // (the public basin and sewer, the road's level; a fence or a wall on the boundary is the site's)
    const bool ofRoad = m.text.rfind("塀", 0) != 0 && m.text.rfind("擁壁", 0) != 0 && std::any_of(roads.begin(), roads.end(), [&](const auto& r) { return inside(tip, r); });
    m.notIn = off;
    if (!ofRoad) m.notIn.insert(m.notIn.end(), roads.begin(), roads.end());
    m.offAreas = true;
    m.longer.clear();
  }
  // The works' sides along the site's boundary: the boundary's line alone (the two over each other read as an unbroken one).
  std::vector<std::array<gp_Pnt2d, 2>> boundary;
  for (const Item& i : view.items)
    if (i.pen == Pen::Boundary)
      for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k) boundary.push_back({i.points[k], i.points[(k + 1) % i.points.size()]});
  const auto onBoundary = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
    return std::any_of(boundary.begin(), boundary.end(), [&](const auto& s) {
      const double l = s[0].Distance(s[1]);
      const auto off = [&](const gp_Pnt2d& x) { return std::abs(gp_Vec2d(s[0], s[1]).Crossed(gp_Vec2d(s[0], x))) / std::max(l, 1.0); };
      const auto at = [&](const gp_Pnt2d& x) { return gp_Vec2d(s[0], s[1]).Dot(gp_Vec2d(s[0], x)) / std::max(l, 1.0); };
      const double reach = 0.8 * sp;
      return off(p) < reach && off(q) < reach && std::min(at(p), at(q)) > -reach && std::max(at(p), at(q)) < l + reach;
    });
  };
  // The roofs' lines stop at them.
  std::vector<const Item*> pointers;
  for (const Item& w : words) pointers.push_back(&w);
  std::vector<Item> kept;
  kept.reserve(view.items.size());
  for (Item& i : view.items) {
    const bool work = i.pen == Pen::Visible && i.rgb == 0x707070;
    if ((!isRoof(i) && !isSetback(i) && !work) || (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) || i.points.size() < 2) {
      kept.push_back(std::move(i));
      continue;
    }
    std::vector<gp_Pnt2d> points = i.points;
    if (i.closed) points.push_back(points.front());
    // What is left of it, run by run (a line broken at one word stays one line, its dashes going on round the corners).
    std::vector<std::vector<gp_Pnt2d>> runs;
    bool whole = true;
    for (std::size_t k = 0; k + 1 < points.size(); ++k) {
      // (a roof's fascia at its corners is a tick at this scale)
      if ((work && onBoundary(points[k], points[k + 1])) || (isRoof(i) && points[k].Distance(points[k + 1]) < 1.5 * sp)) {
        whole = false;
        continue;
      }
      const auto pieces = clearOfText(points[k], points[k + 1], pointers, sp, isRoof(i) ? 0.3 : 0.8);
      whole = whole && pieces.size() == 1 && pieces.front().first.Distance(points[k]) < 1e-6 && pieces.front().second.Distance(points[k + 1]) < 1e-6;
      for (const auto& [p, q] : pieces)
        if (!runs.empty() && runs.back().back().Distance(p) < 1e-6) runs.back().push_back(q);
        else runs.push_back({p, q});
    }
    if (whole) {
      kept.push_back(std::move(i));
      continue;
    }
    if (i.closed && runs.size() > 1 && runs.back().back().Distance(runs.front().front()) < 1e-6) {
      runs.back().insert(runs.back().end(), runs.front().begin() + 1, runs.front().end());
      runs.erase(runs.begin());
    }
    for (auto& run : runs) {
      Item piece = i;
      piece.kind = run.size() == 2 ? Item::Kind::Line : Item::Kind::Polyline, piece.closed = false, piece.points = std::move(run);
      kept.push_back(std::move(piece));
    }
  }
  view.items = std::move(kept);
  for (Item& w : words) view.items.push_back(std::move(w));
  view.symbols.insert("site_plan");  // the legend: no rows of the pens' general names (隠れ線, 通り芯)
}

// The parts on the roofs (docs/lanes/roofparts1.md): their shapes are drawn with the building's; each kind named once, on
// the part nearest to the viewer that is on this side of its roof.
void addRoofPartElevationMarks(const doc::Document& document, const ViewSpec& spec, View& view) {
  const Uv uv(spec.frame);
  const gp_Dir towards = spec.frame.Direction();  // to the viewer
  std::map<std::string, std::pair<double, gp_Pnt>> nearest;
  for (const doc::PlacedRoofPart& p : doc::roofParts(document)) {
    if (!p.lost.empty() || p.plan.empty()) continue;
    const doc::Object* o = document.find(p.id);
    const Bnd_Box b = document.worldBounds(*o);
    if (b.IsVoid()) continue;
    if (p.spec.line == "eave" && p.spec.way[0] * towards.X() + p.spec.way[1] * towards.Y() < 0.7) continue;
    gp_Pnt at((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2);
    if (p.spec.kind == "skylight") {
      // Seen only from the side its slope faces: its lower edge towards the viewer.
      const gp_Vec up(p.plan.front().points[0], p.plan.front().points[3]);
      if (up.X() * towards.X() + up.Y() * towards.Y() > -0.3 * std::hypot(up.X(), up.Y())) continue;
    }
    if (p.spec.kind == "roof_gutter" || p.spec.kind == "snow_guard") {
      const gp_Pnt &a = p.plan.front().points[0], &c = p.plan.front().points[1];
      at = gp_Pnt(a.XYZ() * 0.7 + c.XYZ() * 0.3);
    }
    const double depth = uv.depth(at);
    const auto known = nearest.find(p.spec.kind);
    if ((known == nearest.end() || depth > known->second.first + 1.0) &&
        detail::seenFromViewer(document, at.Translated(gp_Vec(towards) * 100.0), towards, p.id, 1e7)) nearest[p.spec.kind] = {depth, at};
  }
  for (const auto& [kind, where] : nearest)
    view.bracingMarks.push_back({uv(where.second), doc::roofPartWord(kind), 2.5});
}

std::vector<bool> addElevationSiteMarks(const doc::Document& document, const ViewSpec& spec, double groundZ, double left, double right,
                                        View& view, double& u0, double& u1) {
  if (spec.kind != ViewKind::Elevation) return {};
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const Uv uv(spec.frame);
  const gp_Dir towards = spec.frame.Direction();  // to the viewer
  const auto vAt = [&](double zz) { return uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), zz)).Y(); };

  // ★ The daylight's vertical distances of the openings on this side (one per distance).
  {
    std::set<long long> shown;
    int drawn = 0;
    // Lane drawreview7: a window of a 中庭 (the near wing before it) is not on this elevation: its ★H stood on the near wall's
    // window. Its value among the notes.
    std::string behind;
    const auto rows = doc::openingSchedule(document).rows;
    for (const auto& e : habitableDaylight(document)) {
      if (gp_Vec(e.outward).Dot(gp_Vec(towards)) < 0.7) continue;
      const auto row = std::find_if(rows.begin(), rows.end(), [&](const doc::OpeningRow& r) { return r.host == e.host && r.openingId == e.openingId; });
      if (row != rows.end() && !detail::openingSeenAt(document, rows, *row, towards)) {
        const std::string one = e.mark + " " + grouped(e.vertical);
        if (("・" + behind + "・").find("・" + one + "・") == std::string::npos) behind += (behind.empty() ? "" : "・") + one;
        continue;
      }
      if (!shown.insert(std::llround(e.vertical / 10.0)).second || drawn >= 8) continue;
      const double u = uv(e.centre).X();
      view.items.push_back(segment(Pen::Dimension, gp_Pnt2d(u, vAt(e.centre.Z())), gp_Pnt2d(u, vAt(e.top.Z()))));
      // Lane sheeteyes2 (例題N: a 1階 window's 5,427 pointed at the window over it): at its own opening's end of the line.
      const double up = std::min((vAt(e.top.Z()) - vAt(e.centre.Z())) / 2, 300.0);
      view.bracingMarks.push_back({gp_Pnt2d(u, vAt(e.centre.Z()) + up), "★H " + grouped(e.vertical), 2.5});
      // Else beside its own line, just over the opening: a leader round about went through the next window (例題E・F).
      for (double dv = 700.0; dv < std::min(vAt(e.top.Z()) - vAt(e.centre.Z()) - 200.0, 2000.0); dv += 100.0)
        for (const double side : {7.5, -7.5}) view.bracingMarks.back().others.push_back(gp_Pnt2d(u + side * sp, vAt(e.centre.Z()) + dv));
      ++drawn;
    }
    if (drawn > 0)
      view.calculationNotes.push_back("★：採光の垂直距離（令20条2項1号：開口部の中心から直上の建築物の部分まで）。水平距離は採光・換気計算表");
    if (!behind.empty()) view.calculationNotes.push_back("手前の棟に隠れてこの図に見えない窓の採光の垂直距離（★と同じ取り方、mm）：" + behind);
  }

  // The fences (塀) as given (set_site_fences): the block part and the fence above it, from the ground line; one behind the
  // building only where it is past the building's ends. A fence to be removed (撤去) is not drawn.
  const auto fences = doc::siteFencesOf(document);
  std::vector<bool> named(fences.fences.size(), false);
  if (fences.fences.empty()) return named;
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
  for (std::size_t index = 0; index < fences.fences.size(); ++index) {
    const doc::SiteFence& f = fences.fences[index];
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
      // lane drawpolish2: on its top (1.5 mm over it, the leader's dot was on nothing)
      view.bracingMarks.push_back({gp_Pnt2d(labelU, vAt(groundZ + fenceTop)), text, 2.5});
      named[index] = true;
    }
    if (seen) ++drawn;
  }
  if (drawn > 0) view.calculationNotes.push_back("塀：入力した塀（set_site_fences）の高さで、地盤線から描いた（撤去する塀は描かない）");
  return named;
}

// Lane layout (例題H の 2 回目の比べ D「線の種類」、熊本の作成例 0-4): the building on the site plan as a site plan draws it: the
// walls' outline (on the wall lines 壁芯, as the outer sizes measure it) thick, the roofs seen from above thin
// (lane siteplan1; they were dashed: their eaves, hips and ridges over the walls). Before, the roofs were the solid lines and the walls under them
// the hidden (grey dashed) ones: the outline and the roof could not be told apart. A line is the roof's when it lies on a
// roof's plan box; the hidden lines there (the walls and floors under the roof) give way to the outline drawn here.
void siteBuildingLines(const doc::Document& document, const ViewSpec& spec, std::vector<Item>& visible, std::vector<Item>& hidden,
                       std::vector<Item>& outline) {
  const Uv uv(spec.frame);
  std::vector<std::array<double, 4>> roofs;  // u0, v0, u1, v1
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id) || attributeOf(o, "kind") != "roof") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    std::array<double, 4> box{1e300, 1e300, -1e300, -1e300};
    for (const double x : {x0, x1})
      for (const double y : {y0, y1}) {
        const gp_Pnt2d p = uv(gp_Pnt(x, y, z1));
        box[0] = std::min(box[0], p.X()), box[1] = std::min(box[1], p.Y()), box[2] = std::max(box[2], p.X()), box[3] = std::max(box[3], p.Y());
      }
    roofs.push_back(box);
  }
  std::vector<std::vector<gp_Pnt2d>> walls;
  for (const doc::FloorLevel& l : document.settings().levels)
    for (const auto& loop : doc::Modeler::enclosedOutlines(document, l.elevation)) {
      std::vector<gp_Pnt2d> points;
      for (const gp_Pnt& p : loop) points.push_back(uv(p));
      if (points.size() >= 3) walls.push_back(std::move(points));
    }
  if (roofs.empty() || walls.empty()) return;
  const auto onRoof = [&](const gp_Pnt2d& p) {
    for (const auto& r : roofs)
      if (p.X() >= r[0] - 1.0 && p.X() <= r[2] + 1.0 && p.Y() >= r[1] - 1.0 && p.Y() <= r[3] + 1.0) return true;
    return false;
  };
  const auto allOnRoof = [&](const Item& i) {
    if (i.points.empty()) return false;
    for (const gp_Pnt2d& p : i.points)
      if (!onRoof(p)) return false;
    return true;
  };
  // Lane sheeteyes2 (例題G の A-24): a bay window under the eaves went with the lines the roof hides, though it is the part of the
  // house nearest the neighbour (its distance is the one in the opening's 延焼 table): its outside, from the wall round.
  std::vector<Item> bays;
  for (const doc::BayWindowInfo& b : doc::bayWindowsIn(document)) {
    if (!document.isVisible(b.id) || b.outline.size() < 3) continue;
    Item bay;
    bay.kind = Item::Kind::Polyline;
    bay.pen = Pen::Cut;
    for (std::size_t k = 1; k <= b.outline.size(); ++k) bay.points.push_back(uv(b.outline[k % b.outline.size()]));
    bays.push_back(std::move(bay));
  }
  for (Item& i : visible)
    if (allOnRoof(i)) {
      // Lane siteplan1 (the owner: 「屋根伏せが点線て」): a roof seen from above is seen: thin and unbroken (dash 5), no legend row.
      i.pen = Pen::Visible;
      i.width = 0.13;
      i.dash = 5;
    }
  hidden.erase(std::remove_if(hidden.begin(), hidden.end(), allOnRoof), hidden.end());
  // Lane housefix2: the building's outline is its outer walls' (the rooms' own where the outer walls cannot be told: every
  // partition of both storeys was on the site plan). Lane siteplan1: of all the storeys together, one thick outline: what lies
  // within another storey's is left out, and what two share is drawn once.
  using Side = std::array<gp_Pnt2d, 2>;
  const auto chained = [](std::vector<Side> left) {  // walked end to end: one closed outline for each ring, an open run as it is
    std::vector<std::vector<gp_Pnt2d>> runs;
    while (!left.empty()) {
      std::vector<gp_Pnt2d> run{left.back()[0], left.back()[1]};
      left.pop_back();
      for (bool more = true; more && run.front().Distance(run.back()) > 1.0;) {
        more = false;
        for (std::size_t k = 0; k < left.size() && !more; ++k)
          for (const int end : {0, 1}) {
            const gp_Pnt2d on = left[k][static_cast<std::size_t>(end)], off = left[k][static_cast<std::size_t>(1 - end)];
            if (more || (on.Distance(run.back()) > 1.0 && on.Distance(run.front()) > 1.0)) continue;
            if (on.Distance(run.back()) <= 1.0) run.push_back(off);
            else run.insert(run.begin(), off);
            more = true;
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(k));
            break;
          }
      }
      runs.push_back(std::move(run));
    }
    return runs;
  };
  std::vector<Side> sides;
  std::vector<std::vector<gp_Pnt2d>> regions;  // each storey's enclosed parts
  for (const doc::FloorLevel& l : document.settings().levels)
    for (const auto& loop : doc::Modeler::enclosedOutlines(document, l.elevation)) {
      regions.emplace_back();
      for (const gp_Pnt& p : loop) regions.back().push_back(uv(p));
    }
  if (const auto outer = doc::outerWallLines(document); !outer.empty() && !regions.empty()) {
    for (const auto& [p, q] : outer) sides.push_back({uv(p), uv(q)});
  } else {
    regions = walls;
    for (const auto& ring : regions)
      for (std::size_t k = 0; k < ring.size(); ++k) sides.push_back({ring[k], ring[(k + 1) % ring.size()]});
  }
  const auto inBuilding = [&](const gp_Pnt2d& p) {
    return std::any_of(regions.begin(), regions.end(), [&](const auto& ring) {
      bool in = false;
      for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
        if ((ring[i].Y() > p.Y()) != (ring[j].Y() > p.Y()) &&
            p.X() < (ring[j].X() - ring[i].X()) * (p.Y() - ring[i].Y()) / (ring[j].Y() - ring[i].Y()) + ring[i].X())
          in = !in;
      return in;
    });
  };
  std::vector<Side> pieces;
  for (const Side& side : sides) {
    const gp_Vec2d along(side[0], side[1]);
    const double length = along.Magnitude();
    if (length < 1.0) continue;
    std::vector<double> cuts{0.0, 1.0};
    for (const Side& other : sides) {
      if (&other == &side) continue;
      for (const gp_Pnt2d& p : other) {  // where another side ends on this one
        const gp_Vec2d to(side[0], p);
        const double at = to.Dot(along) / (length * length);
        if (at > 0 && at < 1 && std::abs(to.Crossed(along)) / length < 1.0) cuts.push_back(at);
      }
      const gp_Vec2d way(other[0], other[1]);  // where they cross
      const double turn = along.Crossed(way);
      if (std::abs(turn) < 1e-6 * length * std::max(way.Magnitude(), 1.0)) continue;
      const gp_Vec2d gap(side[0], other[0]);
      const double at = gap.Crossed(way) / turn, on = gap.Crossed(along) / turn;
      if (at > 0 && at < 1 && on > 0 && on < 1) cuts.push_back(at);
    }
    std::sort(cuts.begin(), cuts.end());
    const gp_Vec2d across = gp_Vec2d(-along.Y(), along.X()) / length * 20.0;
    for (std::size_t k = 0; k + 1 < cuts.size(); ++k) {
      if ((cuts[k + 1] - cuts[k]) * length < 1.0) continue;
      const gp_Pnt2d mid(side[0].XY() + along.XY() * ((cuts[k] + cuts[k + 1]) / 2));
      if (inBuilding(mid.Translated(across)) && inBuilding(mid.Translated(-across))) continue;
      const Side piece{gp_Pnt2d(side[0].XY() + along.XY() * cuts[k]), gp_Pnt2d(side[0].XY() + along.XY() * cuts[k + 1])};
      if (std::none_of(pieces.begin(), pieces.end(), [&](const Side& p) {
            return (p[0].Distance(piece[0]) < 1.0 && p[1].Distance(piece[1]) < 1.0) || (p[0].Distance(piece[1]) < 1.0 && p[1].Distance(piece[0]) < 1.0);
          }))
        pieces.push_back(piece);
    }
  }
  const bool filled = !doc::exteriorPlan(spec);  // (the 外構図 has its own fills and patterns)
  for (auto& run : chained(std::move(pieces))) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Cut;
    i.closed = run.size() > 3 && run.front().Distance(run.back()) <= 1.0;
    if (i.closed) run.pop_back();
    i.points = std::move(run);
    if (i.closed && filled) {
      Item fill;
      fill.kind = Item::Kind::Fill;
      fill.pen = Pen::Fill;
      fill.rgb = kSiteBuildingFill;
      fill.points = i.points;
      outline.push_back(std::move(fill));
    }
    outline.push_back(std::move(i));
  }
  // A bay window's sides run to the outline (its own stop at the wall's face, half a wall short of the line drawn).
  for (Item& bay : bays) {
    for (const bool front : {true, false}) {
      const gp_Pnt2d end = front ? bay.points.front() : bay.points.back();
      std::optional<gp_Pnt2d> foot;
      for (const Item& o : outline) {
        if (o.pen != Pen::Cut) continue;
        for (std::size_t k = 0; k + (o.closed ? 0 : 1) < o.points.size(); ++k) {
          const gp_Pnt2d &a = o.points[k], &b = o.points[(k + 1) % o.points.size()];
          const gp_Vec2d way(a, b);
          if (way.Magnitude() < 1.0) continue;
          const double at = std::clamp(gp_Vec2d(a, end).Dot(way) / way.SquareMagnitude(), 0.0, 1.0);
          const gp_Pnt2d p(a.XY() + way.XY() * at);
          if (p.Distance(end) < 300.0 && (!foot || p.Distance(end) < foot->Distance(end))) foot = p;
        }
      }
      if (!foot || foot->Distance(end) < 1.0) continue;
      if (front) bay.points.insert(bay.points.begin(), *foot);
      else bay.points.push_back(*foot);
    }
    if (filled) {
      Item fill;
      fill.kind = Item::Kind::Fill, fill.pen = Pen::Fill, fill.rgb = kSiteBuildingFill, fill.points = bay.points;
      outline.push_back(std::move(fill));
    }
  }
  for (Item& bay : bays) outline.push_back(std::move(bay));
}

}  // namespace sbr::draw::detail
