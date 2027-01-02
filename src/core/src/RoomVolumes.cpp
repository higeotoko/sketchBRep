// Lane housefix2 (docs/lanes/housefix2.md): the air of a room with a 吹抜け over it. The void is a room of the storey above (its
// marker on that storey, no floor), so 床面積×天井高 of the room below left its air out of the ventilation's sums. What stands
// over the room's own ceiling within the void's outline is added: 令第21条第2項, a room with ceilings of different heights is
// read by its average height, that is the volume under them over the floor.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/CeilingHeight.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using Outline = std::vector<gp_Pnt>;

// The area (mm2) common to all the outlines (simple polygons in plan): the plane cut into strips at every corner and
// crossing, where each outline's width is linear in y, so the middle of a strip gives its area exactly.
double commonArea(const std::vector<const Outline*>& outlines) {
  struct Edge {
    double x0, y0, x1, y1;
    std::size_t of;
    double at(double y) const { return x0 + (x1 - x0) * (y - y0) / (y1 - y0); }
  };
  std::vector<Edge> edges;
  std::vector<double> ys;
  for (std::size_t k = 0; k < outlines.size(); ++k) {
    const Outline& o = *outlines[k];
    if (o.size() < 3) return 0.0;
    for (std::size_t i = 0; i < o.size(); ++i) {
      const gp_Pnt &a = o[i], &b = o[(i + 1) % o.size()];
      ys.push_back(a.Y());
      if (std::abs(a.Y() - b.Y()) < 1e-9) continue;
      edges.push_back(a.Y() < b.Y() ? Edge{a.X(), a.Y(), b.X(), b.Y(), k} : Edge{b.X(), b.Y(), a.X(), a.Y(), k});
    }
  }
  for (std::size_t i = 0; i < edges.size(); ++i)
    for (std::size_t j = i + 1; j < edges.size(); ++j) {
      const Edge &a = edges[i], &b = edges[j];
      const double lo = std::max(a.y0, b.y0), hi = std::min(a.y1, b.y1);
      if (a.of == b.of || hi - lo < 1e-9) continue;
      const double d0 = a.at(lo) - b.at(lo), d1 = a.at(hi) - b.at(hi);
      if ((d0 > 0) != (d1 > 0) && std::abs(d0 - d1) > 1e-12) ys.push_back(lo + (hi - lo) * d0 / (d0 - d1));
    }
  std::sort(ys.begin(), ys.end());
  double area = 0;
  for (std::size_t s = 0; s + 1 < ys.size(); ++s) {
    const double height = ys[s + 1] - ys[s], y = (ys[s] + ys[s + 1]) / 2;
    if (height < 1e-9) continue;
    std::vector<std::pair<double, std::size_t>> crossings;
    for (const Edge& e : edges)
      if (e.y0 < y && y < e.y1) crossings.push_back({e.at(y), e.of});
    std::sort(crossings.begin(), crossings.end());
    std::vector<bool> inside(outlines.size(), false);
    for (std::size_t c = 0; c < crossings.size(); ++c) {
      inside[crossings[c].second] = !inside[crossings[c].second];
      if (c + 1 < crossings.size() && std::all_of(inside.begin(), inside.end(), [](bool in) { return in; }))
        area += (crossings[c + 1].first - crossings[c].first) * height;
    }
  }
  return area;
}
}  // namespace

double roomAirVolume(const RoomRow& room) {
  if (room.ceilingHeight <= 0 || room.centreArea <= 0) return 0.0;
  double volume = room.centreArea / 1e6 * room.ceilingHeight / 1000.0;
  for (const RoomVoid& v : room.voids) volume += v.volume();
  return volume;
}

std::string openVoidOf(const RoomRow& room) {
  for (const RoomVoid& v : room.voids)
    if (!v.known) return v.name;
  return {};
}

std::string roomVoidWords(const RoomRow& room) {
  std::string out;
  for (const RoomVoid& v : room.voids) {
    char text[96];
    if (v.known) std::snprintf(text, sizeof text, "%.2f m²×高さ %.2f m＝%.2f m³", v.areaM2, v.heightM, v.volume());
    else std::snprintf(text, sizeof text, "天井高が未入力");
    out += (out.empty() ? "" : "、") + v.name + " " + text;
  }
  return out;
}

void addRoomVoids(const std::vector<RoomInfo>& rooms, const std::vector<RoomRow*>& rows) {
  if (rooms.size() != rows.size()) return;
  constexpr double kSameFloor = 300.0;  // markers this near in height are on one storey
  constexpr double kShare = 1e4;        // mm2: less in common is two outlines side by side
  const auto isVoid = [&](std::size_t i) { return isVoidRoom(rows[i]->name, rows[i]->use); };
  const auto reads = [&](std::size_t i) { return rows[i]->counted && rooms[i].centre.size() >= 3; };
  for (std::size_t v = 0; v < rooms.size(); ++v) {
    if (!isVoid(v) || !reads(v)) continue;
    const double top = ceilingUndersideZ(rooms[v].at.Z(), rows[v]->floorOffset, rows[v]->ceilingHeight);
    // Down from the void: the storey under it; through a void there, the storey under that.
    const auto down = [&](const auto& self, std::vector<const Outline*> through, double from, double bottom, double above) -> void {
      double storey = -1e300;
      for (std::size_t r = 0; r < rooms.size(); ++r)
        if (rooms[r].at.Z() < from - kSameFloor && reads(r)) storey = std::max(storey, rooms[r].at.Z());
      if (storey < -1e299) return;
      for (std::size_t r = 0; r < rooms.size(); ++r) {
        if (!reads(r) || std::abs(rooms[r].at.Z() - storey) > kSameFloor) continue;
        auto with = through;
        with.push_back(&rooms[r].centre);
        const double shared = commonArea(with);
        if (shared < kShare) continue;
        const double ceiling = ceilingUndersideZ(rooms[r].at.Z(), rows[r]->floorOffset, rows[r]->ceilingHeight);
        if (isVoid(r)) {
          // The void below holds its own air up to its ceiling (or to this one's floor when it has none given).
          self(self, std::move(with), rooms[r].at.Z(), std::max(bottom, rows[r]->ceilingHeight > 0 ? ceiling : above), above);
          continue;
        }
        RoomVoid add;
        add.name = rows[v]->name + (rows[v]->level.empty() ? "" : "（" + rows[v]->level + "）");
        add.known = rows[v]->ceilingHeight > 0;
        add.areaM2 = shared / 1e6;
        const double base = std::max(bottom, rows[r]->ceilingHeight > 0 ? ceiling : rooms[v].at.Z());
        add.heightM = add.known ? (top - base) / 1000.0 : 0.0;
        rows[v]->voidOver.push_back(rooms[r].id);
        // A ceiling given up to the void's own (the person read the room to the top): the air is in it already.
        if (add.known && add.heightM <= 0) continue;
        if (add.known && rooms[v].innerKnown && rooms[v].centreArea > 0)
          add.wallM2 = rooms[v].innerPerimeter / 1000.0 * add.heightM * std::min(1.0, shared / rooms[v].centreArea);
        rows[r]->voids.push_back(std::move(add));
      }
    };
    down(down, {&rooms[v].centre}, rooms[v].at.Z(), -1e300, rooms[v].at.Z());
    // Lane blankwalk6: its air and its windows are the room's below: no 居室 of its own. Not told, it held up the rows of 採光・換気・
    // 避難 with 「居室の区分 未入力」. One over no room stays to be told.
    if (!rows[v]->voidOver.empty() && rows[v]->daylightKind.empty()) rows[v]->daylightKind = "none";
  }
}
}  // namespace sbr::doc
