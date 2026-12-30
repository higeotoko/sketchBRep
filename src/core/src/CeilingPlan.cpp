// Lane ceiling1: the reflected ceiling plan (天井伏図). See CeilingPlan.h and docs/lanes/ceiling1.md.
#include "WorkMarks.h"
#include "FitoutMarks.h"  // lane fitout1
#include "sbr/doc/FinishLaying.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/CeilingHeight.h"

#include <iterator>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <map>
#include <regex>
#include <set>
#include <tuple>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>

#include "CeilingDistances.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SlopedCeiling.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using draw::View;
using draw::ViewSpec;

const std::string kUnknown = "未入力";
constexpr double kHighOnWall = 1900.0;  // mm over the floor: a device so high on a wall is by the ceiling (a vent, a hood)
constexpr double kByWall = 250.0;      // mm: a fan or a vent this near a wall its air goes through is on it (as deviceHoleIssues)
constexpr double kOnCeiling = 100.0;    // mm: a device this near its ceiling is on it

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

// 2,400
std::string thousands(double v) {
  long long n = std::llround(v);
  std::string s = std::to_string(std::llabs(n));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (n < 0 ? "-" : "") + s;
}

bool inside(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const gp_Pnt &a = poly[i], &b = poly[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

struct Storey {
  double floor = 0.0, next = 0.0;
};
// The storey a height is in: from the highest floor level at or under it to the next one over it.
Storey storeyOf(const Document& document, double z) {
  Storey s;
  std::optional<double> floor, next;
  for (const FloorLevel& l : document.settings().levels) {
    if (!isFloorLevelName(l.name)) continue;
    if (l.elevation <= z + 1.0) floor = std::max(floor.value_or(l.elevation), l.elevation);
    else next = std::min(next.value_or(l.elevation), l.elevation);
  }
  s.floor = floor.value_or(0.0);
  s.next = next.value_or(std::numeric_limits<double>::max());
  return s;
}

struct Step {  // a ceiling board of the room at another height than the room's own
  std::vector<gp_Pnt> outline;
  double height = 0.0;  // from the room's floor
};

struct Room {
  RoomInfo info;
  RoomFinish finish;
  std::vector<gp_Pnt> outline;
  double floorZ = 0.0;               // the room's own floor
  std::optional<double> ceilingZ;    // a flat ceiling's underside
  std::optional<SlopedCeiling> slope;
  std::vector<Step> steps;
  std::string code;                  // the 天井仕上表's symbol; empty: the finish is not given
  std::optional<double> ceilingAt(double x, double y) const {
    if (slope)
      if (const auto z = slopedCeilingZ(*slope, x, y)) return z;
    for (const Step& s : steps)
      if (inside(s.outline, x, y)) return floorZ + s.height;
    return ceilingZ;
  }
};

// The underside of a ceiling board: its lowest level face's outline.
std::vector<gp_Pnt> undersideOf(const TopoDS_Shape& shape, double z) {
  std::vector<gp_Pnt> best;
  double bestArea = 0.0;
  for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    std::vector<gp_Pnt> loop;
    bool level = true;
    for (BRepTools_WireExplorer e(BRepTools::OuterWire(face)); e.More() && level; e.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(e.CurrentVertex());
      level = std::abs(p.Z() - z) < 1.0;
      loop.push_back(p);
    }
    if (!level || loop.size() < 3) continue;
    double area = 0.0;
    for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
      area += loop[j].X() * loop[i].Y() - loop[i].X() * loop[j].Y();
    if (std::abs(area) > bestArea) bestArea = std::abs(area), best = std::move(loop);
  }
  return best;
}

std::vector<Room> roomsOf(const Document& document, const Storey& storey) {
  std::vector<Room> out;
  for (const RoomInfo& info : Modeler::roomsIn(document)) {
    if (info.at.Z() < storey.floor - 1.0 || info.at.Z() >= storey.next - 1.0) continue;
    Room r;
    r.info = info;
    if (const Object* marker = document.find(info.id)) r.finish = roomFinishOf(*marker);
    r.outline = info.innerKnown && info.inner.size() >= 3 ? info.inner : info.centre;
    r.floorZ = storey.floor + r.finish.floorOffset.value_or(0.0);
    if (r.finish.slopedCeiling) r.slope = slopedCeiling(document, info, r.finish);
    if (!r.slope && !r.finish.noCeiling && r.finish.ceilingHeight > 0) r.ceilingZ = ceilingUndersideZ(storey.floor, r.finish.floorOffset, r.finish.ceilingHeight);
    out.push_back(std::move(r));
  }
  // The boards placed at another height (a dropped part): the step's outline and its own height.
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "ceiling" || o.shape.IsNull() || !document.isVisible(o.id) || attr(o, "ceiling_shape") == "sloped") continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    z0 += box.GetGap();
    if (z0 < storey.floor || z0 >= storey.next) continue;
    const auto outline = undersideOf(document.worldShape(o), z0);
    if (outline.size() < 3) continue;
    const std::string of = attr(o, "room");
    for (Room& r : out) {
      const bool his = !of.empty() ? of == r.info.id : r.outline.size() >= 3 && inside(r.outline, (x0 + x1) / 2, (y0 + y1) / 2);
      if (!his) continue;
      if (!r.slope && (!r.ceilingZ || std::abs(*r.ceilingZ - z0) > 1.0)) r.steps.push_back({outline, z0 - r.floorZ});
      break;
    }
  }
  // The finishes' symbols, one for each finish with its board and its cornice, through the building (BuildUps.h): C1 is the
  // same ceiling on every storey's plan and in the 部位の構成表.
  const auto codes = ceilingCodes(document);
  for (Room& r : out)
    if (const auto code = codes.find(r.info.id); code != codes.end()) r.code = code->second;
  return out;
}

std::string heightWords(const Room& r) {
  if (r.finish.noCeiling) return "天井なし";
  if (r.slope) {
    if (std::abs(r.slope->highest - r.slope->lowest) < 1.0) return "CH=" + thousands(r.slope->lowest);
    return "CH=" + thousands(r.slope->lowest) + "〜" + thousands(r.slope->highest);
  }
  if (r.finish.slopedCeiling) return "勾配天井 CH=" + kUnknown;  // asked for, and no roof over it read
  return r.finish.ceilingHeight > 0 ? "CH=" + thousands(r.finish.ceilingHeight) : "CH=" + kUnknown;
}

std::string storeyWords(const Document& document, const Storey& storey) {
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && std::abs(l.elevation - storey.floor) < 1.0) return levelLabel(document, l.name);
  return {};
}

// Lane drawreview5: a ceiling's 下地 or 廻り縁; a unit bath's has none of its own (the 仕上げ表 and the 部位の構成表 say the same).
std::string underWords(const Room& r, const std::string& given) {
  return !given.empty() ? given : finishIsUnit(r.finish.ceiling) ? "―（製品で納める）" : kUnknown;
}

std::string placeWords(const std::string& place) {
  return place == "ceiling" ? "天井付け" : place == "wall" ? "壁付け" : "付け方 " + kUnknown;
}

using ceiling::Rect;

Item segment(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
Item loopOf(Pen pen, std::vector<gp_Pnt2d> points) {
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = pen;
  i.closed = true;
  i.points = std::move(points);
  return i;
}

double wordsWidth(const std::string& s, double height) {  // paper mm, as the sheet's layout counts it
  double n = 0;
  for (const unsigned char c : s)
    if ((c & 0xC0) != 0x80) n += c >= 0xE0 ? 1.0 : 0.6;
  return n * height;
}
}  // namespace

namespace {
// The parts of the segment inside one of `areas` and in none of `holes` (outer loops).
std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> partsInside(const gp_Pnt2d& a, const gp_Pnt2d& b, const std::vector<std::vector<gp_Pnt2d>>& areas,
                                                       const std::vector<std::vector<gp_Pnt2d>>& holes) {
  const gp_Vec2d d(a, b);
  std::vector<std::pair<double, int>> ends;  // where the segment goes in (+1) and out (-1); a hole's the other way, by 1000
  const auto cross = [&](const std::vector<gp_Pnt2d>& loop, int weight) {
    std::vector<double> ts;
    for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++) {
      const gp_Vec2d side(loop[j], loop[i]);
      const double den = d.Crossed(side);
      if (std::abs(den) < 1e-9) continue;
      const gp_Vec2d w(a, loop[j]);
      const double t = w.Crossed(side) / den, k = w.Crossed(d) / den;
      if (k >= 0 && k < 1) ts.push_back(t);
    }
    std::sort(ts.begin(), ts.end());
    for (std::size_t i = 0; i + 1 < ts.size(); i += 2) {
      const double t0 = std::clamp(ts[i], 0.0, 1.0), t1 = std::clamp(ts[i + 1], 0.0, 1.0);
      if (t1 > t0) ends.push_back({t0, weight}), ends.push_back({t1, -weight});
    }
  };
  for (const auto& loop : areas)
    if (loop.size() >= 3) cross(loop, 1);
  if (ends.empty()) return {};
  for (const auto& loop : holes)
    if (loop.size() >= 3) cross(loop, -1000);
  std::sort(ends.begin(), ends.end());
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  int in = 0;
  double from = 0;
  for (std::size_t i = 0; i < ends.size();) {
    const double t = ends[i].first;
    const bool was = in > 0;
    for (; i < ends.size() && ends[i].first - t < 1e-9; ++i) in += ends[i].second;
    if (!was && in > 0) from = t;
    if (was && in <= 0 && t - from > 1e-9) out.push_back({a.Translated(d * from), a.Translated(d * t)});
  }
  return out;
}
}  // namespace

std::vector<Item> ceilingPattern(int index, const std::vector<std::vector<gp_Pnt2d>>& areas, const std::vector<std::vector<gp_Pnt2d>>& holes,
                                 double unit) {
  // A family of parallel lines: its slant (degrees), the distance between lines, and strokes (`on`, 0: unbroken) and gaps
  // along them, each next line's strokes moved by `shift`; `offset`: the whole family moved across. Paper mm.
  struct Family {
    double degrees, pitch, on = 0, off = 0, shift = 0, offset = 0;
  };
  // Told apart by their shape, not by how dark they are.
  static const std::vector<std::vector<Family>> kinds{
      {{45, 4}},                                                    // slanted lines
      {{0, 4}, {90, 4}},                                            // squares
      {{90, 2.5}},                                                  // upright lines
      {{0, 2.5, 1.2, 2.8, 2}},                                      // short level strokes
      {{135, 3, 4, 1.6}},                                           // broken lines slanted the other way
      {{45, 4.5}, {135, 4.5}},                                      // lozenges
      {{0, 2.5, 0, 0, 0, 1.25}},                                    // level lines
      {{0, 3, 1.6, 4.4, 3}, {90, 3, 1.6, 4.4, 3}},                  // crosses
      {{45, 5}, {45, 5, 0, 0, 0, 1.0}},                             // slanted lines in pairs
      {{0, 3, 0, 0, 0, 1.5}, {90, 4, 3, 3, 3}},                     // bricks
      {{90, 5}, {90, 5, 0, 0, 0, 1.0}},                             // upright lines in pairs
      {{0, 3.9}, {60, 3.9}, {120, 3.9}},                            // triangles
  };
  std::vector<Item> out;
  if (index < 0) return out;
  const std::size_t round = static_cast<std::size_t>(index) / kinds.size();
  // Past the last kind: the same kinds again, wider apart each round.
  const double wider = 1.0 + 0.6 * static_cast<double>(round);
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& loop : areas)
    for (const gp_Pnt2d& p : loop) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  if (!(x1 > x0) || !(y1 > y0) || !(unit > 0)) return out;
  const double pi = std::acos(-1.0);
  for (const Family& f : kinds[static_cast<std::size_t>(index) % kinds.size()]) {
    const double angle = f.degrees * pi / 180.0, pitch = f.pitch * wider * unit;
    const gp_Vec2d along(std::cos(angle), std::sin(angle)), across(-std::sin(angle), std::cos(angle));
    double s0 = 1e300, s1 = -1e300, t0 = 1e300, t1 = -1e300;
    for (const gp_Pnt2d& p : {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)}) {
      const double t = p.X() * across.X() + p.Y() * across.Y(), s = p.X() * along.X() + p.Y() * along.Y();
      s0 = std::min(s0, s), s1 = std::max(s1, s), t0 = std::min(t0, t), t1 = std::max(t1, t);
    }
    // From the area's middle, so a legend's small sample shows it as the room does.
    const double mid = (t0 + t1) / 2 + f.offset * unit;
    for (long long n = static_cast<long long>(std::floor((t0 - mid) / pitch)); mid + static_cast<double>(n) * pitch <= t1; ++n) {
      const double t = mid + static_cast<double>(n) * pitch;
      const auto at = [&](double s) { return gp_Pnt2d(along.X() * s + across.X() * t, along.Y() * s + across.Y() * t); };
      for (const auto& [a, b] : partsInside(at(s0 - unit), at(s1 + unit), areas, holes)) {
        const auto put = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
          if (p.Distance(q) < 0.15 * unit) return;
          Item i = segment(Pen::Visible, p, q);
          i.legend = draw::kCeilingPatternLegend + std::string("C") + std::to_string(index + 1);
          i.rgb = 0x8C8C8C;
          i.width = 0.09;
          out.push_back(std::move(i));
        };
        if (f.on <= 0) {
          put(a, b);
          continue;
        }
        const double period = (f.on + f.off) * unit, start = (n % 2 ? f.shift : 0.0) * unit + (s0 + s1) / 2 - f.on * unit / 2;
        const double from = a.X() * along.X() + a.Y() * along.Y(), to = b.X() * along.X() + b.Y() * along.Y();
        for (double s = start + std::floor((from - start) / period) * period; s < to; s += period)
          if (const double p = std::max(s, from), q = std::min(s + f.on * unit, to); q > p) put(at(p), at(q));
      }
    }
  }
  return out;
}

void ceiling::addDistances(const std::vector<gp_Pnt2d>& area, const std::vector<Stop>& given, const std::vector<Rect>& symbols, double unit,
                           double textHeight, std::vector<draw::DimensionMark>& out, std::vector<draw::Item>& marks, std::vector<Rect>& written) {
  std::vector<gp_Pnt2d> places;
  for (const Stop& p : given) places.push_back(p.at);
  for (const bool across : {true, false}) {
    const auto s = [&](const gp_Pnt2d& p) { return across ? p.X() : p.Y(); };  // along the dimension
    const auto t = [&](const gp_Pnt2d& p) { return across ? p.Y() : p.X(); };
    const auto P = [&](double a, double b) { return across ? gp_Pnt2d(a, b) : gp_Pnt2d(b, a); };
    // The room's edges the line at `at` meets on both sides of `from`.
    const auto wallsAt = [&](double from, double at) {
      double lo = -1e300, hi = 1e300;
      for (std::size_t i = 0, j = area.size() - 1; i < area.size(); j = i++) {
        const double ta = t(area[i]), tb = t(area[j]);
        if ((ta > at) == (tb > at)) continue;
        const double x = s(area[i]) + (s(area[j]) - s(area[i])) * (at - ta) / (tb - ta);
        if (x <= from) lo = std::max(lo, x);
        else hi = std::min(hi, x);
      }
      return std::make_pair(lo, hi);
    };
    std::vector<std::vector<std::size_t>> rows;  // the fittings on one line
    std::vector<std::size_t> order;
    for (std::size_t k = 0; k < places.size(); ++k)
      if (across ? given[k].across : given[k].up) order.push_back(k);
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return t(places[a]) < t(places[b]); });
    for (const std::size_t k : order) {
      if (rows.empty() || std::abs(t(places[rows.back().front()]) - t(places[k])) > 5.0) rows.emplace_back();
      rows.back().push_back(k);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
    std::vector<double> told;
    for (auto& row : rows) {
      std::sort(row.begin(), row.end(), [&](std::size_t a, std::size_t b) { return s(places[a]) < s(places[b]); });
      std::vector<double> stops;
      for (const std::size_t k : row) {
        const double x = s(places[k]);
        if (std::any_of(told.begin(), told.end(), [&](double q) { return std::abs(q - x) < 1.0; })) continue;
        told.push_back(x);
        stops.push_back(x);
      }
      if (stops.empty()) continue;
      const double line = t(places[row.front()]);
      const double lo = wallsAt(stops.front(), line).first, hi = wallsAt(stops.back(), line).second;
      if (lo < -1e299 && hi > 1e299) continue;
      if (stops.front() - lo <= hi - stops.back()) stops.insert(stops.begin(), lo);
      else stops.push_back(hi);
      // Beside the symbols, on the side with the fewest things in the way (inside the room when it can be).
      double best = 0, least = 1e300;
      for (const double off : {-3.6, 3.6, -5.5, 5.5, -8.0, 8.0, -11.0, 11.0}) {
        const double at = line + off * unit, from = std::min(at, at + (across ? 3.2 : -3.2) * unit), to = std::max(at, at + (across ? 3.2 : -3.2) * unit);
        const gp_Pnt2d p = P(stops.front(), from), q = P(stops.back(), to);
        const Rect band{std::min(p.X(), q.X()), std::min(p.Y(), q.Y()), std::max(p.X(), q.X()), std::max(p.Y(), q.Y())};
        double cost = std::abs(off) * 0.05;
        for (const Rect& b : symbols) cost += band.meets(b) ? 1.0 : 0.0;
        for (const Rect& b : written) cost += band.meets(b) ? 1.0 : 0.0;
        // A value on a symbol or on another's value weighs more than a line across one.
        for (std::size_t k = 0; k + 1 < stops.size(); ++k) {
          const double half = wordsWidth(thousands(std::abs(stops[k + 1] - stops[k])), textHeight) * unit / 2 + 0.3 * unit, c = (stops[k] + stops[k + 1]) / 2;
          const Rect value = across ? Rect{c - half, at + 0.7 * unit, c + half, at + 1.3 * unit + textHeight * unit}
                                    : Rect{at - 1.3 * unit - textHeight * unit, c - half, at - 0.7 * unit, c + half};
          for (const Rect& b : symbols) cost += value.meets(b) ? 2.0 : 0.0;
          for (const Rect& b : written) cost += value.meets(b) ? 2.0 : 0.0;
        }
        const gp_Pnt2d m = P((stops.front() + stops.back()) / 2, at);
        bool in = false;
        for (std::size_t i = 0, j = area.size() - 1; i < area.size(); j = i++)
          if ((area[i].Y() > m.Y()) != (area[j].Y() > m.Y()) &&
              m.X() < (area[j].X() - area[i].X()) * (m.Y() - area[i].Y()) / (area[j].Y() - area[i].Y()) + area[i].X())
            in = !in;
        if (!in) cost += 3.0;
        if (cost < least) least = cost, best = off;
      }
      const gp_Vec2d offset = across ? gp_Vec2d(0, best * unit) : gp_Vec2d(best * unit, 0);
      for (std::size_t k = 0; k + 1 < stops.size(); ++k) {
        draw::DimensionMark d;
        d.a = P(stops[k], line);
        d.b = P(stops[k + 1], line);
        d.offset = offset;
        d.text = thousands(std::abs(stops[k + 1] - stops[k]));
        out.push_back(d);
        const gp_Pnt2d a = d.a.Translated(offset), b = d.b.Translated(offset);
        for (Item i : {segment(Pen::Dimension, a, b), segment(Pen::Dimension, d.a, a), segment(Pen::Dimension, d.b, b)}) marks.push_back(i);
        for (const gp_Pnt2d& end : {a, b})  // and the slanted strokes at its ends
          marks.push_back(segment(Pen::Dimension, end.Translated(gp_Vec2d(-1.0, -1.0) * unit), end.Translated(gp_Vec2d(1.0, 1.0) * unit)));
        Item value;  // where the value will be: over its line
        value.kind = Item::Kind::Text;
        value.pen = Pen::Dimension;
        value.text = d.text;
        value.height = textHeight;
        value.hAlign = 1;
        value.angle = across ? 0.0 : std::acos(-1.0) / 2;
        value.points = {gp_Pnt2d((a.XY() + b.XY()) / 2).Translated(across ? gp_Vec2d(0, unit) : gp_Vec2d(-unit, 0))};
        marks.push_back(value);
        // Its value once more: the other way's line rather goes across the line than through the figure.
        const gp_Pnt2d c = value.points.front();
        const double along = wordsWidth(d.text, textHeight) * unit / 2 + unit, high = 1.6 * unit;
        written.push_back(across ? Rect{c.X() - along, c.Y() - 0.3 * unit, c.X() + along, c.Y() + 2 * high}
                                 : Rect{c.X() - 2 * high, c.Y() - along, c.X() + 0.3 * unit, c.Y() + along});
      }
      const gp_Pnt2d p = P(stops.front(), line + best * unit), q = P(stops.back(), line + best * unit);
      const double up = 3.6 * unit;
      written.push_back(across ? Rect{std::min(p.X(), q.X()), p.Y() - 0.5 * unit, std::max(p.X(), q.X()), p.Y() + up}
                                      : Rect{p.X() - up, std::min(p.Y(), q.Y()), p.X() + 0.5 * unit, std::max(p.Y(), q.Y())});
    }
  }
}

std::string ceilingPlanTitle(const std::string& storey) { return storey.empty() ? "天井伏図" : storey + " 天井伏図"; }
bool ceilingPlanName(const std::string& name) { return name.find("天井伏図") != std::string::npos; }

std::optional<std::pair<double, double>> sizeInNote(const std::string& note) {
  static const std::regex size("(\\d{2,4})\\s*(?:x|X|\\*|×|ｘ)\\s*(\\d{2,4})");
  std::smatch m;
  if (!std::regex_search(note, m, size)) return std::nullopt;
  return std::make_pair(std::stod(m[1]), std::stod(m[2]));
}

std::optional<double> ceilingHeightAt(const Document& document, double x, double y, double floorZ) {
  for (const Room& r : roomsOf(document, storeyOf(document, floorZ)))
    if (r.outline.size() >= 3 && inside(r.outline, x, y)) return r.ceilingAt(x, y);
  return std::nullopt;
}

ViewSpec ceilingPlanSpec(const Document& document, const ViewSpec& floorPlan, const std::string& name) {
  const Storey storey = storeyOf(document, floorPlan.frame.Location().Z());
  // Cut just under the ceiling most of the storey's rooms have, so a wall is open only where its opening reaches the
  // ceiling; no ceiling height given: over the usual door (FL+2,050).
  std::map<long long, int> heights;
  for (const Room& r : roomsOf(document, storey))
    if (r.ceilingZ) ++heights[std::llround(*r.ceilingZ)];
  double cut = storey.floor + 2050.0;
  int most = 0;
  for (const auto& [z, count] : heights)
    if (count > most) most = count, cut = static_cast<double>(z) - 50.0;
  ViewSpec v = floorPlan;
  v.frame = gp_Ax3(gp_Pnt(v.frame.Location().X(), v.frame.Location().Y(), cut), v.frame.Direction(), v.frame.XDirection());
  v.depth = 20.0;  // the cut alone: nothing of the floor under it
  v.framingPreset = kCeilingPlanPreset;
  v.roles = {"wall", "column", "through_column"};
  v.withoutRoles = false;
  v.mep = false;
  v.beamsAboveTo.reset();
  v.cutMarks.clear();
  v.title = name;
  return v;
}

std::vector<CeilingFitting> ceilingFittings(const Document& document, const ViewSpec& spec) {
  const Storey storey = storeyOf(document, spec.frame.Location().Z());
  const auto rooms = roomsOf(document, storey);
  std::map<std::string, std::string> labels(Modeler::deviceKinds().begin(), Modeler::deviceKinds().end());
  std::vector<CeilingFitting> out;
  // Lane light1's: the way each faces off its wall. The switches and the outlets are the 電灯・コンセント図's, however high.
  std::map<ObjectId, std::optional<gp_Dir>> fronts;
  const auto tops = roomCeilings(document);
  for (const LightDevice& l : lightDevicesIn(document)) fronts[l.id] = l.front;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (const LightDeviceKind* light = lightDeviceKind(d.kind); light && (light->group == "switch" || light->group == "outlet" || light->place == "site")) continue;
    if (isSiteDeviceKind(d.kind)) continue;  // lane exterior3
    const double z = deviceStoreyZ(tops, d.position);  // lane houses6a: under a 勾配天井 higher than the next floor
    if (z < storey.floor - 1.0 || z >= storey.next || !document.isVisible(d.id)) continue;
    const Room* room = nullptr;
    for (const Room& r : rooms)
      if (r.outline.size() >= 3 && inside(r.outline, d.position.X(), d.position.Y())) {
        room = &r;
        break;
      }
    // Lane housefix2: one fixed to a wall has its point on the wall's face or in it, which is no room's floor: the room it is
    // for is on the side it faces, else the one room within 250 mm (「（室の外）」 was said of a room's air conditioner).
    const bool offFloor = !room;
    if (!room) {
      std::vector<gp_Vec> ways;
      if (const auto front = fronts.find(d.id); front != fronts.end() && front->second) ways.push_back(gp_Vec(*front->second));
      if (d.airflow) ways.push_back(gp_Vec(*d.airflow));
      for (const gp_Vec& way : ways)
        for (const Room& r : rooms)
          if (!room && r.outline.size() >= 3 && inside(r.outline, d.position.X() + way.X() * 250.0, d.position.Y() + way.Y() * 250.0)) room = &r;
      // Lane drawreview7 (例題K 玄関の外の壁付け照明 in 「玄関・ホール」): one whose front is to no room is outdoors.
      const auto facing = fronts.find(d.id);
      if (!room && (facing == fronts.end() || !facing->second)) {
        std::set<const Room*> beside;
        for (const auto& [dx, dy] : {std::pair{250.0, 0.0}, std::pair{-250.0, 0.0}, std::pair{0.0, 250.0}, std::pair{0.0, -250.0}})
          for (const Room& r : rooms)
            if (r.outline.size() >= 3 && inside(r.outline, d.position.X() + dx, d.position.Y() + dy)) beside.insert(&r);
        if (beside.size() == 1) room = *beside.begin();
      }
    }
    CeilingFitting f;
    f.id = d.id;
    f.kind = d.kind;
    f.label = labels.count(d.kind) ? labels.at(d.kind) : d.kind;
    f.note = d.note;
    f.room = room ? room->info.name : std::string();
    // Lane drawpolish3 (例題J・K 天井の器具表「（室の外）エアコン（室内機）」): one on a wall is at the wall's face, just out of the
    // room's outline: the room its front is to.
    if (!room && d.kind != "ac_outdoor") {
      std::vector<gp_Vec> ways;
      if (const auto front = fronts.find(d.id); front != fronts.end() && front->second) ways.push_back(gp_Vec(*front->second));
      else ways = {gp_Vec(1, 0, 0), gp_Vec(-1, 0, 0), gp_Vec(0, 1, 0), gp_Vec(0, -1, 0)};
      std::set<std::string> found;
      for (const gp_Vec& way : ways)
        for (const Room& r : rooms)
          if (r.outline.size() >= 3 && inside(r.outline, d.position.X() + way.X() * 250.0, d.position.Y() + way.Y() * 250.0)) found.insert(r.info.name);
      if (found.size() == 1) f.room = *found.begin();
    }
    f.position = d.position;
    f.airflow = d.airflow;
    if (const auto front = fronts.find(d.id); front != fronts.end()) f.airflow = front->second;
    f.fromFloor = d.position.Z() - storey.floor;
    const auto ceiling = room ? room->ceilingAt(d.position.X(), d.position.Y()) : std::optional<double>();
    // Lane drawreview5: a little under a low ceiling and beside the wall its air goes through (a bath's fan at FL+2,100 under
    // 2,200): on that wall, not on the ceiling.
    const auto throughWall = [&](double under) {
      if (!room || !d.airflow || under <= 1.0) return false;
      const gp_Vec way = gp_Vec(*d.airflow) * kByWall;
      return !inside(room->outline, d.position.X() + way.X(), d.position.Y() + way.Y()) ||
             !inside(room->outline, d.position.X() - way.X(), d.position.Y() - way.Y());
    };
    // What the person said goes first; then where it is; no kind is named here but the hatch (always in the ceiling).
    if (d.kind == kCeilingHatchKind || d.mount == "ceiling") {
      f.place = "ceiling";
    } else if (d.mount == "wall") {
      f.place = "wall";
    } else if (isMepDeviceKind(d.kind)) {
      continue;  // the services' points are the 給排水衛生・電気設備図's
    } else if (Modeler::deviceTakesMount(d.kind)) {
      f.place.clear();  // ceiling or wall: to be given
    } else if (ceiling && d.position.Z() > *ceiling + 1.0) {
      continue;  // in the space over the ceiling
    } else if (ceiling && *ceiling - d.position.Z() <= kOnCeiling && !(offFloor && room) && !throughWall(*ceiling - d.position.Z())) {
      f.place = "ceiling";
    } else if (f.fromFloor >= kHighOnWall) {
      f.place = "wall";
    } else {
      continue;  // on the floor or a counter
    }
    out.push_back(std::move(f));
  }
  return out;
}

std::vector<draw::Table> ceilingPlanTables(const Document& document, const ViewSpec& spec) {
  const Storey storey = storeyOf(document, spec.frame.Location().Z());
  const std::string name = storeyWords(document, storey);
  const std::string suffix = name.empty() ? std::string() : "（" + name + "）";
  std::vector<draw::Table> out;
  const auto rooms = roomsOf(document, storey);
  {
    draw::Table t;
    t.title = "天井仕上表" + suffix;
    t.headers = {"記号", "仕上", "下地", "廻り縁", "室（天井高さ）"};
    std::vector<std::pair<std::string, std::size_t>> rows;  // the symbol -> its row
    std::string bare, open;
    for (const Room& r : rooms) {
      std::string words = r.info.name + "（" + heightWords(r) + "）";
      if (r.finish.noCeiling) {
        open += (open.empty() ? "" : "・") + r.info.name;
        continue;
      }
      if (r.code.empty()) {
        bare += (bare.empty() ? "" : "・") + words;
        continue;
      }
      const auto it = std::find_if(rows.begin(), rows.end(), [&](const auto& k) { return k.first == r.code; });
      if (it != rows.end()) {
        t.rows[it->second][4] += "・" + words;
        continue;
      }
      rows.push_back({r.code, t.rows.size()});
      t.rows.push_back({r.code, r.finish.ceiling, underWords(r, r.finish.ceilingBase), underWords(r, r.finish.cornice), words});
    }
    if (!bare.empty()) t.rows.push_back({"—", kUnknown, kUnknown, kUnknown, bare});
    if (!open.empty()) t.rows.push_back({"—", "天井なし", "—", "—", open});
    if (!t.rows.empty()) out.push_back(std::move(t));
  }
  {
    draw::Table t;
    t.title = "天井の器具表" + suffix;
    t.headers = {"室", "器具", "付け方", "高さ（FL から）", "数", "寸法・仕様"};
    std::map<std::vector<std::string>, int> count;
    std::vector<std::vector<std::string>> order;
    for (const CeilingFitting& f : ceilingFittings(document, spec)) {
      std::string note = f.note;
      if (f.kind == kCeilingHatchKind && !sizeInNote(note)) note += (note.empty() ? "" : "　") + std::string("寸法 ") + kUnknown;
      const std::string height = f.kind == kCeilingHatchKind ? "天井面" : thousands(f.fromFloor);
      // Lane workset3 (例題E: 「2,100」 and 「FL+2100」 in one row): the person's words say the height too; the same one is written once, another stays.
      const std::string again = "FL+" + std::to_string(std::llround(f.fromFloor));
      if (const std::size_t at = note.find(again); at != std::string::npos && (at + again.size() == note.size() || !std::isdigit(static_cast<unsigned char>(note[at + again.size()])))) {
        note.erase(at, again.size());
        while (!note.empty() && note.back() == ' ') note.pop_back();
        while (!note.empty() && note.front() == ' ') note.erase(0, 1);
        const std::string left = "（", right = "）";
        if (note.rfind(left, 0) == 0 && note.size() > left.size() + right.size() && note.find(right) == note.size() - right.size()) note = note.substr(left.size(), note.size() - left.size() - right.size());
      }
      const std::vector<std::string> key{f.room.empty() ? "（室の外）" : f.room, f.label, f.place.empty() ? kUnknown : placeWords(f.place),
                                         height, note.empty() ? "—" : note};
      if (count[key]++ == 0) order.push_back(key);
    }
    std::stable_sort(order.begin(), order.end(), [&](const auto& a, const auto& b) {
      const auto at = [&](const std::string& room) {
        for (std::size_t i = 0; i < rooms.size(); ++i)
          if (rooms[i].info.name == room) return i;
        return rooms.size();
      };
      return at(a[0]) < at(b[0]);
    });
    for (const auto& k : order) t.rows.push_back({k[0], k[1], k[2], k[3], std::to_string(count[k]), k[4]});
    if (!t.rows.empty()) out.push_back(std::move(t));
  }
  return out;
}

void addCeilingPlanMarks(const Document& document, const ViewSpec& spec, View& view) {
  const Storey storey = storeyOf(document, spec.frame.Location().Z());
  const gp_Pnt o = spec.frame.Location();
  const gp_Dir xd = spec.frame.XDirection(), yd = spec.frame.YDirection();
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec v(o, p);
    return gp_Pnt2d(v.Dot(gp_Vec(xd)), v.Dot(gp_Vec(yd)));
  };
  const auto uvs = [&](const std::vector<gp_Pnt>& points) {
    std::vector<gp_Pnt2d> out;
    for (const gp_Pnt& p : points) out.push_back(uv(p));
    return out;
  };
  const double unit = spec.paperScale > 0 ? spec.paperScale : 100.0;  // the length of 1 mm on paper
  const TextHeights heights = textHeights(document);
  const auto rooms = roomsOf(document, storey);
  const auto fittings = ceilingFittings(document, spec);
  view.notes.clear();  // the framing plans' own (no section, no joint here)

  // The columns as their sign (⊠, a 通し柱 in its ring: Drawing.cpp, as the legend's), not filled as the cut bodies are.
  for (const Object& c : document.objects()) {
    const std::string kind = attr(c, "kind");
    if ((kind != "column" && kind != "through_column") || c.shape.IsNull() || !document.isVisible(c.id)) continue;
    const Bnd_Box box = document.worldBounds(c);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (o.Z() < z0 || o.Z() > z1) continue;
    const std::vector<gp_Pnt2d> square{uv(gp_Pnt(x0, y0, 0)), uv(gp_Pnt(x1, y0, 0)), uv(gp_Pnt(x1, y1, 0)), uv(gp_Pnt(x0, y1, 0))};
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const gp_Pnt2d& p : square) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
    view.items.erase(std::remove_if(view.items.begin(), view.items.end(),
                                    [&](const Item& i) {
                                      return i.kind == Item::Kind::Fill && !i.points.empty() &&
                                             std::all_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) {
                                               return p.X() > u0 - 1 && p.X() < u1 + 1 && p.Y() > v0 - 1 && p.Y() < v1 + 1;
                                             });
                                    }),
                     view.items.end());
    view.items.push_back(loopOf(Pen::Cut, square));
  }

  // The openings under the cut (their walls run on over them): where the windows and the doors are, dashed.
  const double cutZ = o.Z();
  for (const Object& wall : document.objects()) {
    if (attr(wall, "kind") != "wall" || wall.shape.IsNull() || !document.isVisible(wall.id)) continue;
    const auto list = Modeler::openingsIn(document, wall.id);
    if (!list) continue;
    for (const auto& op : *list) {
      if (std::abs(op.normal.Z()) > 1e-6 || op.depth <= 0 || op.width <= 0) continue;
      if (op.bottom < storey.floor - 200.0 || op.bottom + op.height > cutZ) continue;
      const gp_Vec n(op.normal), along = gp_Vec(0, 0, 1).Crossed(n);
      const auto at = [&](double s, double d) { return uv(op.center.Translated(along * s - n * d)); };
      const double h = op.width / 2;
      Item box = loopOf(Pen::Hidden, {at(-h, 0), at(h, 0), at(h, op.depth), at(-h, op.depth)});
      box.legend = "窓・出入口（上に壁があるもの）";
      view.items.push_back(std::move(box));
    }
  }

  // The rooms' outlines, the slopes and the steps.
  std::vector<Item> marks;       // what the words keep clear of
  std::vector<Rect> symbolBoxes;
  std::vector<std::vector<gp_Pnt2d>> bare;  // where no finish's pattern goes: the floor's holes, the symbols
  // The hole of the floor over the first storey (the stair's, a 吹抜): no ceiling there, crossed as the 床伏図 cross it.
  for (const FloorLevel& l : document.settings().levels)
    if (floorLevelStorey(l.name) == 1 && std::abs(l.elevation - storey.floor) < 1.0) {
      // Lane housefix1: the parts of them with no ceiling (not the corner a stair that turns does not go through); the word in
      // the largest part.
      struct Bare {
        FloorHole hole;
        bool named;
        std::size_t of;  // which hole of the floor it is a part of
      };
      std::vector<Bare> parts;
      std::size_t count = 0;
      for (const FloorHole& hole : ceilingFloorHoles(document)) {
        double underside = storey.floor + 2400.0;
        for (const Room& r : rooms)
          if (r.outline.size() >= 3 && inside(r.outline, (hole.at[0] + hole.at[2]) / 2, (hole.at[1] + hole.at[3]) / 2))
            if (const auto z = r.ceilingAt((hole.at[0] + hole.at[2]) / 2, (hole.at[1] + hole.at[3]) / 2)) underside = *z;
        const auto open = holeWithoutCeiling(document, hole, underside);
        std::size_t largest = 0;
        const auto sizeOf = [](const std::array<double, 4>& r) { return (r[2] - r[0]) * (r[3] - r[1]); };
        for (std::size_t i = 1; i < open.size(); ++i)
          if (sizeOf(open[i]) > sizeOf(open[largest])) largest = i;
        for (std::size_t i = 0; i < open.size(); ++i) parts.push_back({{open[i], hole.stair, hole.given}, i == largest, count});
        ++count;
      }
      // One hole's parts side by side are one outline.
      const auto touches = [](const std::array<double, 4>& a, const std::array<double, 4>& b) {
        const double w = std::min(a[2], b[2]) - std::max(a[0], b[0]), h = std::min(a[3], b[3]) - std::max(a[1], b[1]);
        return w > -1.0 && h > -1.0 && std::max(w, h) > 1.0;
      };
      for (auto& [hole, named, of] : parts) {
        auto& [x0, y0, x1, y1] = hole.at;
        constexpr double kReach = 250.0;  // over a wall
        const auto boxOf = [](const Room& r) {
          std::array<double, 4> b{1e300, 1e300, -1e300, -1e300};
          for (const gp_Pnt& p : r.outline) b = {std::min(b[0], p.X()), std::min(b[1], p.Y()), std::max(b[2], p.X()), std::max(b[3], p.Y())};
          return b;
        };
        // A room under one side of the stair's hole, all along it, has a ceiling of its own (a store under the stair; it
        // may run on past the hole): the hole's part beside it.
        for (const Room& r : rooms) {
          if (!hole.stair || r.outline.size() < 3) continue;
          const auto b = boxOf(r);
          const bool inX = b[0] > x0 - kReach && b[2] < x1 + kReach, inY = b[1] > y0 - kReach && b[3] < y1 + kReach;
          if (b[2] < x0 + 100 || b[0] > x1 - 100 || b[3] < y0 + 100 || b[1] > y1 - 100) continue;
          // Lane drawpolish3 (例題G 「ホール・階段」: the hall the stair is in covers the whole hole and took it away, a ceiling
          // drawn over the stair): only a room under a part of it.
          if (b[0] < x0 + kReach && b[2] > x1 - kReach && b[1] < y0 + kReach && b[3] > y1 - kReach) continue;
          if (inY && b[0] < x0 + kReach && b[2] > x1 - kReach) {
            if (b[1] - y0 < y1 - b[3]) y0 = b[3];
            else y1 = b[1];
          } else if (inX && b[1] < y0 + kReach && b[3] > y1 - kReach) {
            if (b[0] - x0 < x1 - b[2]) x0 = b[2];
            else x1 = b[0];
          }
        }
        for (const Room& r : rooms) {  // to the faces of the walls round it: the room's edges met from its middle
          const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
          if (r.outline.size() < 3 || !inside(r.outline, cx, cy)) continue;
          for (std::size_t i = 0, j = r.outline.size() - 1; i < r.outline.size(); j = i++) {
            const gp_Pnt &a = r.outline[i], &b = r.outline[j];
            if ((a.Y() > cy) != (b.Y() > cy)) {
              const double x = a.X() + (b.X() - a.X()) * (cy - a.Y()) / (b.Y() - a.Y());
              if (x <= cx) x0 = std::max(x0, x);
              else x1 = std::min(x1, x);
            }
            if ((a.X() > cx) != (b.X() > cx)) {
              const double y = a.Y() + (b.Y() - a.Y()) * (cx - a.X()) / (b.X() - a.X());
              if (y <= cy) y0 = std::max(y0, y);
              else y1 = std::min(y1, y);
            }
          }
          break;
        }
      }
      for (const auto& [hole, named, of] : parts) {
        const auto [x0, y0, x1, y1] = hole.at;
        if (x1 - x0 < 100 || y1 - y0 < 100) continue;
        const std::vector<gp_Pnt2d> c = uvs({gp_Pnt(x0, y0, 0), gp_Pnt(x1, y0, 0), gp_Pnt(x1, y1, 0), gp_Pnt(x0, y1, 0)});
        Item word;
        word.kind = Item::Kind::Text;
        word.pen = Pen::Text;
        word.text = hole.stair ? "階段" : "吹抜";
        word.height = heights.room;
        word.hAlign = word.vAlign = 1;
        word.points = {gp_Pnt2d((c[0].XY() + c[2].XY()) / 2)};
        bare.push_back(c);
        std::vector<Item> drawn;
        const std::array<double, 4> own = hole.at;
        std::vector<std::array<double, 4>> beside;
        for (const Bare& other : parts)
          if (&other.hole != &hole && other.of == of && touches(other.hole.at, own)) beside.push_back(other.hole.at);
        if (beside.empty()) drawn.push_back(loopOf(Pen::Visible, c));
        else
          for (int side = 0; side < 4; ++side) {  // its edges, without where the part beside it goes on
            const bool level = side % 2 == 1;     // along x (at y0 or y1)
            const double at = own[static_cast<std::size_t>(side)];
            std::vector<std::pair<double, double>> left{{own[level ? 0 : 1], own[level ? 2 : 3]}};
            for (const auto& b : beside) {
              if (b[level ? 1 : 0] > at + 1.0 || b[level ? 3 : 2] < at - 1.0) continue;
              const double lo = b[level ? 0 : 1], hi = b[level ? 2 : 3];
              std::vector<std::pair<double, double>> rest;
              for (const auto& [p, q] : left) {
                if (std::min(q, lo) - p > 1.0) rest.push_back({p, std::min(q, lo)});
                if (q - std::max(p, hi) > 1.0) rest.push_back({std::max(p, hi), q});
              }
              left = std::move(rest);
            }
            for (const auto& [p, q] : left) {
              const auto ends = level ? uvs({gp_Pnt(p, at, 0), gp_Pnt(q, at, 0)}) : uvs({gp_Pnt(at, p, 0), gp_Pnt(at, q, 0)});
              drawn.push_back(segment(Pen::Visible, ends[0], ends[1]));
            }
          }
        for (const auto& [p, q] : {std::make_pair(c[0], c[2]), std::make_pair(c[1], c[3])})
          if (beside.empty() || named)  // one cross for one hole
            for (const auto& [from, to] : draw::clearOfText(p, q, named ? std::vector<const Item*>{&word} : std::vector<const Item*>{}, unit, 0.8))
              drawn.push_back(segment(Pen::Visible, from, to));
        if (named) drawn.push_back(word);
        for (Item& i : drawn) marks.push_back(i), view.items.push_back(std::move(i));
        view.symbols.insert(hole.stair ? "floor_hole_stair" : "floor_hole");
      }
      break;
    }
  std::string openRooms;
  for (const Room& r : rooms) {
    if (r.outline.size() < 3) {
      openRooms += (openRooms.empty() ? "" : "・") + r.info.name;
      continue;
    }
    view.items.push_back(loopOf(Pen::Visible, uvs(r.outline)));
    view.roomAreas.push_back(uvs(r.outline));
    if (r.slope && r.slope->pieces.size() > 1)
      for (const SlopedCeilingPiece& p : r.slope->pieces) {
        Item edge = loopOf(Pen::Visible, uvs(p.outline));
        edge.dash = 3;
        edge.legend = "天井の勾配・高さの変わり目";
        marks.push_back(edge);
        view.items.push_back(std::move(edge));
      }
    if (r.slope)
      for (const SlopedCeilingPiece& p : r.slope->pieces) {
        const double g = std::hypot(p.a, p.b);
        if (p.flat || g < 1e-6 || p.outline.size() < 3) continue;
        double x = 0, y = 0;
        for (const gp_Pnt& q : p.outline) x += q.X(), y += q.Y();
        const double n = static_cast<double>(p.outline.size());
        const gp_Pnt mid(x / n, y / n, 0);
        const gp_Vec down(-p.a / g, -p.b / g, 0);
        const gp_Pnt2d tail = uv(mid.Translated(down * (-5.0 * unit))), tip = uv(mid.Translated(down * (5.0 * unit)));
        gp_Vec2d d(tail, tip);
        d.Normalize();
        for (Item i : {segment(Pen::Visible, tail, tip), segment(Pen::Visible, tip, tip.Translated(d.Rotated(0.45) * (-2.0 * unit))),
                       segment(Pen::Visible, tip, tip.Translated(d.Rotated(-0.45) * (-2.0 * unit)))}) {
          i.legend = "天井の勾配（矢印の先が低い）";
          marks.push_back(i);
          view.items.push_back(std::move(i));
        }
      }
    for (const Step& s : r.steps) {
      Item edge = loopOf(Pen::Visible, uvs(s.outline));
      edge.dash = 3;
      edge.legend = "天井の勾配・高さの変わり目";
      marks.push_back(edge);
      view.items.push_back(std::move(edge));
    }
  }

  // The fittings: their symbols (as the floor plans' and the legend's), the hatch at its size when given.
  std::vector<gp_Pnt2d> centres;
  int hatchesUnsized = 0;
  for (const CeilingFitting& f : fittings) {
    const gp_Pnt2d c = uv(f.position);
    centres.push_back(c);
    gp_Vec2d air(1, 0);
    if (f.airflow) {
      const gp_Vec v(*f.airflow);
      air = gp_Vec2d(v.Dot(gp_Vec(xd)), v.Dot(gp_Vec(yd)));
    }
    const auto size = f.kind == kCeilingHatchKind ? sizeInNote(f.note) : std::nullopt;
    std::vector<Item> symbol;
    if (size) {
      const double w = size->first / 2, h = size->second / 2, in = std::min({0.5 * unit, w / 3, h / 3});
      for (const double k : {0.0, in})
        symbol.push_back(loopOf(Pen::Visible, {c.Translated(gp_Vec2d(-w + k, -h + k)), c.Translated(gp_Vec2d(w - k, -h + k)),
                                               c.Translated(gp_Vec2d(w - k, h - k)), c.Translated(gp_Vec2d(-w + k, h - k))}));
      const double lw = w - in, lh = h - in;  // the lid crossed (deviceSymbol)
      symbol.push_back(segment(Pen::Visible, c.Translated(gp_Vec2d(-lw, -lh)), c.Translated(gp_Vec2d(lw, lh))));
      symbol.push_back(segment(Pen::Visible, c.Translated(gp_Vec2d(-lw, lh)), c.Translated(gp_Vec2d(lw, -lh))));
    } else {
      symbol = draw::deviceSymbol(f.kind, c, air, unit);
      hatchesUnsized += f.kind == kCeilingHatchKind;
    }
    Rect box{c.X(), c.Y(), c.X(), c.Y()};
    const auto grow = [&](const gp_Pnt2d& p, double r) {
      box = {std::min(box.x0, p.X() - r), std::min(box.y0, p.Y() - r), std::max(box.x1, p.X() + r), std::max(box.y1, p.Y() + r)};
    };
    for (Item& i : symbol) {
      if (i.kind == Item::Kind::Arc) grow(i.centre, i.radius);
      else if (i.kind != Item::Kind::Text)
        for (const gp_Pnt2d& p : i.points) grow(p, 0);
      marks.push_back(i);
      view.items.push_back(std::move(i));
    }
    symbolBoxes.push_back(box);
    view.symbols.insert("device:" + f.kind + "|" + f.note);
    if (f.place != "ceiling") {
      View::BracingMark mark;
      mark.text = f.place == "wall" ? "FL+" + thousands(f.fromFloor) : placeWords(f.place);
      mark.height = heights.mark;
      mark.opening = true;
      const double w = wordsWidth(mark.text, mark.height) * unit / 2;
      // Beside its symbol, in the room (not across its wall) when there is a side for it.
      mark.at = gp_Pnt2d(c.X(), box.y1 + 2.0 * unit);
      const auto room = std::find_if(rooms.begin(), rooms.end(), [&](const Room& r) {
        return r.outline.size() >= 3 && inside(r.outline, f.position.X(), f.position.Y());
      });
      if (room != rooms.end()) {
        const auto area = uvs(room->outline);
        for (const gp_Pnt2d& at : {mark.at, gp_Pnt2d(c.X(), box.y0 - 2.0 * unit), gp_Pnt2d(box.x0 - w - 0.6 * unit, c.Y()),
                                   gp_Pnt2d(box.x1 + w + 0.6 * unit, c.Y())}) {
          Item i;
          i.kind = Item::Kind::Text;
          i.pen = Pen::Text;
          i.text = mark.text;
          i.height = mark.height;
          i.hAlign = i.vAlign = 1;
          i.points = {at};
          if (!draw::textFitsInside(i, area, unit, 0.3)) continue;
          mark.at = at;
          break;
        }
      }
      mark.target = gp_Pnt2d((box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2);
      view.bracingMarks.push_back(mark);
      symbolBoxes.back() = {std::min(box.x0, mark.at.X() - w), std::min(box.y0, mark.at.Y() - 1.6 * unit), std::max(box.x1, mark.at.X() + w),
                            std::max(box.y1, mark.at.Y() + 1.6 * unit)};
      Item words;  // the room's words keep off it
      words.kind = Item::Kind::Text;
      words.pen = Pen::Text;
      words.points = {mark.at};
      words.text = mark.text;
      words.height = mark.height;
      words.hAlign = words.vAlign = 1;
      marks.push_back(std::move(words));
    }
  }

  // The distances to what is on the ceiling, room by room: from the nearer wall's face to the centres one after another,
  // across and up; a place already told by another fitting's distance is not told again.
  std::vector<Rect> dimensionBoxes;
  for (const Room& r : rooms) {
    if (r.outline.size() < 3) continue;
    const auto area = uvs(r.outline);
    std::vector<std::size_t> mine;
    for (std::size_t k = 0; k < fittings.size(); ++k)
      if (fittings[k].place != "wall" && inside(r.outline, fittings[k].position.X(), fittings[k].position.Y())) mine.push_back(k);
    std::vector<ceiling::Stop> stops;
    for (const std::size_t k : mine) stops.push_back({centres[k]});
    ceiling::addDistances(area, stops, symbolBoxes, unit, heights.dimension, view.dimensions, marks, dimensionBoxes);
  }

  // Lane sitefix2 (B-8): the fittings on the walls, along them from the nearest grid line.
  {
    std::vector<Item> drawn = view.items;
    drawn.insert(drawn.end(), marks.begin(), marks.end());  // and the distances' values, laid out later
    draw::placing::Ground ground(drawn, unit);
    const std::set<std::string> missing =
        addWallFittingPlaces(document, spec, view, [&](const draw::placing::Chain& c, const std::vector<draw::placing::Side>& sides) {
          auto placed = draw::placing::placeChain(c, sides, 2.5, 14.0, ground, unit, heights.dimension, [](const std::vector<Item>&) { return true; });
          if (!placed) return false;
          for (Item& i : *placed) {
            ground.add(i), marks.push_back(i);
            view.items.push_back(std::move(i));
          }
          return true;
        });
    std::string names;
    for (const std::string& n : missing) names += (names.empty() ? "" : "・") + n;
    if (!names.empty()) view.calculationNotes.push_back("通り芯からの位置を書く場所が無い壁付きの器具：" + names + "（平面詳細図・モデルの位置による）。");
  }

  addCeilingFurnishings(document, storey.floor, storey.next, unit, uv, view, marks);  // lane fitout1

  // Lane ceiling2: each finish's own pattern under it all (the lines stop at the words when the sheet is laid out), and
  // its row in the legend: its symbol and its name, with the board under it when the name alone is another's too.
  for (const Rect& b : symbolBoxes) {
    const double g = 0.6 * unit;
    bare.push_back({gp_Pnt2d(b.x0 - g, b.y0 - g), gp_Pnt2d(b.x1 + g, b.y0 - g), gp_Pnt2d(b.x1 + g, b.y1 + g), gp_Pnt2d(b.x0 - g, b.y1 + g)});
  }
  {
    std::map<int, const Room*> finishes;
    bool notGiven = false;
    std::vector<Item> patterns;
    for (const Room& r : rooms) {
      if (r.finish.noCeiling || r.outline.size() < 3) continue;
      if (r.code.size() < 2) {
        notGiven = true;
        continue;
      }
      const int index = std::atoi(r.code.c_str() + 1) - 1;
      finishes.emplace(index, &r);
      std::vector<std::vector<gp_Pnt2d>> areas;
      if (r.slope)  // where it is: a part under no roof has none
        for (const SlopedCeilingPiece& p : r.slope->pieces) areas.push_back(uvs(p.outline));
      else areas.push_back(uvs(r.outline));
      for (Item& i : ceilingPattern(index, areas, bare, unit)) patterns.push_back(std::move(i));
    }
    view.items.insert(view.items.begin(), std::make_move_iterator(patterns.begin()), std::make_move_iterator(patterns.end()));
    for (const auto& [index, r] : finishes) {
      std::string words = r->code + "　" + r->finish.ceiling;
      if (std::any_of(finishes.begin(), finishes.end(), [&, of = r](const auto& f) { return f.second != of && f.second->finish.ceiling == of->finish.ceiling; }))
        words += "（下地 " + underWords(*r, r->finish.ceilingBase) + "・廻り縁 " + underWords(*r, r->finish.cornice) + "）";
      char order[8];
      std::snprintf(order, sizeof order, "%04d", std::min(index, 9998));
      view.symbols.insert(kCeilingFinishSymbol + std::string(order) + "|" + words);
    }
    if (notGiven) view.symbols.insert(kCeilingFinishSymbol + std::string("9999|天井の仕上 ") + kUnknown + "（模様なし）");
  }

  // Each step's own height, then the rooms' words: the name, the finish's symbol and the ceiling height, clear of all that.
  const auto put = [&](const std::vector<std::pair<std::string, double>>& lines, const std::vector<gp_Pnt2d>& area, const gp_Pnt2d& want) {
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt2d& p : area) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    const double pitch = 3.8 * unit, step = 1.5 * unit;
    std::vector<gp_Pnt2d> places{want};
    for (double x = x0 + step / 2; x < x1; x += step)
      for (double y = y0 + step / 2; y < y1; y += step) places.emplace_back(x, y);
    std::stable_sort(places.begin(), places.end(), [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.SquareDistance(want) < b.SquareDistance(want); });
    // Lane ceiling2: what is cut within the room too (a wall's end standing into a kitchen), not the walls round it.
    std::vector<Item> walls;
    for (const Item& i : view.items) {
      if ((i.pen != Pen::Cut && i.pen != Pen::Visible) || draw::isFloorPattern(i) || i.points.empty()) continue;
      double a0 = 1e300, b0 = 1e300, a1 = -1e300, b1 = -1e300;
      for (const gp_Pnt2d& p : i.points) a0 = std::min(a0, p.X()), b0 = std::min(b0, p.Y()), a1 = std::max(a1, p.X()), b1 = std::max(b1, p.Y());
      const double in = 0.5 * unit;
      if (a0 < x1 - in && a1 > x0 + in && b0 < y1 - in && b1 > y0 + in) walls.push_back(i);
    }
    for (const gp_Pnt2d& c : places) {
      std::vector<Item> block;
      bool clear = true;
      for (std::size_t k = 0; k < lines.size() && clear; ++k) {
        Item i;
        i.kind = Item::Kind::Text;
        i.pen = Pen::Text;
        i.text = lines[k].first;
        i.height = lines[k].second;
        i.hAlign = i.vAlign = 1;
        i.points = {gp_Pnt2d(c.X(), c.Y() + pitch * ((static_cast<double>(lines.size()) - 1) / 2 - static_cast<double>(k)))};
        clear = draw::textFitsInside(i, area, unit, 0.5) && draw::textIsClear(i, marks, unit, 0.8) && draw::textIsClear(i, walls, unit, 0.3);
        block.push_back(std::move(i));
      }
      if (!clear) continue;
      for (Item& i : block) marks.push_back(i), view.items.push_back(std::move(i));
      return true;
    }
    return false;
  };
  for (const Room& r : rooms)
    for (const Step& s : r.steps) {
      const auto area = uvs(s.outline);
      gp_XY mid(0, 0);
      for (const gp_Pnt2d& p : area) mid += p.XY();
      mid /= static_cast<double>(area.size());
      const std::string words = "CH=" + thousands(s.height);
      if (!put({{words, heights.dimension}}, area, gp_Pnt2d(mid))) view.bracingMarks.push_back({gp_Pnt2d(mid), words, heights.dimension, true});
    }
  for (const Room& r : rooms) {
    const std::string finish = r.finish.noCeiling ? std::string() : r.code.empty() ? "仕上 " + kUnknown : r.code;
    const std::string height = heightWords(r);
    if (r.outline.size() < 3) {  // not closed: its words by its marker
      view.bracingMarks.push_back({uv(r.info.at), r.info.name + " " + finish + " " + height, heights.dimension, false, true});
      continue;
    }
    const auto area = uvs(r.outline);
    const gp_Pnt2d want = uv(r.info.at);
    std::vector<std::vector<std::pair<std::string, double>>> ways;
    if (r.slope) ways.push_back({{r.info.name, heights.room}, {finish + " 勾配天井", heights.dimension}, {height, heights.dimension}});
    ways.push_back({{r.info.name, heights.room}, {finish, heights.dimension}, {height, heights.dimension}});
    if (finish.empty()) ways = {{{r.info.name, heights.room}, {height, heights.dimension}}};
    else if (r.code.size() > 0) ways.insert(ways.begin() + (r.slope ? 1 : 0), {{r.info.name, heights.room}, {finish + "  " + height, heights.dimension}});
    ways.push_back({{r.info.name + " " + finish + (finish.empty() ? "" : " ") + height, heights.dimension}});
    const bool placed = std::any_of(ways.begin(), ways.end(), [&](const auto& lines) { return put(lines, area, want); });
    if (placed) continue;
    // A room too small for them (a toilet, a store): outside on a leader, off the other rooms' floors. The leader's point
    // is in the room, off the symbols and the lines there, the nearest such place to the room's marker.
    View::BracingMark mark{want, r.info.name + " " + finish + (finish.empty() ? "" : " ") + height, heights.dimension, false, true};
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt2d& p : area) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    double nearest = 1e300;
    std::vector<gp_Pnt2d> points;
    for (double x = x0 + unit; x < x1; x += unit)
      for (double y = y0 + unit; y < y1; y += unit) {
        const gp_Pnt2d c(x, y);
        Item dot;
        dot.kind = Item::Kind::Text;
        dot.text = "・";
        dot.height = 1.0;
        dot.hAlign = dot.vAlign = 1;
        dot.points = {c};
        if (!draw::textFitsInside(dot, area, unit, 0.3) || !draw::textIsClear(dot, marks, unit, 0.3)) continue;
        points.push_back(c);
        if (c.Distance(want) < nearest) nearest = c.Distance(want), mark.at = c;
      }
    // Some 40 of them, all over the room, not in its very corners.
    const std::vector<gp_Pnt2d> all = points;
    points.erase(std::remove_if(points.begin(), points.end(), [&](const gp_Pnt2d& p) {
      return std::min({p.X() - x0, x1 - p.X(), p.Y() - y0, y1 - p.Y()}) < 2.0 * unit;
    }), points.end());
    if (points.empty()) points = all;
    for (std::size_t k = 0, step = points.size() / 40 + 1; k < points.size(); k += step) mark.outFrom.push_back(points[k]);
    view.bracingMarks.push_back(std::move(mark));
  }

  {  // lane fitout1: the way a boarded ceiling's boards run
    std::vector<LayingRoom> laid;
    for (const Room& r : rooms)
      if (!r.finish.noCeiling) laid.push_back({r.info.name, r.finish.ceiling, r.finish.ceilingDirection, r.finish.ceilingStart, r.outline});
    std::vector<Item> drawn;
    for (const Item& i : view.items)
      if (!draw::isFloorPattern(i)) drawn.push_back(i);
    drawn.insert(drawn.end(), marks.begin(), marks.end());
    draw::placing::Ground ground(drawn, unit);
    for (std::string& note : addLayingMarks(laid, true, unit, uv, [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { return ground.near(draw::placing::Box2{a.X(), a.Y(), b.X(), b.Y()}); },
                                            [&](std::vector<Item>&& items) { for (Item& i : items) ground.add(i), view.items.push_back(std::move(i)); }))
      view.calculationNotes.push_back(std::move(note));
  }
  {  // lane refcompare4: the lights still 案
    const LightModel lights = lightModel(document);
    const int storey = lights.storeyAt(spec.frame.Location().Z());
    int n = 0;
    for (const LightDevice& d : lightDevicesIn(document)) n += d.proposed && lightDeviceKind(d.kind)->place == "ceiling" && lights.storeyOf(d) == storey;
    if (n > 0) view.calculationNotes.push_back(proposedDevicesNote(n));
  }
  view.calculationNotes.push_back("天井を床に映して見た向き（平面図と同じ向き）。CH は室の床から天井までの高さ、C1・C2…は天井仕上表の記号。");
  if (std::any_of(view.symbols.begin(), view.symbols.end(), [](const std::string& k) { return k.rfind(kCeilingFinishSymbol, 0) == 0; }))
    view.calculationNotes.push_back("天井の模様は仕上の記号の見分けで、仕上材の割付ではありません。");
  if (!view.dimensions.empty())
    view.calculationNotes.push_back("天井の器具の寸法は室の壁の面から器具の芯まで、壁付けの器具は近い通り芯から芯まで（mm）。壁付けは FL からの高さを添えています。");
  if (view.symbols.count("floor_hole_stair") || view.symbols.count("floor_hole"))
    view.calculationNotes.push_back("×の所は上の階の床の開口（階段・吹抜）で、この階の天井はありません。");
  view.calculationNotes.push_back("天井下地（野縁・吊木）はモデルに無いので描いていません（割付は未入力）。");
  if (hatchesUnsized > 0) view.calculationNotes.push_back("天井点検口 " + std::to_string(hatchesUnsized) + " か所の寸法が未入力です（記号の大きさは実寸ではありません）。");
  if (rooms.empty()) view.calculationNotes.push_back("この階に室がありません（室を置くと、天井の高さと仕上が入ります）。");
  if (!openRooms.empty()) view.calculationNotes.push_back("壁で閉じていない室（天井の形は未入力）：" + openRooms + "。");
}

}  // namespace sbr::doc
