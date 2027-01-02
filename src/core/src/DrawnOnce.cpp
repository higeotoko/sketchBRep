// Lane housefix1 (docs/lanes/housefix1.md): see DrawnOnce.h.
#include "sbr/doc/DrawnOnce.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Dir.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {

namespace {

constexpr double kSameBoard = 20.0;     // the layer's middle and the board's middle this near are one board (a floor's: half its
                                        // thickness at most: a フローリング 12 on a 合板 12 is another)
constexpr double kSameThickness = 0.6;  // and their thicknesses
constexpr double kJoined = 130.0;       // boards this near a floor's edge or each other leave no strip of the floor between

std::string attributeOf(const Object& o, const char* name) {
  const auto it = o.attributes.find(name);
  return it == o.attributes.end() ? std::string() : it->second;
}

struct Range {
  double lo = 0.0, hi = 0.0;
};
struct Box3 {
  Range x, y, z;
};

std::optional<Box3> boxOf(const TopoDS_Shape& shape) {
  const Bnd_Box b = geom::exactBounds(shape);
  if (b.IsVoid()) return std::nullopt;
  const gp_Pnt l = b.CornerMin(), h = b.CornerMax();
  return Box3{{l.X(), h.X()}, {l.Y(), h.Y()}, {l.Z(), h.Z()}};
}

bool overlaps(const Range& a, const Range& b, double by) { return std::min(a.hi, b.hi) - std::max(a.lo, b.lo) > by; }

// Upright over `outline` (its corners in plan, in order) from z0 to z1.
TopoDS_Shape uprightOver(const std::vector<gp_Pnt>& outline, double z0, double z1) {
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : outline) wire.Add(gp_Pnt(p.X(), p.Y(), z0));
  wire.Close();
  if (!wire.IsDone()) return TopoDS_Shape();
  BRepBuilderAPI_MakeFace face(wire.Wire());
  if (!face.IsDone()) return TopoDS_Shape();
  return BRepPrimAPI_MakePrism(face.Face(), gp_Vec(0, 0, z1 - z0)).Shape();
}

// `shape` without `tools`; the shape as it was where the kernel cannot (nothing is left out unasked).
TopoDS_Shape without(const TopoDS_Shape& shape, const std::vector<TopoDS_Shape>& tools) {
  TopTools_ListOfShape arguments, list;
  arguments.Append(shape);
  for (const TopoDS_Shape& t : tools)
    if (!t.IsNull()) list.Append(t);
  if (list.IsEmpty()) return shape;
  try {
    BRepAlgoAPI_Cut cut;
    cut.SetArguments(arguments);
    cut.SetTools(list);
    cut.SetNonDestructive(Standard_True);  // the model's shapes are shared with the window
    cut.Build();
    if (cut.IsDone() && !cut.Shape().IsNull()) return cut.Shape();
  } catch (const Standard_Failure&) {
  }
  return shape;
}

bool holdsSolid(const TopoDS_Shape& shape) { return !shape.IsNull() && TopExp_Explorer(shape, TopAbs_SOLID).More(); }

bool within(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.empty() ? 0 : poly.size() - 1; i < poly.size(); j = i++)
    if ((poly[i].Y() > y) != (poly[j].Y() > y) &&
        x < (poly[j].X() - poly[i].X()) * (y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
      in = !in;
  return in;
}

// The members of a timber floor (their roles as the frame gives them).
bool floorMember(const std::string& role) {
  static const std::set<std::string> kRoles = {"floor_girder", "joist", "floor_beam", "rim_beam", "sill"};
  return kRoles.count(role) > 0;
}

struct Part {
  const Object* object = nullptr;
  std::string role;
  Box3 box;
};

// The boards' plans (upright boxes) as few rectangles: strips of the cells they cover, joined.
std::vector<std::array<double, 4>> joinedPlans(const std::vector<Box3>& boards) {
  std::vector<double> xs, ys;
  for (const Box3& b : boards) {
    xs.insert(xs.end(), {b.x.lo - kJoined, b.x.hi + kJoined});
    ys.insert(ys.end(), {b.y.lo - kJoined, b.y.hi + kJoined});
  }
  const auto tidy = [](std::vector<double>& v) {
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end(), [](double a, double b) { return b - a < 0.01; }), v.end());
  };
  tidy(xs), tidy(ys);
  std::vector<std::array<double, 4>> out, open;
  for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
    const double y = (ys[j] + ys[j + 1]) / 2;
    std::vector<std::array<double, 4>> row;
    for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
      const double x = (xs[i] + xs[i + 1]) / 2;
      const bool covered = std::any_of(boards.begin(), boards.end(), [&](const Box3& b) {
        return x > b.x.lo - kJoined && x < b.x.hi + kJoined && y > b.y.lo - kJoined && y < b.y.hi + kJoined;
      });
      if (!covered) continue;
      if (!row.empty() && row.back()[2] == xs[i]) row.back()[2] = xs[i + 1];
      else row.push_back({xs[i], ys[j], xs[i + 1], ys[j + 1]});
    }
    std::vector<std::array<double, 4>> next;
    for (auto& r : row) {
      const auto same = std::find_if(open.begin(), open.end(), [&](const auto& o) { return o[0] == r[0] && o[2] == r[2]; });
      if (same != open.end()) r[1] = (*same)[1], open.erase(same);
      next.push_back(r);
    }
    out.insert(out.end(), open.begin(), open.end());
    open = std::move(next);
  }
  out.insert(out.end(), open.begin(), open.end());
  return out;
}

struct Bathroom {
  std::string name;
  std::vector<gp_Pnt> outline;
  double floor = 0.0;
  bool unit = false;  // a unit bath is placed (it stands on its own legs: no floor under it whatever the frame has)
};

double areaOf(const std::vector<gp_Pnt>& p) {
  double twice = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) twice += p[i].X() * p[(i + 1) % p.size()].Y() - p[(i + 1) % p.size()].X() * p[i].Y();
  return std::abs(twice) / 2;
}

// The bathrooms: a unit bath placed (its room, or in a room that is more than that its own place), and the rooms that are a bathroom alone by their
// name or use (as the frame's own reading of them, ConstructionFrame.cpp bathFloors).
std::vector<Bathroom> bathrooms(const Document& document) {
  std::vector<Bathroom> out;
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  std::set<ObjectId> taken;
  for (const FixtureInfo& f : fixturesIn(document)) {
    if (f.kind != "unit_bath" || !document.isVisible(f.id)) continue;
    const std::vector<gp_Pnt> own = f.outline();
    if (own.size() < 3) continue;
    Bathroom bath{"ユニットバス", own, f.position.Z(), true};
    for (const RoomInfo& r : rooms)
      if (r.closed && r.centre.size() >= 3 && std::abs(r.at.Z() - f.position.Z()) < 300 && within(r.centre, f.position.X(), f.position.Y())) {
        if (!r.name.empty()) bath.name = r.name;
        taken.insert(r.id);
        if (areaOf(r.centre) <= 1.6 * areaOf(own)) {
          bath.outline = r.centre;
          break;
        }
        // Its box, to the middle of the walls it stands along.
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const gp_Pnt& p : own) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
        double to[4] = {x0, y0, x1, y1};
        for (const gp_Pnt& c : r.centre) {
          if (c.X() < x0 && x0 - c.X() < 200.0) to[0] = std::min(to[0], c.X());
          if (c.Y() < y0 && y0 - c.Y() < 200.0) to[1] = std::min(to[1], c.Y());
          if (c.X() > x1 && c.X() - x1 < 200.0) to[2] = std::max(to[2], c.X());
          if (c.Y() > y1 && c.Y() - y1 < 200.0) to[3] = std::max(to[3], c.Y());
        }
        const double z = f.position.Z();
        bath.outline = {gp_Pnt(to[0], to[1], z), gp_Pnt(to[2], to[1], z), gp_Pnt(to[2], to[3], z), gp_Pnt(to[0], to[3], z)};
        break;
      }
    out.push_back(std::move(bath));
  }
  const auto says = [](const std::string& text, std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return text.find(w) != std::string::npos; });
  };
  for (const RoomInfo& r : rooms) {
    if (!r.closed || r.centre.size() < 3 || taken.count(r.id)) continue;
    const Object* marker = document.find(r.id);
    const std::string text = r.name + " " + (marker ? roomFinishOf(*marker).use : std::string());
    if (!says(text, {"浴室", "ユニットバス", "風呂", "バスルーム"}) || says(text, {"洗面", "脱衣", "洗濯"})) continue;
    out.push_back({r.name, r.centre, r.at.Z(), false});
  }
  return out;
}

DrawnOnce makeDrawnOnce(const Document& document) {
  DrawnOnce out;
  std::vector<Part> panels, boards, members;
  std::vector<const Object*> walls, floors;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull()) continue;
    const std::string kind = attributeOf(o, "kind");
    if (kind == "wall" && o.attributes.count("wall_layers")) walls.push_back(&o);
    else if (kind == "slab") floors.push_back(&o);
    else if ((kind == "wall_panel" || kind == "floor_sheathing" || floorMember(kind)) && !attributeOf(o, "frame_key").empty()) {
      const auto box = boxOf(document.worldShape(o));
      if (box) (kind == "wall_panel" ? panels : kind == "floor_sheathing" ? boards : members).push_back({&o, kind, *box});
    }
  }

  // --- the walls' 面材 -------------------------------------------------------
  std::map<ObjectId, std::vector<TopoDS_Shape>> covers;  // by panel: the walls' extents over it
  std::map<ObjectId, bool> whole;                        // covered by one wall from its foot to its head
  if (!panels.empty())
    for (const Object* w : walls) {
      const auto usage = Modeler::layerUsage(document, *w);
      const auto planes = Modeler::wallLayerPlanes(document, *w);
      const auto wallBox = boxOf(document.worldShape(*w));
      if (!usage || !usage->wall || planes.empty() || usage->layers.empty() || !wallBox) continue;
      std::vector<double> e{usage->offset};
      double total = 0.0;
      for (const auto& l : usage->layers) e.push_back(e.back() + (usage->towardsLeft ? l.thickness : -l.thickness)), total += l.thickness;
      const gp_Pnt p0 = planes.front().first;
      const gp_Vec m(planes.front().second);
      const gp_Vec along = m.Crossed(gp_Vec(0, 0, 1));
      const double e1 = e[1];
      // The wall's extent along itself: of its box (its corners' greatest and least).
      const auto spanOf = [&](const Box3& b, const gp_Vec& d) {
        Range r{1e300, -1e300};
        for (const double x : {b.x.lo, b.x.hi})
          for (const double y : {b.y.lo, b.y.hi}) {
            const double v = (x - p0.X()) * d.X() + (y - p0.Y()) * d.Y();
            r.lo = std::min(r.lo, v), r.hi = std::max(r.hi, v);
          }
        return r;
      };
      const auto line = Modeler::wallReferenceLine(document, *w);
      Range wallAlong = spanOf(*wallBox, along);
      if (line) {
        const double a = gp_Vec(p0, line->first).Dot(along), b = gp_Vec(p0, line->second).Dot(along);
        wallAlong = {std::min(a, b), std::max(a, b)};
      }
      const double reach = total + 1.0;  // round the corner: the next wall's thickness
      for (const Part& p : panels) {
        if (!overlaps(p.box.z, wallBox->z, 1.0)) continue;
        const Range across = spanOf(p.box, m), run = spanOf(p.box, along);
        const double thick = across.hi - across.lo, middle = (across.lo + across.hi) / 2 + e1;
        if (!overlaps(run, wallAlong, 1.0)) continue;
        bool layer = false;
        for (std::size_t k = 0; k < usage->layers.size() && !layer; ++k)
          layer = std::abs(usage->layers[k].thickness - thick) <= kSameThickness && std::abs((e[k] + e[k + 1]) / 2 - middle) <= kSameBoard;
        if (!layer) continue;
        const double z0 = wallBox->z.lo - (std::abs(p.box.z.lo - wallBox->z.lo) < 5.0 ? 10.0 : 0.0),
                     z1 = wallBox->z.hi + (std::abs(p.box.z.hi - wallBox->z.hi) < 5.0 ? 10.0 : 0.0);
        const auto corner = [&](double a, double c) { return p0.Translated(along * a + m * c); };
        out.boards[p.object->id].hosts.push_back(w->id);
        covers[p.object->id].push_back(uprightOver({corner(wallAlong.lo - reach, across.lo - 1.0), corner(wallAlong.hi + reach, across.lo - 1.0),
                                                    corner(wallAlong.hi + reach, across.hi + 1.0), corner(wallAlong.lo - reach, across.hi + 1.0)},
                                                   z0, z1));
        if (run.lo >= wallAlong.lo - reach && run.hi <= wallAlong.hi + reach && p.box.z.lo >= z0 && p.box.z.hi <= z1) whole[p.object->id] = true;
      }
    }
  for (const Part& p : panels) {
    const auto it = covers.find(p.object->id);
    if (it == covers.end() || whole[p.object->id]) continue;
    const TopoDS_Shape rest = without(document.worldShape(*p.object), it->second);
    if (holdsSolid(rest)) out.boards[p.object->id].rest = rest;
  }

  // --- the floors ------------------------------------------------------------
  const std::vector<Bathroom> baths = floors.empty() || (boards.empty() && members.empty()) ? std::vector<Bathroom>() : bathrooms(document);
  for (const Object* f : floors) {
    const TopoDS_Shape shape = document.worldShape(*f);
    const auto box = boxOf(shape);
    if (!box) continue;
    DrawnFloor floor;
    floor.open = floor.drawn = shape;
    floor.underside = box->z.lo;
    const auto over = [&](const Box3& b) { return overlaps(b.x, box->x, 1.0) && overlaps(b.y, box->y, 1.0); };
    std::vector<const Part*> mine;  // the frame's boards in it or right under it
    for (const Part& b : boards)
      if (over(b.box) && b.box.z.hi >= box->z.lo - 5.0 && b.box.z.lo <= box->z.hi + 1.0) mine.push_back(&b);
    for (const Part* b : mine) floor.underside = std::min(floor.underside, b->box.z.lo);
    std::vector<const Part*> under;  // the 大引・根太・床梁 close under the boards (a 土台 alone carries no floor)
    for (const Part& p : members)
      if (p.role != "sill" && over(p.box) && p.box.z.hi <= box->z.hi + 1.0 && p.box.z.hi >= floor.underside - 150.0) under.push_back(&p);
    floor.onMembers = !under.empty();
    floor.membersTop = floor.underside;
    for (const Part* p : under)  // the 根太 right under the boards: the 大引 begin under them
      if (p->role == "joist" && p->box.z.hi >= floor.underside - 5.0 && p->box.z.lo < floor.underside) floor.membersTop = std::min(floor.membersTop, p->box.z.lo);
    // Where the frame has no floor under a bathroom.
    std::vector<TopoDS_Shape> holes;
    if (floor.onMembers || !mine.empty())
      for (const Bathroom& bath : baths) {
        if (std::abs(bath.floor - box->z.hi) > 300.0) continue;
        const std::vector<gp_Pnt>& outline = bath.outline;
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const gp_Pnt& p : outline) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
        if (!overlaps({x0, x1}, box->x, 1.0) || !overlaps({y0, y1}, box->y, 1.0)) continue;
        // Floor framing in it: a board or a member (not the 土台 round it), by the part of it well inside.
        const auto stands = [&](const Part* p) {
          const Range x{std::max(p->box.x.lo, x0 + kJoined), std::min(p->box.x.hi, x1 - kJoined)}, y{std::max(p->box.y.lo, y0 + kJoined), std::min(p->box.y.hi, y1 - kJoined)};
          if (x.hi - x.lo < 1.0 || y.hi - y.lo < 1.0) return false;
          for (const double s : {0.1, 0.5, 0.9})
            for (const double t : {0.1, 0.5, 0.9})
              if (within(outline, x.lo + (x.hi - x.lo) * s, y.lo + (y.hi - y.lo) * t)) return true;
          return false;
        };
        const bool framed = std::any_of(mine.begin(), mine.end(), stands) || std::any_of(under.begin(), under.end(), stands);
        if (framed && !bath.unit) continue;  // a bathroom built with a floor
        holes.push_back(uprightOver(outline, box->z.lo - 10.0, box->z.hi + 10.0));
        floor.baths.push_back(bath.name);
        floor.bathAreas.push_back(outline);
        floor.bathFramed.push_back(framed);
      }
    if (!holes.empty()) floor.open = floor.drawn = without(shape, holes);
    // The boards inside its thickness.
    std::vector<const Part*> inside;
    for (const Part* b : mine)
      if (overlaps(b->box.z, box->z, 1.0)) inside.push_back(b);
    if (!inside.empty()) {
      const std::vector<double> depths = Modeler::typeLayerDepths(document, *f);
      const auto usage = depths.empty() ? std::nullopt : Modeler::layerUsage(document, *f);
      if (usage) {
        for (const Part* b : inside) {
          double top = box->z.hi;
          for (const auto& l : usage->layers) {
            if (std::abs(l.thickness - (b->box.z.hi - b->box.z.lo)) <= kSameThickness &&
                std::abs(top - l.thickness / 2 - (b->box.z.lo + b->box.z.hi) / 2) <= std::min(kSameBoard, l.thickness / 2)) {
              out.boards[b->object->id].hosts.push_back(f->id);
              break;
            }
            top -= l.thickness;
          }
        }
      } else {
        // The floor is thicker than the boards: over them it is the finish. No thicker: it is the board, drawn once as the floor.
        std::map<long long, std::vector<Box3>> heights;
        for (const Part* b : inside) {
          if (box->z.hi - b->box.z.hi < 2.0) out.boards[b->object->id].hosts.push_back(f->id);
          else heights[std::llround(b->box.z.hi * 10.0)].push_back(b->box);
        }
        std::vector<TopoDS_Shape> tools;
        for (const auto& [top, group] : heights)
          for (const auto& r : joinedPlans(group))
            tools.push_back(uprightOver({gp_Pnt(r[0], r[1], 0), gp_Pnt(r[2], r[1], 0), gp_Pnt(r[2], r[3], 0), gp_Pnt(r[0], r[3], 0)},
                                        box->z.lo - 10.0, group.front().z.hi));
        if (!tools.empty()) {
          const TopoDS_Shape finish = without(floor.open, tools);
          if (holdsSolid(finish)) floor.drawn = finish;
        }
      }
    }
    out.floors.emplace(f->id, std::move(floor));
  }
  return out;
}

}  // namespace

DrawnOnce drawnOnce(const Document& document) {
  return document.kept<DrawnOnce>("drawn_once", [&document] { return makeDrawnOnce(document); });
}

std::string bathFloorWords(const Document& document, bool drawnOnFoundation) {
  std::optional<double> first;
  for (const FloorLevel& l : document.settings().levels)
    if (floorLevelStorey(l.name) == 1 && (!first || l.elevation < *first)) first = l.elevation;
  if (!first) return {};
  const auto baths = bathrooms(document);
  if (std::none_of(baths.begin(), baths.end(), [&](const Bathroom& b) { return std::abs(b.floor - *first) < 1000.0; })) return {};
  const auto outline = projectOutline(document);
  const auto it = outline.find("bath_floor");
  const std::string chosen = it == outline.end() ? std::string() : it->second;
  if (chosen == "unit_on_foundation") return "浴室の下：ユニットバスを基礎の上に据える（床は組まない）";
  if (chosen == "floor_framed")
    return std::string("浴室の下：床（大引・根太・床板）を組む") + (drawnOnFoundation ? "。要確認：図はユニットバスを基礎の上に据えた形" : "");
  return "要確認：浴室の下は未決定（ユニットバスを基礎の上に据えるか、床を組むか）";
}

std::map<std::string, double> usualSpacing(const Document& document) {
  return document.kept<std::map<std::string, double>>("usual_spacing", [&document] {
    static const std::map<std::string, std::set<std::string>> kNext = {{"stud", {"stud", "column", "through_column"}},
                                                                      {"floor_girder", {"floor_girder", "sill"}}};
    std::vector<Part> parts;
    for (const Object& o : document.objects()) {
      const std::string role = attributeOf(o, "kind");
      if (o.shape.IsNull() || attributeOf(o, "frame_key").empty()) continue;
      if (role != "sill" && role != "floor_girder" && role != "stud" && role != "column" && role != "through_column") continue;
      if (const auto box = boxOf(document.worldShape(o))) parts.push_back({&o, role, *box});
    }
    const auto length = [](const Range& r) { return r.hi - r.lo; };
    std::map<std::string, std::map<long long, int>> counts;
    for (const Part& p : parts) {
      const auto next = kNext.find(p.role);
      if (next == kNext.end()) continue;
      const bool alongX = length(p.box.x) < length(p.box.y);  // they stand side by side across their narrow side
      const auto along = [&](const Part& q) { return alongX ? q.box.x : q.box.y; };
      const auto across = [&](const Part& q) { return alongX ? q.box.y : q.box.x; };
      double before = 1e300, after = 1e300;
      for (const Part& q : parts) {
        if (&q == &p || !next->second.count(q.role)) continue;
        if (p.role == "floor_girder" && length(along(q)) >= length(across(q))) continue;
        const Range a = across(p), b = across(q);
        if (!overlaps(a, b, 0.5 * std::min(length(a), length(b))) || !overlaps(p.box.z, q.box.z, 0.5 * std::min(length(p.box.z), length(q.box.z)))) continue;
        const double by = (along(q).lo + along(q).hi - along(p).lo - along(p).hi) / 2;
        if (by > 1.0) after = std::min(after, by);
        else if (by < -1.0) before = std::min(before, -by);
      }
      for (const double by : {before, after})
        if (by < 1e200) ++counts[p.role][std::llround(by)];
    }
    std::map<std::string, double> out;
    for (const auto& [role, n] : counts)
      out[role] = static_cast<double>(
          std::max_element(n.begin(), n.end(), [](const auto& l, const auto& r) { return l.second < r.second; })->first);
    return out;
  });
}

std::vector<std::array<double, 2>> membersInBand(const Document& document, const gp_Trsf& toLocal, double bottom, double top) {
  std::vector<std::array<double, 2>> found, out;
  const gp_Pln plane = gp_Pln(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1)).Transformed(toLocal.Inverted());
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !floorMember(attributeOf(o, "kind")) || attributeOf(o, "frame_key").empty()) continue;
    const TopoDS_Shape world = document.worldShape(o);
    const auto box = boxOf(world);
    if (!box || std::min(box->z.hi, top) - std::max(box->z.lo, bottom) < (top - bottom) / 2) continue;
    Bnd_Box local;
    BRepBndLib::Add(world.Moved(TopLoc_Location(toLocal)), local);
    if (local.IsVoid() || local.CornerMin().Z() > -1e-3 || local.CornerMax().Z() < 1e-3) continue;
    try {
      BRepAlgoAPI_Section cut(world, plane, Standard_False);
      cut.SetNonDestructive(Standard_True);
      cut.Build();
      if (!cut.IsDone() || cut.Shape().IsNull()) continue;
      Bnd_Box lines;
      BRepBndLib::Add(cut.Shape().Moved(TopLoc_Location(toLocal)), lines);
      if (lines.IsVoid()) continue;
      lines.SetGap(0.0);
      found.push_back({lines.CornerMin().X(), lines.CornerMax().X()});
    } catch (const Standard_Failure&) {
    }
  }
  std::sort(found.begin(), found.end());
  for (const auto& f : found) {
    if (!out.empty() && f[0] <= out.back()[1] + 1.0) out.back()[1] = std::max(out.back()[1], f[1]);
    else out.push_back(f);
  }
  return out;
}

}  // namespace sbr::doc
