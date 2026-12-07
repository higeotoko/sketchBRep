// Lane hdraw (例題H の最後の比べ #3): the rooms on the sections, their names and ceiling heights (SectionRooms.h).
#include "sbr/doc/SectionRooms.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

namespace {
std::string grouped(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", v);
  std::string d = b;
  for (int i = static_cast<int>(d.size()) - 3; i > 0 && d[static_cast<std::size_t>(i) - 1] != '-'; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
}  // namespace

void addSectionRooms(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                     std::vector<draw::View::BracingMark>& marks, std::vector<draw::DimensionMark>& dimensions) {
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
      marks.push_back({gp_Pnt2d(lm.X(), lm.Y()), r.name, 2.5});
      if (!ceiling) continue;
      // The dimension a little inside its left wall, from the floor to the ceiling (熊本 0-7: CH=2,400 along it).
      const gp_Pnt lf = local(a), lc = local(gp_Pnt(a.X(), a.Y(), floor + r.ceilingHeight));
      const double inward = 4.0 * sp;
      dimensions.push_back({gp_Pnt2d(lf.X() + inward, lf.Y()), gp_Pnt2d(lc.X() + inward, lc.Y()), gp_Vec2d(0, 0),
                            "CH=" + grouped(r.ceilingHeight)});
    }
  }
}

}  // namespace sbr::doc
