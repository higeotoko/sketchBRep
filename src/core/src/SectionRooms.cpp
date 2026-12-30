// Lane hdraw (例題H の最後の比べ #3): the rooms on the sections, their names and ceiling heights (SectionRooms.h).
#include "sbr/doc/SectionRooms.h"
#include "sbr/doc/PlanDetails.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cmath>
#include <map>
#include <optional>
#include <string>

#include <array>

#include <BRepAdaptor_Surface.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4

namespace sbr::doc {

namespace {
std::string grouped(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", v);
  std::string d = b;
  for (int i = static_cast<int>(d.size()) - 3; i > 0 && d[static_cast<std::size_t>(i) - 1] != '-'; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

// Lane hlast (例題H の 3 回目の比べ 申4): the parts of a room's ceiling line from `a` to `b` (plan points on the cut, 0..1
// along it) that lie under the floor of the storey above `floor`: the frame's floor boards (floor_sheathing, cut round the
// stairwell by the frame's floor_openings) and the slabs (create_slab, opened by open_floor_for_stair: their downward
// faces, holes and all) whose underside is within 400 under the next storey's level. Where the model has no floor up there
// at all (none drawn, or the top storey under its roof), the whole line, as before.
std::vector<std::pair<double, double>> ceilingRuns(const Document& document, const gp_Pnt& a, const gp_Pnt& b, double floor) {
  std::vector<std::pair<double, double>> whole{{0.0, 1.0}};
  std::optional<double> above;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.elevation > floor + 1000.0 && (!above || l.elevation < *above)) above = l.elevation;
  if (!above) return whole;
  std::vector<std::array<double, 4>> boards;
  std::vector<TopoDS_Face> slabs;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    if (k->second != "floor_sheathing" && k->second != "slab") continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (z0 < *above - 400.0 || z0 > *above + 50.0) continue;
    if (k->second == "floor_sheathing") {
      boards.push_back({x0, y0, x1, y1});
      continue;
    }
    for (TopExp_Explorer e(document.worldShape(o), TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = surface.Plane().Axis().Direction();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (n.Z() > -1 + 1e-6) continue;  // the downward faces
      slabs.push_back(face);
    }
  }
  if (boards.empty() && slabs.empty()) return whole;
  // Only inside the storey above's outline is a missing floor a well: past it (a lean-to's room under its own roof) the
  // ceiling is there with no floor over it.
  const auto storeyAbove = Modeler::enclosedOutlines(document, *above);
  if (storeyAbove.empty()) return whole;
  const auto underStorey = [&](double x, double y) {
    for (const auto& loop : storeyAbove) {
      bool in = false;
      for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
        if ((loop[i].Y() > y) != (loop[j].Y() > y) && x < (loop[j].X() - loop[i].X()) * (y - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X())
          in = !in;
      if (in) return true;
    }
    return false;
  };
  const auto covered = [&](double x, double y) {
    if (!underStorey(x, y)) return true;
    for (const auto& r : boards)
      if (x >= r[0] - 1.0 && x <= r[2] + 1.0 && y >= r[1] - 1.0 && y <= r[3] + 1.0) return true;
    for (const TopoDS_Face& f : slabs) {
      BRepAdaptor_Surface s(f);
      BRepClass_FaceClassifier inside(f, gp_Pnt(x, y, s.Plane().Location().Z()), 1e-3);
      if (inside.State() == TopAbs_IN || inside.State() == TopAbs_ON) return true;
    }
    return false;
  };
  const double length = std::hypot(b.X() - a.X(), b.Y() - a.Y());
  if (length < 1.0) return whole;
  const int steps = std::max(2, static_cast<int>(std::ceil(length / 50.0)));
  std::vector<std::pair<double, double>> runs;
  std::optional<double> start;
  for (int i = 0; i <= steps; ++i) {
    const double t = static_cast<double>(i) / steps;
    const bool in = covered(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
    if (in && !start) start = t;
    if ((!in || i == steps) && start) {
      const double end = in ? 1.0 : static_cast<double>(i - 1) / steps;
      if ((end - *start) * length >= 100.0) runs.push_back({*start, end});
      start.reset();
    }
  }
  // Runs a step apart (the joint between two boards) as one.
  std::vector<std::pair<double, double>> merged;
  for (const auto& r : runs) {
    if (!merged.empty() && (r.first - merged.back().second) * length <= 120.0) merged.back().second = r.second;
    else merged.push_back(r);
  }
  // The room's own ends: a run reaching within a step of an end goes to it (the boards stop at the walls' faces).
  if (!merged.empty()) {
    if (merged.front().first * length <= 300.0) merged.front().first = 0.0;
    if ((1.0 - merged.back().second) * length <= 300.0) merged.back().second = 1.0;
  }
  return merged;
}

// Lane nobori4: a sloped ceiling (勾配天井) across the room on the section where the model has no board for it: short lines
// along the ceiling as worked out from the roofs (doc::slopedCeiling), between where the cut enters (ua) and leaves (ub).
template <class Local>
void slopedCeilingLines(const SlopedCeiling& c, const gp_Pnt& a, const gp_Pnt& b, double ua, double ub, const Local& local,
                        std::vector<draw::Item>& out) {
  constexpr int kSteps = 96;
  std::optional<gp_Pnt2d> last;
  for (int i = 0; i <= kSteps; ++i) {
    const double t = static_cast<double>(i) / kSteps;
    const double x = a.X() + (b.X() - a.X()) * t, y = a.Y() + (b.Y() - a.Y()) * t;
    // just inside the room at its two ends
    const double xi = x + (i == 0 ? (b.X() - a.X()) * 1e-4 : i == kSteps ? (a.X() - b.X()) * 1e-4 : 0.0);
    const double yi = y + (i == 0 ? (b.Y() - a.Y()) * 1e-4 : i == kSteps ? (a.Y() - b.Y()) * 1e-4 : 0.0);
    const auto z = slopedCeilingZ(c, xi, yi);
    if (!z) {
      last.reset();
      continue;
    }
    const gp_Pnt2d p(ua + (ub - ua) * t, local(gp_Pnt(x, y, *z)).Y());
    if (last) {
      draw::Item line;
      line.kind = draw::Item::Kind::Line;
      line.pen = draw::Pen::Visible;
      line.points = {*last, p};
      out.push_back(std::move(line));
    }
    last = p;
  }
}
}  // namespace

void addSectionRooms(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal, const std::vector<draw::Item>& items,
                     const std::vector<draw::DimensionMark>& dimensions, double valueHeight, std::vector<draw::View::BracingMark>& marks,
                     std::vector<draw::Item>& out) {
  if (spec.kind != draw::ViewKind::Section || !spec.heightDims || spec.insulation || !spec.framingPreset.empty()) return;
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const auto local = [&](const gp_Pnt& p) { return p.Transformed(toLocal); };
  std::map<std::string, const RoomRow*> rows;
  const RoomSchedule schedule = roomSchedule(document);
  for (const RoomRow& r : schedule.rows) rows[r.id] = &r;
  for (const RoomInfo& room : Modeler::roomsIn(document)) {
    if (!room.closed || !room.problem.empty() || !document.isVisible(room.id)) continue;
    const auto row = rows.find(room.id);
    if (row == rows.end()) continue;
    const RoomRow& r = *row->second;
    // Its floor: its storey's level (else the marker's height), and its own offset from it when given (an entrance's -180).
    double floor = room.at.Z();
    for (const FloorLevel& l : document.settings().levels)
      if (!r.level.empty() && l.name == r.level) floor = l.elevation;
    if (r.floorOffset) floor += *r.floorOffset;
    const std::vector<gp_Pnt>& outline = room.innerKnown && room.inner.size() >= 3 ? room.inner : room.centre;
    if (outline.size() < 3) continue;
    // Where the cut crosses its outline: pairs of crossings along the section (an L-shaped room may be cut twice).
    std::vector<std::pair<double, gp_Pnt>> crossings;
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const gp_Pnt& a = outline[i];
      const gp_Pnt& b = outline[(i + 1) % outline.size()];
      const gp_Pnt la = local(a), lb = local(b);
      if ((la.Z() > 0) == (lb.Z() > 0)) continue;
      const double t = la.Z() / (la.Z() - lb.Z());
      const gp_Pnt at(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t, floor);
      crossings.push_back({local(at).X(), at});
    }
    std::sort(crossings.begin(), crossings.end(), [](const auto& l, const auto& m) { return l.first < m.first; });
    const bool ceiling = !r.noCeiling && r.ceilingHeight > 0;
    for (std::size_t k = 0; k + 1 < crossings.size(); k += 2) {
      const gp_Pnt a = crossings[k].second, b = crossings[k + 1].second;
      if (crossings[k + 1].first - crossings[k].first < 300.0) continue;  // grazed, not a room on the section
      const double height = ceiling ? r.ceilingHeight : 2400.0;
      const gp_Pnt mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, floor + height * 0.45);
      const gp_Pnt lm = local(mid);
      // As a room's name: over the grid lines and the dashed ones (they stop at it), not off to the side. Lane sectab (例題H
      // の 2 回目の比べ 申2): kept within the room as cut, from its floor to its ceiling across its plan (searched clear only
      // there): moved out it was written on the storey above or over the roof, and read as a room there.
      draw::View::BracingMark name{gp_Pnt2d(lm.X(), lm.Y()), r.name, 2.5, false, true};
      name.within = true;
      name.lo = gp_Pnt2d(crossings[k].first, local(a).Y());
      name.hi = gp_Pnt2d(crossings[k + 1].first, local(gp_Pnt(a.X(), a.Y(), floor + height)).Y());
      marks.push_back(name);
      if (!ceiling) continue;
      // Lane sectab (例題H の 2 回目の比べ 申4): the ceiling itself, a line across the room at its height (規則 第1条の3 表一
      // 断面図「各階の床及び天井の高さ」: the height was given by CH only, the room open to the roof space over it), unless the
      // model has the room's ceiling (make_ceilings: drawn cut with the model).
      {
        bool modelled = false;
        for (const Object& o : document.objects()) {
          const auto kind = o.attributes.find("kind"), of = o.attributes.find("room");
          modelled |= kind != o.attributes.end() && kind->second == "ceiling" && of != o.attributes.end() && of->second == room.id &&
                      document.isVisible(o.id);
        }
        const auto sloped = r.ceilingSloped && !modelled ? slopedCeilingOfRoom(document, room.id) : std::nullopt;
        if (sloped) slopedCeilingLines(*sloped, a, b, crossings[k].first, crossings[k + 1].first, local, out);  // lane nobori4
        else if (!modelled) {
          const double vc = local(gp_Pnt(a.X(), a.Y(), floor + r.ceilingHeight)).Y();
          // Lane hlast (例題H の 3 回目の比べ 申4): only under the floor of the storey above: where that floor is open (a
          // stairwell, a 吹抜け) there is no ceiling, the room goes up through it (the line ran across the stair's well).
          for (const auto& [t0, t1] : ceilingRuns(document, a, b, floor)) {
            draw::Item c;
            c.kind = draw::Item::Kind::Line;
            c.pen = draw::Pen::Visible;
            const double ua = crossings[k].first + (crossings[k + 1].first - crossings[k].first) * t0;
            const double ub = crossings[k].first + (crossings[k + 1].first - crossings[k].first) * t1;
            c.points = {gp_Pnt2d(ua, vc), gp_Pnt2d(ub, vc)};
            out.push_back(std::move(c));
          }
        }
      }
      // The ceiling's height drawn here, not as a dimension of the sheet (its value, stepping off a line through it, went
      // past the line's ends onto the eaves' words): a line from the floor to the ceiling with its ticks and 「CH=2,400」
      // written up along its left, at the first place across the room (a fifth in, then further) where no line of the
      // drawing runs through that strip; none clear: the first.
      const double u0 = crossings[k].first, u1 = crossings[k + 1].first;
      const double v0 = local(a).Y(), v1 = local(gp_Pnt(a.X(), a.Y(), floor + r.ceilingHeight)).Y();
      const std::string words = (r.ceilingSloped ? "平均CH=" : "CH=") + grouped(r.ceilingHeight);  // lane nobori4
      const double textH = valueHeight * sp, textW = 0.6 * valueHeight * static_cast<double>(words.size()) * sp;
      // How many of the drawing's lines and words lie in the strip the line and its words take at `u`.
      const auto crossedBox = [&](const double x0, const double x1, const double y0, const double y1) {
        int count = 0;
        // The dimensions the sheet draws (their lines and extension lines) as lines too.
        std::vector<draw::Item> lines;
        for (const draw::DimensionMark& d : dimensions) {
          const gp_Pnt2d da(d.a.XY() + d.offset.XY()), db(d.b.XY() + d.offset.XY());
          for (const auto& [p, q] : {std::pair{d.a, da}, std::pair{d.b, db}, std::pair{da, db}}) {
            draw::Item l;
            l.kind = draw::Item::Kind::Line;
            l.points = {p, q};
            lines.push_back(std::move(l));
          }
        }
        std::vector<const draw::Item*> all;
        for (const draw::Item& i : items) all.push_back(&i);
        for (const draw::Item& i : lines) all.push_back(&i);
        for (const draw::Item* each : all) {
          const draw::Item& i = *each;
          if (i.kind == draw::Item::Kind::Text && !i.points.empty()) {  // other words: their box, roughly
            std::size_t chars = 0;
            for (const unsigned char c : i.text) chars += (c & 0xC0) != 0x80;
            const double hw = 0.6 * i.height * static_cast<double>(chars) * sp / 2 + 0.5 * sp, hh = i.height * sp / 2 + 0.5 * sp;
            const gp_Pnt2d c = i.points.front();
            if (c.X() + hw >= x0 && c.X() - hw <= x1 && c.Y() + hh >= y0 && c.Y() - hh <= y1) ++count;
            continue;
          }
          if (i.kind != draw::Item::Kind::Line && i.kind != draw::Item::Kind::Polyline && i.kind != draw::Item::Kind::Fill) continue;
          if (i.pen == draw::Pen::Grid || i.pen == draw::Pen::Level) continue;  // they stop at words
          for (std::size_t n = 0; n + 1 < i.points.size() + (i.closed ? 1 : 0); ++n) {
            const gp_Pnt2d& p = i.points[n];
            const gp_Pnt2d& q = i.points[(n + 1) % i.points.size()];
            // The segment against the strip (clipped on x, then its y range there).
            const double lo = std::max(x0, std::min(p.X(), q.X())), hi = std::min(x1, std::max(p.X(), q.X()));
            if (lo > hi) continue;
            double ya, yb;
            if (std::abs(q.X() - p.X()) < 1e-9) ya = std::min(p.Y(), q.Y()), yb = std::max(p.Y(), q.Y());
            else {
              const double ta = (lo - p.X()) / (q.X() - p.X()), tb = (hi - p.X()) / (q.X() - p.X());
              ya = p.Y() + (q.Y() - p.Y()) * ta, yb = p.Y() + (q.Y() - p.Y()) * tb;
              if (ya > yb) std::swap(ya, yb);
            }
            if (yb >= y0 && ya <= y1) {
              count += i.pen == draw::Pen::Cut ? 2 : 1;  // lane marks1: a cut body stands in the way more than a line beyond (its grey fill was counted)
              break;
            }
          }
        }
        return count;
      };
      const auto blockers = [&](double u) { return crossedBox(u - 1.5 * sp - textH, u + 0.8 * sp, v0 + 0.5 * sp, v1 - 0.5 * sp); };
      // Across the room in steps of 3 mm on paper (from a fifth in), the first clear; none clear: the least crossed.
      std::optional<double> at;
      int fewest = 1 << 30;
      std::vector<double> tries;
      const double first = u0 + 0.2 * (u1 - u0);
      for (double u = first; u < u1 - 2.0 * sp; u += 3.0 * sp) tries.push_back(u);
      for (double u = first - 3.0 * sp; u > u0 + 2.5 * sp + textH; u -= 3.0 * sp) tries.push_back(u);
      for (const double u : tries) {
        const int n = blockers(u);
        if (n < fewest) fewest = n, at = u;
        if (n == 0) break;
      }
      const double u = at ? *at : u0 + std::clamp(0.2 * (u1 - u0), 4.0 * sp, 10.0 * sp);
      const auto segment = [&](double xa, double ya, double xb, double yb) {
        draw::Item l;
        l.kind = draw::Item::Kind::Line;
        l.pen = draw::Pen::Dimension;
        l.points = {gp_Pnt2d(xa, ya), gp_Pnt2d(xb, yb)};
        out.push_back(std::move(l));
      };
      segment(u, v0, u, v1);
      for (const double v : {v0, v1}) segment(u - 0.85 * sp, v - 0.85 * sp, u + 0.85 * sp, v + 0.85 * sp);  // the ticks
      // Lane layout: no band across the room clear of lines for the words: the line stays (it is the height). Lane
      // drawfix (handson-pre 17, 例題H の A-A 1 階左): its words written level inside the room as cut (from its floor to
      // its ceiling, across its plan), at the clear place nearest the line (2 mm across, 1 mm up and down); none clear:
      // the least crossed there. Before, they went by the sheet's rule for words with no place, near the line, and stood
      // beyond the outer wall, read as a height outside the building. (The sheet's search over the whole room as a room's
      // name, 1 mm by 0.5 mm, took the drawing set hours.)
      if (fewest > 0) {
        const double vLo = std::min(v0, v1), vHi = std::max(v0, v1);
        std::optional<gp_Pnt2d> spot;
        int least = 1 << 30;
        double nearest = 1e300;
        for (double x = u0 + textW / 2 + 1.0 * sp; x <= u1 - textW / 2 - 1.0 * sp + 1e-6; x += 2.0 * sp)
          for (double y = vLo + textH / 2 + 1.0 * sp; y <= vHi - textH / 2 - 1.0 * sp + 1e-6; y += 1.0 * sp) {
            const double d = std::hypot(x - u, y - (v0 + v1) / 2);
            const int n = crossedBox(x - textW / 2 - 0.3 * sp, x + textW / 2 + 0.3 * sp, y - textH / 2 - 0.3 * sp, y + textH / 2 + 0.3 * sp);
            if (n < least || (n == least && d < nearest)) least = n, nearest = d, spot = gp_Pnt2d(x, y);
          }
        if (!spot) spot = gp_Pnt2d((u0 + u1) / 2, (v0 + v1) / 2);  // a room narrower than its words: its middle
        // Placed on the sheet after the room's name (the name first: written here, it took the one clear band and the
        // name went to the margin's column), from this place, near it only; none clear there (the name took it): the
        // margin's column with a leader into the room (never loose beyond the outer wall).
        draw::View::BracingMark ch{*spot, words, valueHeight};
        ch.within = true;
        ch.nearOnly = true;
        ch.lo = gp_Pnt2d(u0, vLo);
        ch.hi = gp_Pnt2d(u1, vHi);
        marks.push_back(ch);
        continue;
      }
      draw::Item t;
      t.kind = draw::Item::Kind::Text;
      t.pen = draw::Pen::Dimension;
      t.text = words;
      t.height = valueHeight;
      t.angle = std::acos(-1.0) / 2;
      t.hAlign = 1;
      t.vAlign = 0;  // up along the line, on its left
      t.points = {gp_Pnt2d(u - 1.2 * sp, (v0 + v1) / 2)};
      out.push_back(std::move(t));
      (void)textW;
    }
  }
}

void addBalconyWords(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                     std::vector<draw::View::BracingMark>& marks) {
  if (spec.kind != draw::ViewKind::Plan || !storeyPlan(spec) || !spec.bracingFloor.empty() || spec.insulation ||
      spec.columnJoints)
    return;
  // The storey's floor: the highest floor level at or under the cut.
  const double cutZ = spec.frame.Location().Z();
  std::optional<double> storey;
  for (const FloorLevel& l : document.settings().levels)
    if (!isGroundLevelName(l.name) && l.elevation <= cutZ + 1.0 && (!storey || l.elevation > *storey)) storey = l.elevation;
  if (!storey) return;
  double next = 1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (!isGroundLevelName(l.name) && l.elevation > *storey + 1.0) next = std::min(next, l.elevation);
  const auto local = [&](const gp_Pnt& p) { const gp_Pnt l = p.Transformed(toLocal); return gp_Pnt2d(l.X(), l.Y()); };
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "balcony" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const auto kept = o.attributes.find("balcony");
    const nlohmann::json j = kept == o.attributes.end() ? nlohmann::json() : nlohmann::json::parse(kept->second, nullptr, false);
    if (!j.is_object()) continue;
    const double top = j.value("top", 0.0);
    // Its floor on this storey (a balcony's floor is near the storey's FL: a step down for the rain).
    if (top < *storey - 1000.0 || top >= next - 1000.0) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    const long long offset = std::llround(top - *storey);
    // The name the person gave; the app's own one ("Balcony 2", Modeler::createBalcony) said as バルコニー.
    const bool ownName = !o.name.empty() && o.name.rfind("Balcony", 0) != 0 && o.name.rfind("バルコニー", 0) != 0;  // lane wording
    std::string words = (ownName ? o.name : std::string("バルコニー")) + " FL" +
                        (offset == 0 ? std::string("±0") : (offset > 0 ? "+" : "-") + std::to_string(std::llabs(offset)));
    const std::string rail = j.value("rail", std::string("wall"));
    if (rail != "none") words += " 手すり H" + grouped(j.value("rail_height", 1100.0));
    // Lane persona3a (K-11): its waterproofing and drainage, as given.
    if (const std::string w = j.value("waterproof", std::string()); !w.empty()) words += " " + w;
    if (const std::string d = j.value("drain", std::string()); !d.empty()) words += " " + d;
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const double x : {x0, x1})
      for (const double y : {y0, y1}) {
        const gp_Pnt2d a = local(gp_Pnt(x, y, cutZ));
        u0 = std::min(u0, a.X()), v0 = std::min(v0, a.Y()), u1 = std::max(u1, a.X()), v1 = std::max(v1, a.Y());
      }
    draw::View::BracingMark m{gp_Pnt2d((u0 + u1) / 2, (v0 + v1) / 2), words, 2.5};
    m.beside = true;
    m.lo = gp_Pnt2d(u0, v0);
    m.hi = gp_Pnt2d(u1, v1);
    marks.push_back(m);
  }
}

}  // namespace sbr::doc
