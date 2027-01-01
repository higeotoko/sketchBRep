// Lane district2 (docs/lanes/district2.md, docs/406 その 13 の 2): the 地区計画 on the drawings — what 横浜市建築基準法施行細則
// 別表第1 asks the drawings to show for the ordinance's items (共有ノート chikukeikaku-source.md §3.2, 2026-12-07 に読んだ版):
// - (65) 第9条 壁面の位置 — 配置図：第9条第1項の外壁又は柱の面の後退距離の限度の線、申請に係る建築物の外壁又は柱の面の位置.
// - (66) 第10条 高さ — 断面図：第10条による各部分の高さの限度.
// - (68) 第10条の3 垣又はさく — 配置図・立面図：垣又はさくの構造.
// - (60)〜(64) 制限の異なる区域又は地区の境界線 (the site across the district's edge, 条例第11条).
// The values are the case's input (DistrictPlan.h); nothing here is a judgement: the stage 10 rows compare.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <gp_Ax3.hxx>
#include <gp_Vec2d.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "DrawingInternal.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/HeightGround.h"  // lane permitread2
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/doc/Zoning.h"

namespace sbr {
namespace {

std::string grouped(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", std::round(mm));  // as the stage rows (DistrictPlan.cpp): half up
  std::string d = b;
  for (int i = static_cast<int>(d.size()) - 3; i > (d[0] == '-' ? 1 : 0); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
std::string metres(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.1f", mm / 1000.0);
  return b;
}

struct Uv {
  gp_Trsf toLocal;
  explicit Uv(const gp_Ax3& frame) { toLocal.SetTransformation(frame); }
  gp_Pnt2d operator()(const gp_Pnt& p) const {
    const gp_Pnt l = p.Transformed(toLocal);
    return {l.X(), l.Y()};
  }
};

draw::Item segment(draw::Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  draw::Item i;
  i.kind = draw::Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}

bool insidePolygon(const std::vector<gp_Pnt>& polygon, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
    const double xi = polygon[i].X(), yi = polygon[i].Y(), xj = polygon[j].X(), yj = polygon[j].Y();
    if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}

}  // namespace

namespace doc {

void appendDistrictHeightEnvelope(const Document& document, draw::ViewSpec& view) {
  std::string why;
  const auto rule = districtHeightRule(document, &why);
  if (!rule) return;
  const auto& site = document.settings().siteBoundary;
  if (!site) return;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || geometry->vertices.size() < 3) return;
  const auto study = savedHeightStudy(document);
  std::optional<double> ground;
  if (study) ground = study->groundZMm;
  else if (const ShadowMeasure m = shadowMeasure(document); m.known) ground = m.groundZ;
  if (!ground) return;  // no 地盤面: no line (never guessed)
  // The north slant needs the study's boundaries (which side is a neighbour, the road north): without it the absolute
  // height alone.
  HeightDistrictRule used = *rule;
  if (used.northRiseMm && !study) {
    if (used.heightCapMm <= 0) return;
    used.northRiseMm.reset();
    used.slant.clear();
  }
  gp_Trsf toSection;
  toSection.SetTransformation(view.frame);
  const gp_Pnt o = view.frame.Location();
  const gp_Dir x = view.frame.XDirection();
  double lo = 1e300, hi = -1e300;
  for (const gp_Pnt& p : geometry->vertices) {
    const double u = gp_Vec(o, gp_Pnt(p.X(), p.Y(), o.Z())).Dot(gp_Vec(x));
    lo = std::min(lo, u);
    hi = std::max(hi, u);
  }
  if (!(hi > lo)) return;
  const double step = std::max(50.0, (hi - lo) / 400.0);
  std::vector<gp_Pnt> points;
  for (double u = lo; u <= hi + 1e-6; u += step) points.push_back(o.Translated(gp_Vec(x) * u));
  std::vector<std::optional<double>> limit(points.size());
  if (used.northRiseMm) {
    const auto samples = heightDistrictRuleAt(document, used, study->boundaries, points, *ground, study->singleNorthRoadConfirmed);
    if (samples) {
      for (std::size_t i = 0; i < points.size() && i < samples->size(); ++i) limit[i] = (*samples)[i].limitZMm;
    } else if (used.heightCapMm > 0) {  // the north slant not measurable (no site north ...): the absolute height alone
      used.northRiseMm.reset();
    } else {
      return;
    }
  }
  if (!used.northRiseMm) {
    const double capGround = absoluteHeightGroundZ(document).value_or(*ground);  // lane permitread2
    for (std::size_t i = 0; i < points.size(); ++i)
      if (insidePolygon(geometry->vertices, points[i].X(), points[i].Y())) limit[i] = capGround + used.heightCapMm;
  }
  // Spans between neighbouring samples, the straight runs joined.
  std::optional<std::pair<gp_Pnt2d, gp_Pnt2d>> run;
  const auto flush = [&] {
    if (run && run->first.Distance(run->second) > 1.0) view.heightEnvelope.push_back({run->first, run->second, kDistrictHeightSource});
    run.reset();
  };
  for (std::size_t i = 0; i + 1 < points.size(); ++i) {
    if (!limit[i] || !limit[i + 1]) {
      flush();
      continue;
    }
    const gp_Pnt2d a(points[i].Transformed(toSection).X(), *limit[i]), b(points[i + 1].Transformed(toSection).X(), *limit[i + 1]);
    if (run) {
      const double s0 = (run->second.Y() - run->first.Y()) / std::max(1e-9, run->second.X() - run->first.X());
      const double s1 = (b.Y() - a.Y()) / std::max(1e-9, b.X() - a.X());
      if (std::abs(s0 - s1) < 1e-4 && run->second.Distance(a) < 1.0) {
        run->second = b;
        continue;
      }
      flush();
    }
    run = std::make_pair(a, b);
  }
  flush();
}

namespace {
void appendFlatLimit(const Document& document, draw::ViewSpec& view, double limitM, const ZoneBorder* border, int part);
}
void appendLowRiseHeightEnvelope(const Document& document, draw::ViewSpec& view) {
  const auto outline = projectOutline(document);
  const auto limitOf = [&](const char* key) {
    const auto given = outline.find(key);
    return given == outline.end() ? 0.0 : std::strtod(given->second.c_str(), nullptr);
  };
  // Lane blankwalk4: in two 用途地域 each limit holds in its own part: cut at the line between them; without that line nothing is
  // drawn, and the section says so.
  const StraddledZones zones = straddledZones(document);
  if (zones.two) {
    const std::array<bool, 2> low{lowRiseResidentialZone(zones.zone[0]), lowRiseResidentialZone(zones.zone[1])};
    if (!low[0] && !low[1]) return;
    const std::array<double, 2> metres{low[0] ? limitOf("height_limit") : 0.0, low[1] ? limitOf("zone2_height_limit") : 0.0};
    const ZoneBorder border = zoneBorder(document);
    const std::string missing = !border.open.empty() ? "用途地域の境の線" : (low[0] && !(metres[0] > 0)) || (low[1] && !(metres[1] > 0)) ? "限度の値" : "";
    if (!missing.empty())
      view.heightEnvelopeNote = "要確認：2 つの用途地域にまたがる敷地の、高さの限度（法第55条）の線は描いていない（" + missing + "が未入力）";
    if (!border.open.empty()) return;
    for (int i = 0; i < 2; ++i)
      if (metres[i] > 0) appendFlatLimit(document, view, metres[i], &border, i);
    return;
  }
  if (!lowRiseResidentialZone(siteHeightConditions(document).zone)) return;
  appendFlatLimit(document, view, limitOf("height_limit"), nullptr, 0);
}

namespace {
void appendFlatLimit(const Document& document, draw::ViewSpec& view, double limitM, const ZoneBorder* border, int part) {
  const auto& site = document.settings().siteBoundary;
  if (!(limitM > 0) || !site) return;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || geometry->vertices.size() < 3) return;
  const std::optional<double> ground = absoluteHeightGroundZ(document);  // lane permitread2: the 平均地盤面, as the building's height
  if (!ground) return;
  gp_Trsf toSection;
  toSection.SetTransformation(view.frame);
  // Where the cut crosses the site (its plan line against the site's edges), pair by pair.
  const gp_Pnt o = view.frame.Location();
  const gp_Dir x = view.frame.XDirection();
  std::vector<double> crossings;
  const auto& ring = geometry->vertices;
  const auto side = [&](const gp_Pnt& p) { return x.X() * (p.Y() - o.Y()) - x.Y() * (p.X() - o.X()); };
  for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
    const double a = side(ring[j]), b = side(ring[i]);
    if ((a > 0) == (b > 0)) continue;
    const double t = a / (a - b);
    const gp_Pnt at(ring[j].X() + (ring[i].X() - ring[j].X()) * t, ring[j].Y() + (ring[i].Y() - ring[j].Y()) * t, *ground + limitM * 1000.0);
    crossings.push_back(at.Transformed(toSection).X());
  }
  std::sort(crossings.begin(), crossings.end());
  for (std::size_t i = 0; i + 1 < crossings.size(); i += 2) {
    double from = crossings[i], to = crossings[i + 1];
    if (border) {  // only this zone's part of the cut
      const auto at = [&](double u) { return (part == 1 ? 1.0 : -1.0) * border->side(o.Translated(gp_Vec(x) * u)); };
      const double a = at(from), b = at(to);
      if (a <= 0 && b <= 0) continue;
      if (a < 0) from += (to - from) * (a / (a - b));
      else if (b < 0) to = from + (to - from) * (a / (a - b));
    }
    if (to - from > 1.0)
      view.heightEnvelope.push_back({gp_Pnt2d(from, *ground + limitM * 1000.0), gp_Pnt2d(to, *ground + limitM * 1000.0), kLowRiseHeightSource});
  }
}
}  // namespace

}  // namespace doc

namespace draw::detail {

void addDistrictSitePlanMarks(const doc::Document& document, const ViewSpec& spec, View& view) {
  const auto limits = doc::districtWallLimits(document);
  const auto fenceRule = doc::districtFenceRule(document);
  const auto straddle = doc::districtStraddle(document);
  if (!limits && !fenceRule && !straddle) return;
  const std::string title = doc::districtTitle(document);
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const Uv uv(spec.frame);

  // (65) 壁面の位置の限度の線, and the walls' and columns' faces nearest a road line and another line.
  if (limits) {
    const doc::WallSetbackResult r = doc::measureWallPosition(document, limits->roadMm, limits->neighborMm, true);
    if (r.state.empty() && r.limitLine.size() >= 3) {
      // 法54条's line too (SitePlanMarks.cpp): drawn once when the two are the same line.
      const doc::WallSetbackResult law54 = doc::wallSetbackCheck(document);
      bool same = law54.applies && law54.limitLine.size() == r.limitLine.size();
      for (std::size_t i = 0; same && i < r.limitLine.size(); ++i) same = law54.limitLine[i].Distance(r.limitLine[i]) < 1.0;
      // Lane smallfix8 (docs/444 見た目の小さな直し): its own dashes and legend row (it read as a hidden line or a roof's).
      // When it is 法54条's line, that line's legend row names both.
      if (!same) {
        Item line;
        line.kind = Item::Kind::Polyline;
        line.pen = Pen::Hidden;
        line.closed = true;
        line.dash = 3;
        line.legend = kDistrictWallLimitLegend;
        for (const gp_Pnt& p : r.limitLine) line.points.push_back(uv(p));
        view.items.push_back(std::move(line));
      } else {
        for (Item& i : view.items)
          if (i.legend == kWallSetbackLegend) i.legend = std::string(kWallSetbackLegend) + "・" + kDistrictWallLimitLegend;
      }
      // The words by the longest side, a quarter along (法54条's are three quarters along).
      std::size_t longest = 0;
      double length = -1;
      for (std::size_t i = 0; i < r.limitLine.size(); ++i) {
        const double l = r.limitLine[i].Distance(r.limitLine[(i + 1) % r.limitLine.size()]);
        if (l > length) length = l, longest = i;
      }
      const gp_Pnt& a = r.limitLine[longest];
      const gp_Pnt& b = r.limitLine[(longest + 1) % r.limitLine.size()];
      const std::string sides = "道路側 " + (limits->roadMm > 0 ? metres(limits->roadMm) + " m" : std::string("なし")) + "・隣地側 " +
                                (limits->neighborMm > 0 ? metres(limits->neighborMm) + " m" : std::string("なし"));
      // The line is named in the notes, not by words in the margin (the margin's columns are full on a busy site plan:
      // 例題H's went from 1:200 to 1:300 with them).
      (void)a;
      (void)b;
      // 外壁又は柱の面の位置: from the boundary line to the face, on each side.
      std::string faces;
      // Lane smallfix9 (docs/406 その 18 の 1, district2 §7 の 1): when the line is 法54条's too, one distance (the same
      // on every side) is checked: the nearest face only, one dimension and one ×, not one per side (at a corner the
      // two ran over each other and over the distances to the wall lines).
      std::optional<bool> only;
      if (same && r.closestRoad && r.closestNeighbor)
        only = r.closestRoad->roadMm <= r.closestNeighbor->neighborMm + 0.5;
      for (const bool road : {true, false}) {
        const auto& part = road ? r.closestRoad : r.closestNeighbor;
        if (!part) continue;
        if (only && *only != road) continue;
        const double mm = road ? part->roadMm : part->neighborMm;
        const auto& at = road ? part->roadAt : part->neighborAt;  // the part's point, the line's point
        const double limit = road ? limits->roadMm : limits->neighborMm;
        if (at[0].Distance(at[1]) < 1.0) continue;
        // A dimension from the boundary line to the face (its value on the line, as the distances to the walls), the face
        // marked ×.
        const gp_Pnt2d face = uv(at[0]);
        const double c = 0.8 * sp;
        view.items.push_back(segment(Pen::Dimension, face.Translated(gp_Vec2d(-c, -c)), face.Translated(gp_Vec2d(c, c))));
        view.items.push_back(segment(Pen::Dimension, face.Translated(gp_Vec2d(-c, c)), face.Translated(gp_Vec2d(c, -c))));
        (void)limit;
        // Drawn beside the nearest point, away from the building's middle (at the corner it ran over the distances to
        // the walls drawn there).
        gp_Vec2d across(uv(at[1]), face);
        gp_Vec2d side(0, 0);
        if (across.Magnitude() > 1e-6) {
          side = gp_Vec2d(-across.Y(), across.X()).Normalized();
          gp_XY middle(0, 0);
          for (const gp_Pnt& p : r.limitLine) middle += uv(p).XY();
          middle /= static_cast<double>(r.limitLine.size());
          // (over 1 mm: a face at the building's middle is on neither side, and the rounding is not to choose)
          if (side.Dot(gp_Vec2d(gp_Pnt2d(middle), face)) < -1.0) side.Reverse();
          side *= SiteDimensionTiers::faceBeside * sp;
        }
        DimensionMark faceMark{uv(at[1]), face, side, "面 " + grouped(mm)};
        faceMark.keep = +1;  // lane sitedims: inside the site (段 i3)
        view.dimensions.push_back(std::move(faceMark));
        faces += std::string(faces.empty() ? "" : "、") + (road ? "道路側 " : "隣地側 ") + grouped(mm) + " mm（" + part->name + "）";
      }
      // Short: the sheet's notes column decides its scale (a long note took 例題H's site plan from 1:200 to 1:300).
      // One short line: the sheet's notes column decides its scale (more lines took 例題H's site plan off A3 at 1:200).
      (void)faces;
      std::string note = std::string(same ? "外壁後退ライン・地区計画の壁面の位置の限度の線（同じ位置）" : "長い破線（地区計画）：壁面の位置の限度の線") + "（" + sides +
                         "、細則 別表第1 (65)）。×：外壁又は柱の面の位置（「面」は境界線から）";  // lane sheets3 (B-2): what 「面 1,745」 measures
      if (law54.applies && !same) {
        const double law = law54.limitMm;
        const auto stricter = [&](double district) {
          return district > law + 0.5 ? "地区計画 " + metres(district) + " m" : district + 0.5 < law ? "法54条 " + metres(law) + " m" : "同じ " + metres(law) + " m";
        };
        note += "。法54条と両方掛かる：各辺で厳しい方（道路側は" + stricter(limits->roadMm) + "、隣地側は" + stricter(limits->neighborMm) + "）";
      }
      view.calculationNotes.push_back(note);
    }
  }

  // (68) 垣又はさくの構造: the fences the item is for, named with their structure.
  if (fenceRule) {
    const auto fences = doc::siteFencesOf(document);
    std::string listed;
    for (const doc::SiteFence& f : fences.fences) {
      if (f.status == "remove" || f.points.size() < 2) continue;
      if (fenceRule->roadOnly && !doc::districtFenceFacesRoad(document, f)) continue;
      // The words at the fence's middle piece, inside the site (the fence's own label is outside it).
      const std::size_t k = (f.points.size() - 1) / 2;
      const gp_Pnt mid((f.points[k][0] + f.points[k + 1][0]) / 2, (f.points[k][1] + f.points[k + 1][1]) / 2, 0);
      view.bracingMarks.push_back({uv(mid), "垣・さくの構造：" + doc::fenceStructureName(f.structure) + "（地区計画）", 2.5});
      listed += std::string(listed.empty() ? "" : "、") + doc::fenceLabel(f);
    }
    (void)listed;  // the words at each fence say its structure (細則 別表第1 (68)); no note line (the notes column decides the scale)
  }

  // (60)〜(64) the line between the district and the outside / another subarea across the site (条例第11条).
  if (straddle && straddle->line.size() >= 2) {
    Item line;
    line.kind = Item::Kind::Polyline;
    line.pen = Pen::Grid;
    for (const gp_Pnt& p : straddle->line) line.points.push_back(uv(p));
    const gp_Pnt2d a = line.points.front(), b = line.points[1];
    view.items.push_back(std::move(line));
    view.bracingMarks.push_back({gp_Pnt2d((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2), straddle->label, 2.5});
    view.calculationNotes.push_back("一点鎖線（地区計画）：" + straddle->label + "。敷地の過半は" +
                                    (straddle->majority == "this" ? title : straddle->other == "outside" ? std::string("区域外") : straddle->other) +
                                    "（入力。条例第11条）");
  }
}

void addDistrictElevationMarks(const doc::Document& document, const ViewSpec& spec, View& view, const std::vector<bool>& named) {
  if (spec.kind != ViewKind::Elevation) return;
  const auto fenceRule = doc::districtFenceRule(document);
  if (!fenceRule) return;
  const auto fences = doc::siteFencesOf(document);
  // Lane smallfix8 (docs/444 見た目の小さな直し): only the fences this elevation names (those standing before the building:
  // the south elevation named the north fence behind the building), and by their short name: their whole words are at
  // the fence already (the east elevation had the north fence's words twice).
  std::string listed;
  for (std::size_t k = 0; k < fences.fences.size(); ++k) {
    const doc::SiteFence& f = fences.fences[k];
    if (f.status == "remove" || k >= named.size() || !named[k]) continue;
    if (fenceRule->roadOnly && !doc::districtFenceFacesRoad(document, f)) continue;
    const std::string name = f.name.empty() ? "図の" + doc::fenceStructureName(f.structure) : f.name;
    if (listed.find(name) == std::string::npos) listed += std::string(listed.empty() ? "" : "、") + name;
  }
  if (listed.empty()) return;
  view.calculationNotes.push_back(std::string("垣又はさくの構造（地区計画、細則 別表第1 (68)）：") + (fenceRule->roadOnly ? "道路に面する物は" : "") +
                                  "開放性のある物。掛かる塀：" + listed);
}

void addDistrictSectionNotes(const ViewSpec& spec, View& view) {
  if (std::none_of(spec.heightEnvelope.begin(), spec.heightEnvelope.end(),
                   [](const auto& s) { return s.source == doc::kDistrictHeightSource; }))
    return;
  view.calculationNotes.push_back(std::string(doc::kDistrictHeightSource) + "：条例の値（入力）による各部分の高さの限度（細則 別表第1 (66)）。高さの検討の地盤面から");
}

}  // namespace draw::detail
}  // namespace sbr
