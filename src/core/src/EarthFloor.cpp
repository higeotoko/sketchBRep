// Lane doma (docs/428 P0', docs/lanes/doma.md): an earth floor (土間) as a shape. See sbr/doc/EarthFloor.h.
#include "sbr/doc/EarthFloor.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "EarthFloorParts.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/Interference.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace floorparts {  // lane refbuild3: LoweredFloor.cpp uses them too (EarthFloorParts.h)
using json = nlohmann::json;
constexpr const char* kShape = "earth_floor_shape";
constexpr const char* kStepKind = "entrance_step";
constexpr const char* kStepRoom = "earth_floor_room";
constexpr double kOn = 1.5;  // mm: a point this near a line is on it

std::string attribute(const Document& d, const Object& o, const std::string& key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = instance ? d.findDefinition(instance->definitionId) : nullptr;
  if (def && def->objects.size() == 1) {
    const auto it = def->objects[0].attributes.find(key);
    if (it != def->objects[0].attributes.end()) return it->second;
  }
  return {};
}
bool isRoom(const Object& o) {
  const auto it = o.attributes.find("kind");
  return it != o.attributes.end() && it->second == "room" && std::holds_alternative<TextNote>(o.recipe.base);
}
double area2(const std::vector<gp_Pnt>& p) {
  double a = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt& s = p[i];
    const gp_Pnt& e = p[(i + 1) % p.size()];
    a += s.X() * e.Y() - e.X() * s.Y();
  }
  return a;
}
bool inside(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const gp_Pnt& a = poly[i];
    const gp_Pnt& b = poly[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
double toSegment(double x, double y, const gp_Pnt& a, const gp_Pnt& b) {
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), len2 = dx * dx + dy * dy;
  double t = len2 > 0 ? ((x - a.X()) * dx + (y - a.Y()) * dy) / len2 : 0;
  t = std::clamp(t, 0.0, 1.0);
  return std::hypot(x - (a.X() + t * dx), y - (a.Y() + t * dy));
}
double toOutline(const std::vector<gp_Pnt>& poly, double x, double y) {
  double best = 1e300;
  for (std::size_t i = 0; i < poly.size(); ++i) best = std::min(best, toSegment(x, y, poly[i], poly[(i + 1) % poly.size()]));
  return best;
}
bool within(const std::vector<gp_Pnt>& poly, double x, double y) { return toOutline(poly, x, y) < kOn || inside(poly, x, y); }
json points(const std::vector<gp_Pnt>& outline) {
  json out = json::array();
  for (const gp_Pnt& p : outline) out.push_back({std::round(p.X() * 1000) / 1000, std::round(p.Y() * 1000) / 1000});
  return out;
}
std::string mm(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", std::abs(v));
  return buf;
}
std::string flText(double offset) {
  return std::abs(offset) < 0.5 ? std::string("FL±0") : std::string("FL") + (offset > 0 ? "+" : "−") + mm(offset);
}

// --- the frames ---------------------------------------------------------------------------------------------------
std::vector<FrameGrid> frameGrids(const Modeler& m) {
  std::vector<FrameGrid> out;
  const Document& d = m.document();
  for (const Object& o : d.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    const json manifest = json::parse(group->constructionFrame, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("grid") || !manifest.at("grid").is_string() || !manifest.contains("inputs")) continue;
    const std::string gridId = manifest.at("grid").get<std::string>();
    const Object* grid = d.find(gridId);
    const GridSpec* spec = m.gridSpec(gridId);
    if (!grid || !spec) continue;
    FrameGrid f;
    f.frame = o.id;
    f.name = o.name;
    f.inputs = manifest.at("inputs");
    f.toGrid = d.worldTransform(*grid).Inverted();
    for (const GridAxis& a : spec->x) f.xs.push_back(a.offset);
    for (const GridAxis& a : spec->y) f.ys.push_back(a.offset);
    if (f.xs.size() >= 2 && f.ys.size() >= 2) out.push_back(std::move(f));
  }
  return out;
}
// The outline as grid rectangles: "" and the rectangles; "outside" (not under this frame); "off_grid".
std::string gridRectangles(const FrameGrid& f, const std::vector<gp_Pnt>& outline, std::vector<std::array<int, 4>>& rects) {
  std::vector<gp_Pnt> local;
  for (const gp_Pnt& p : outline) {
    gp_Pnt q = gp_Pnt(p.X(), p.Y(), 0).Transformed(f.toGrid);
    local.emplace_back(q.X(), q.Y(), 0);
  }
  const double x0 = f.xs.front(), x1 = f.xs.back(), y0 = f.ys.front(), y1 = f.ys.back();
  bool anyIn = false, allIn = true;
  for (const gp_Pnt& p : local) {
    const bool in = p.X() > x0 - kOn && p.X() < x1 + kOn && p.Y() > y0 - kOn && p.Y() < y1 + kOn;
    anyIn |= in;
    allIn &= in;
  }
  if (!anyIn) return "outside";
  if (!allIn) return "off_grid";
  const auto index = [](const std::vector<double>& lines, double v) {
    for (std::size_t i = 0; i < lines.size(); ++i)
      if (std::abs(lines[i] - v) < kOn) return static_cast<int>(i);
    return -1;
  };
  for (std::size_t i = 0; i < local.size(); ++i) {
    const gp_Pnt& a = local[i];
    const gp_Pnt& b = local[(i + 1) % local.size()];
    if (index(f.xs, a.X()) < 0 || index(f.ys, a.Y()) < 0) return "off_grid";
    if (std::abs(a.X() - b.X()) > kOn && std::abs(a.Y() - b.Y()) > kOn) return "off_grid";  // a slanted side
  }
  const int nx = static_cast<int>(f.xs.size()) - 1, ny = static_cast<int>(f.ys.size()) - 1;
  std::vector<std::vector<bool>> cell(nx, std::vector<bool>(ny, false));
  double cells = 0;
  for (int i = 0; i < nx; ++i)
    for (int j = 0; j < ny; ++j)
      if (inside(local, (f.xs[i] + f.xs[i + 1]) / 2, (f.ys[j] + f.ys[j + 1]) / 2)) {
        cell[i][j] = true;
        cells += (f.xs[i + 1] - f.xs[i]) * (f.ys[j + 1] - f.ys[j]);
      }
  if (std::abs(cells - std::abs(area2(local)) / 2) > 1.0) return "off_grid";
  // Rows of cells joined into rectangles: a run of a row goes on up while the rows above have the same run.
  std::vector<std::vector<bool>> used(nx, std::vector<bool>(ny, false));
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i) {
      if (!cell[i][j] || used[i][j]) continue;
      int i1 = i;
      while (i1 < nx && cell[i1][j] && !used[i1][j]) ++i1;
      int j1 = j + 1;
      for (; j1 < ny; ++j1) {
        bool same = true;
        for (int k = i; k < i1 && same; ++k) same = cell[k][j1] && !used[k][j1];
        if (!same) break;
      }
      for (int a = i; a < i1; ++a)
        for (int b = j; b < j1; ++b) used[a][b] = true;
      rects.push_back({i, i1, j, j1});
    }
  return rects.empty() ? "off_grid" : "";
}
// The frame's earth floors without this room's, then with `rects` (when given).
json frameEarthFloors(const FrameGrid& f, const ObjectId& room, const std::vector<std::array<int, 4>>* rects) {
  json out = json::array();
  for (const auto& e : f.inputs.value("earth_floors", json::array()))
    if (!(e.is_object() && e.value("room", std::string()) == room)) out.push_back(e);
  if (rects)
    for (const auto& r : *rects) out.push_back({{"x", {r[0], r[1]}}, {"y", {r[2], r[3]}}, {"room", room}});
  return out;
}

// --- the foundations ----------------------------------------------------------------------------------------------
json foundationEarthFloors(const json& inputs, const ObjectId& room, const EarthFloorShape* shape) {
  json out = json::array();
  for (const auto& e : inputs.value("earth_floors", json::array()))
    if (!(e.is_object() && e.value("room", std::string()) == room)) out.push_back(e);
  if (shape)
    out.push_back({{"room", room}, {"outline", points(shape->outline)}, {"top_z", shape->top()}, {"thickness", shape->thickness},
                   {"fill", shape->fill}});
  return out;
}
json foundationInputs(const Document& d, const ObjectId& plan) {
  const Object* root = d.find(plan);
  if (!root) return json::object();
  const auto stored = root->attributes.find("foundation_plan");
  if (stored == root->attributes.end()) return json::object();
  const json manifest = json::parse(stored->second, nullptr, false);
  return manifest.is_object() && manifest.contains("inputs") ? manifest.at("inputs") : json::object();
}
double foundationTop(const Document& d, const ObjectId& plan) {
  const Object* root = d.find(plan);
  const json manifest = root ? json::parse(root->attributes.count("foundation_plan") ? root->attributes.at("foundation_plan") : std::string("{}"), nullptr, false)
                             : json();
  return manifest.is_object() && manifest.contains("top_z") && manifest.at("top_z").is_number() ? manifest.at("top_z").get<double>() : 1e300;
}

// --- the steps ----------------------------------------------------------------------------------------------------
std::vector<ObjectId> stepsOf(const Document& d, const ObjectId& room) {
  std::vector<ObjectId> out;
  for (const Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind"), of = o.attributes.find(kStepRoom);
    if (kind != o.attributes.end() && kind->second == kStepKind && of != o.attributes.end() && of->second == room) out.push_back(o.id);
  }
  return out;
}
// The sill under a point: its top and its width across, when one of a frame lies there under the floor.
bool sillUnder(const Document& d, double x, double y, double floorZ, double& top, double& width) {
  bool found = false;
  for (const Object& o : d.objects()) {
    if (o.isContainer() || attribute(d, o, "kind") != "sill" || attribute(d, o, "display_only") == "true") continue;
    const Bnd_Box box = d.worldBounds(o);
    if (box.IsVoid()) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    if (x < lo.X() - 1 || x > hi.X() + 1 || y < lo.Y() - 1 || y > hi.Y() + 1) continue;
    if (hi.Z() > floorZ + 1 || hi.Z() < floorZ - 400) continue;
    if (!found || hi.Z() > top) {
      top = hi.Z();
      width = std::min(hi.X() - lo.X(), hi.Y() - lo.Y());
    }
    found = true;
  }
  return found;
}
std::vector<StepRun> stepRuns(const Document& d, const RoomInfo& room, const EarthFloorShape& shape) {
  std::vector<StepRun> out;
  const std::vector<gp_Pnt>& o = shape.outline;
  const auto enclosed = Modeler::enclosedOutlines(d, room.at.Z());
  const double side = area2(o) >= 0 ? 1.0 : -1.0;  // counter-clockwise: the outside is on the right
  for (std::size_t i = 0; i < o.size(); ++i) {
    const gp_Pnt& a = o[i];
    const gp_Pnt& b = o[(i + 1) % o.size()];
    const double len = std::hypot(b.X() - a.X(), b.Y() - a.Y());
    if (len < 10.0) continue;
    const double mx = (a.X() + b.X()) / 2, my = (a.Y() + b.Y()) / 2;
    const double nx = side * (b.Y() - a.Y()) / len, ny = -side * (b.X() - a.X()) / len;  // outward
    if (toOutline(room.centre, mx, my) > kOn) {  // a side inside the room: the raised floor of the same room beyond it
      out.push_back({gp_Pnt(a.X(), a.Y(), 0), gp_Pnt(b.X(), b.Y(), 0), 0.0, "室の中の辺"});
      continue;
    }
    // A side on the room's walls: a step across each door of an inner wall there (the other side is a room too).
    bool inner = false;
    for (const auto& region : enclosed) inner |= inside(region, mx + nx * 300.0, my + ny * 300.0);
    if (!inner) continue;
    for (const ObjectId& wallId : room.walls) {
      const Object* wall = d.find(wallId);
      if (!wall) continue;
      const auto line = Modeler::wallReferenceLine(d, *wall);
      if (!line) continue;
      // the wall runs along this side
      if (toSegment(line->first.X(), line->first.Y(), a, b) > 300.0 && toSegment(line->second.X(), line->second.Y(), a, b) > 300.0 &&
          toSegment(mx, my, line->first, line->second) > 300.0)
        continue;
      const double wx = line->second.X() - line->first.X(), wy = line->second.Y() - line->first.Y(), wl = std::hypot(wx, wy);
      if (wl < 1.0 || std::abs((wx * (b.Y() - a.Y()) - wy * (b.X() - a.X())) / (wl * len)) > 0.02) continue;  // not parallel
      if (toSegment(mx, my, line->first, line->second) > 300.0 && toSegment(line->first.X(), line->first.Y(), a, b) > 300.0) continue;
      const auto openings = Modeler::openingsIn(d, wallId);
      if (!openings) continue;
      const auto foot = Modeler::wallFootZ(d, *wall);
      for (const auto& op : *openings) {
        if (std::abs(op.normal.Z()) > 1e-6) continue;
        if (std::abs(op.bottom - (foot ? *foot : room.at.Z())) > 5.0 && std::abs(op.bottom - room.at.Z()) > 5.0) continue;  // a window
        // the opening's middle on this side
        const double t = ((op.center.X() - a.X()) * (b.X() - a.X()) + (op.center.Y() - a.Y()) * (b.Y() - a.Y())) / (len * len);
        if (t < 0 || t > 1 || toSegment(op.center.X(), op.center.Y(), a, b) > 300.0) continue;
        const double half = op.along / 2, ux = (b.X() - a.X()) / len, uy = (b.Y() - a.Y()) / len;
        // Lane guidefix1 (docs/lanes/guide2.md 不具合 16): only the part of the door along the earth floor. A door over the
        // end of a part-room earth floor has the raised floor on both sides past it; the step taken there too was
        // pushed off that floor a width at a time, into the middle of the earth floor.
        const double from = std::max(0.0, t * len - half), to = std::min(len, t * len + half);
        if (to - from < 100.0) continue;
        out.push_back({gp_Pnt(a.X() + ux * from, a.Y() + uy * from, 0), gp_Pnt(a.X() + ux * to, a.Y() + uy * to, 0), op.depth,
                       "内壁の戸「" + (op.name.empty() ? wall->name : op.name) + "」"});
      }
    }
  }
  return out;
}

// Lane drawsmall2: a step put where nothing else is. Before, it was drawn centred on the earth floor's side, so its back
// half stood in the raised floor (the floor, the edge joist, the sheathing) and its ends in the posts (例題E 13・G 14・
// H 5 overlaps in the interference check). The rule (SF-1, SF-2):
//  SF-1 Its back face goes to the raised floor's edge: what lies along the run in the step's height (the floor, a joist,
//       the sheathing; an overlap at least 300 mm and twice as long as it is deep across, or half the piece) pushes the step towards the earth floor, to just past
//       its reach. The step keeps its width and depth.
//  SF-2 What stands across it (a post, a stud, a brace, a joist end at a corner) splits it: the step runs between them,
//       as a 上がり框 is fitted between the posts. Pieces under 100 mm are left out.
// The overlaps are read from the interference check (the shapes, not their boxes: a wall's box holds its doorway), up to
// six rounds; whatever still overlaps then is kept and told, and a run left with no piece is told too.
// The trial pieces taken away again as a plain removal in the earth floor's undo step. Modeler::remove() would also
// fit every wall to its roof and make their corners again (docs/159): a step touches no wall, and that refit changed
// the walls of a model whose corners were made before its roof (例題F: wall 16 lost its mitres, its distance in the
// fire-spread check went from 3,124 to 3,285).
void dropTrial(Modeler& m, const std::vector<ObjectId>& ids) {
  Command command{"Earth Floor", {}, {}, {}, std::nullopt};
  for (const ObjectId& id : ids)
    if (const Object* o = m.document().find(id)) command.deltas.push_back({id, *o, std::nullopt, std::nullopt});
  if (!command.deltas.empty()) m.history().execute(std::move(command));
}
StepFit fitStep(Modeler& m, const StepRun& run, Modeler::MemberSpec spec, double floorZ, const ObjectId& roomId,
                std::optional<double> startBack) {
  StepFit out;
  const double len = std::hypot(run.b.X() - run.a.X(), run.b.Y() - run.a.Y());
  if (len < 1e-6) return out;
  const double ux = (run.b.X() - run.a.X()) / len, uy = (run.b.Y() - run.a.Y()) / len;
  const double nx = -uy, ny = ux;  // towards the earth floor (the outline is counter-clockwise: its inside on the left)
  const double width = spec.section.width;
  const double startAt = startBack.value_or(-width / 2);
  double back = startAt;  // the back face across the run (towards the earth floor positive): centred, as before
  std::vector<std::pair<double, double>> pieces{{0.0, len}};
  constexpr double kShortest = 100.0;
  std::vector<ObjectId> made;
  const auto make = [&] {
    made.clear();
    const double middle = back + width / 2;
    for (const auto& [lo, hi] : pieces) {
      spec.start = gp_Pnt(run.a.X() + ux * lo + nx * middle, run.a.Y() + uy * lo + ny * middle, floorZ);
      spec.end = gp_Pnt(run.a.X() + ux * hi + nx * middle, run.a.Y() + uy * hi + ny * middle, floorZ);
      const auto id = m.createMember(spec);
      if (!id) throw std::runtime_error("上がり框を作れません: " + id.error());
      if (const Status st = m.setAttribute({*id}, kStepRoom, roomId); !st) throw std::runtime_error(st.message());
      made.push_back(*id);
    }
  };
  make();
  for (int round = 0; round < 6; ++round) {
    bool changed = false, overlaps = false;
    double nextBack = back;
    std::vector<std::pair<double, double>> next;
    for (std::size_t k = 0; k < made.size(); ++k) {
      interference::Options options;
      options.ids = {made[k]};
      options.againstModel = true;
      options.includeHidden = true;
      const json found = interference::checkInterference(m.document(), options);
      const auto [lo, hi] = pieces[k];
      std::vector<std::pair<double, double>> cuts;
      for (const auto& clash : found.value("clashes", json::array())) {
        const auto& lo3 = clash.at("bounds").at("min");
        const auto& hi3 = clash.at("bounds").at("max");
        double s0 = 1e300, s1 = -1e300, c0 = 1e300, c1 = -1e300;
        for (const double x : {lo3[0].get<double>(), hi3[0].get<double>()})
          for (const double y : {lo3[1].get<double>(), hi3[1].get<double>()}) {
            const double dx = x - run.a.X(), dy = y - run.a.Y();
            const double along = dx * ux + dy * uy, across = dx * nx + dy * ny;
            s0 = std::min(s0, along);
            s1 = std::max(s1, along);
            c0 = std::min(c0, across);
            c1 = std::max(c1, across);
          }
        overlaps = true;
        // Lies along it: long beside its width (a joist, the floor; a sheathing panel of one bay too, 910 x 60 under
        // the step), or most of a short piece. A post, a stud, a brace or a joist's end crosses it on a short length.
        const double along = s1 - s0, across = c1 - c0;
        if (along >= std::max(300.0, 2.0 * across) || along >= 0.5 * (hi - lo)) nextBack = std::max(nextBack, c1);  // SF-1
        else cuts.push_back({s0, s1});                                                                                 // SF-2
      }
      // The piece less what stands across it.
      std::sort(cuts.begin(), cuts.end());
      double from = lo;
      for (const auto& [x0, x1] : cuts) {
        if (x0 > from) next.push_back({from, std::min(x0, hi)});
        from = std::max(from, x1);
      }
      if (from < hi) next.push_back({from, hi});
      changed |= !cuts.empty();
    }
    if (!overlaps) break;
    // Lane guidefix1 (不具合 16): a step belongs at the floor's edge. Pushed further than this from the line, it is not one
    // any more: left on the line and told.
    constexpr double kFarthest = 300.0;
    if (nextBack > kFarthest) {
      dropTrial(m, made);
      back = startAt;
      pieces = {{0.0, len}};
      make();
      out.moved = false;
      out.left = true;
      break;
    }
    if (nextBack > back + 1e-6) {
      // Pushed back first: what stands across it is looked at again where it then is (a cut made before the push could
      // split it at a post it no longer reaches).
      back = nextBack;
      next = pieces;
      changed = true;
    }
    if (!changed || round == 5) {
      out.left = true;
      break;
    }
    next.erase(std::remove_if(next.begin(), next.end(), [&](const auto& p) { return p.second - p.first < kShortest; }), next.end());
    pieces = std::move(next);
    out.moved = true;
    dropTrial(m, made);
    made.clear();
    if (pieces.empty()) break;
    make();
  }
  for (std::size_t k = 0; k < made.size(); ++k) out.pieces.push_back({made[k], pieces[k].second - pieces[k].first});
  out.none = out.pieces.empty();
  out.back = back;
  return out;
}

json shapeJson(const EarthFloorShape& s) {
  json j = {{"outline", points(s.outline)}, {"whole", s.whole}, {"floor_offset", s.floorOffset}, {"thickness", s.thickness},
            {"fill", s.fill}, {"step", s.step}};
  if (!s.finish.empty()) j["finish"] = s.finish;  // lane housefix2
  if (!s.skirting.empty()) j["skirting"] = s.skirting;
  return j;
}
const RoomInfo* findRoom(const std::vector<RoomInfo>& rooms, const ObjectId& id) {
  for (const RoomInfo& r : rooms)
    if (r.id == id) return &r;
  return nullptr;
}
double lowestFloor(const std::vector<RoomInfo>& rooms) {
  double z = 1e300;
  for (const RoomInfo& r : rooms) z = std::min(z, r.at.Z());
  return z;
}
bool sameOutline(const std::vector<gp_Pnt>& a, const std::vector<gp_Pnt>& b) {
  if (a.size() != b.size()) return false;
  if (std::abs(std::abs(area2(a)) - std::abs(area2(b))) > 2.0) return false;
  for (const gp_Pnt& p : a) {
    bool found = false;
    for (const gp_Pnt& q : b) found |= std::hypot(p.X() - q.X(), p.Y() - q.Y()) < kOn;
    if (!found) return false;
  }
  return true;
}
// Floor framing of a frame left inside the earth floor (girders, joists, boards, floor posts).
int framingInside(const Document& d, const EarthFloorShape& s) {
  static const std::set<std::string> kinds = {"floor_girder", "joist", "floor_sheathing", "floor_post"};
  int n = 0;
  for (const Object& o : d.objects()) {
    if (o.isContainer() || !kinds.count(attribute(d, o, "kind"))) continue;
    const Bnd_Box box = d.worldBounds(o);
    if (box.IsVoid()) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    if (hi.Z() > s.floorZ + 1.0 || hi.Z() < s.floorZ - 800.0) continue;
    // Along the member (a joist or a girder runs through the house): any part of its middle line inside counts.
    const bool alongX = hi.X() - lo.X() >= hi.Y() - lo.Y();
    const double length = alongX ? hi.X() - lo.X() : hi.Y() - lo.Y();
    const int samples = std::clamp(static_cast<int>(length / 100.0), 1, 400);
    for (int k = 0; k < samples; ++k) {
      const double t = (k + 0.5) / samples;
      const double x = alongX ? lo.X() + t * length : (lo.X() + hi.X()) / 2, y = alongX ? (lo.Y() + hi.Y()) / 2 : lo.Y() + t * length;
      if (inside(s.outline, x, y) && toOutline(s.outline, x, y) > 30.0) {
        ++n;
        break;
      }
    }
  }
  return n;
}
ObjectId concreteOf(const Document& d, const ObjectId& room) {
  for (const Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind"), of = o.attributes.find(kStepRoom);
    if (kind != o.attributes.end() && kind->second == "foundation_earth_floor" && of != o.attributes.end() && of->second == room) return o.id;
  }
  return {};
}
bool anyFoundation(const Document& d) {
  for (const Object& o : d.objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "foundation_stem") return true;
  return false;
}

// Makes the frames and the foundations again for the room's earth floor (`shape` null: without it). Throws a
// std::runtime_error to refuse the whole step; what was done and left is written to `result`.
// docs/467 §6: the outer walls' doors onto the earth floor (one goes in and out at its level: 玄関ドア), their feet at it;
// a door in an inner wall leads up to the raised floor and stays at the FL (its step is the 上がり框).
// `before`: the earth floor's height until now (its openings stand there).
std::vector<OpeningRow> entranceDoors(const Document& d, const EarthFloorShape& s, std::optional<double> before = std::nullopt) {
  std::vector<OpeningRow> out;
  for (const OpeningRow& o : openingSchedule(d).rows) {
    // Lane houses6b (D-3): an opening with no fitting that starts at the floor (a garage's, for a shutter) is gone through too.
    // Lane houses6fix: one that starts at the floor, or at the earth floor it was let down to, and no other: any hole lower than
    // the floor (a vent in the foot of the wall) went to the earth floor's height with it.
    const auto at = [&](double z) { return std::abs(o.bottom - z) <= 1.0; };
    const bool way = o.kind == "door" || (o.kind == "opening" && (at(s.floorZ) || at(s.top()) || (before && at(*before))));
    const bool sunk = o.kind == "opening" && (at(s.top()) || (before && at(*before)));  // (in a wall from under the floor too)
    if (!way || o.inner || (!sunk && std::abs(o.storeyZ() - s.floorZ) > 5.0)) continue;
    for (std::size_t i = 0; i < s.outline.size(); ++i) {
      const gp_Pnt& a = s.outline[i];
      const gp_Pnt& b = s.outline[(i + 1) % s.outline.size()];
      const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), len = std::hypot(dx, dy);
      if (len < 10.0 || std::abs(dx * o.normal.X() + dy * o.normal.Y()) > 0.02 * len) continue;
      const double along = ((o.center.X() - a.X()) * dx + (o.center.Y() - a.Y()) * dy) / len;
      if (along < 0 || along > len || toSegment(o.center.X(), o.center.Y(), a, b) > 300.0) continue;
      out.push_back(o);
      break;
    }
  }
  return out;
}
std::string doorWords(const OpeningRow& o) {
  if (o.kind == "opening") return o.mark.empty() ? "外壁の開口" : "開口 " + o.mark;
  return o.mark.empty() ? "玄関の扉" : "扉 " + o.mark;
}
// Those doors at `z` (none: back at their walls' feet). How many moved.
int doorsTo(Modeler& m, const EarthFloorShape& s, std::optional<double> z, json& result, std::optional<double> before = std::nullopt) {
  int moved = 0;
  for (const OpeningRow& o : entranceDoors(m.document(), s, before)) {
    const double to = z ? *z : std::abs(o.storeyZ() - s.floorZ) <= 5.0 ? o.storeyZ() : s.floorZ;
    if (std::abs(o.bottom - to) < 1.0) continue;
    const std::string name = doorWords(o);
    if (const Status done = m.lowerDoorToFloor(o.host, o.index, to); !done) {
      result["notes"].push_back(name + " の下端は土間に合わせられませんでした（" + done.message() + "）。");
      continue;
    }
    ++moved;
    result["notes"].push_back(name + " の下端を" + (z ? "土間（" + flText(to - s.floorZ) + "）に合わせました" : std::string("FL に戻しました")) +
                              "（大きさはそのままで、上端も一緒に動きます）。");
  }
  return moved;
}

// Lane houses3 (家 A-1): where the frames' own columns under long beams stand (generate_frame's beam_supports).
std::vector<gp_Pnt> supportColumns(const Document& document) {
  std::vector<gp_Pnt> out;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "column" || !o.attributes.count("beam_support") || o.shape.IsNull()) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    out.emplace_back((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, lo.Z());
  }
  return out;
}

void remake(Modeler& m, const ObjectId& room, const EarthFloorShape* shape, bool frames, bool foundations, json& result,
            bool doorsMoved = false) {
  result["frames"] = json::array();
  result["foundations"] = json::array();
  std::set<ObjectId> covering, remade;
  std::map<ObjectId, std::string> before;  // the frame's foundations before it is made again
  for (const FrameGrid& f : frameGrids(m)) {
    const json had = frameEarthFloors(f, room, nullptr);
    const bool hadMine = had.size() != f.inputs.value("earth_floors", json::array()).size();
    std::vector<std::array<int, 4>> rects;
    const std::string why = shape ? gridRectangles(f, shape->outline, rects) : std::string();
    if (shape && why == "outside" && !hadMine) continue;
    covering.insert(f.frame);
    before[f.frame] = construction::foundationsOnFrame(m.document(), f.frame);
    json row = {{"frame", f.frame}, {"name", f.name}};
    if (!frames) {
      row["status"] = "left";
      row["text"] = "架構は作り直していません（frame: false）。";
      result["frames"].push_back(row);
      continue;
    }
    const json next = frameEarthFloors(f, room, shape && why.empty() ? &rects : nullptr);
    if (shape && !why.empty()) {
      row["status"] = "off_grid";
      row["text"] = "土間の外周が架構「" + f.name + "」の通り芯に乗っていないので、この架構の床組は抜いていません。土間の範囲を通り芯に"
                    "合わせるか、架構の入力 earth_floors（通り芯の番号の長方形）を入れます。";
    }
    if (next == f.inputs.value("earth_floors", json::array()) && !(doorsMoved && hadMine)) {
      if (!row.contains("status")) {
        row["status"] = "unchanged";
        row["text"] = "架構「" + f.name + "」の土間は前と同じです（作り直していません）。";
      }
      result["frames"].push_back(row);
      continue;
    }
    const std::vector<gp_Pnt> supported = supportColumns(m.document());
    const auto made = m.generateFrame(json{{"replace", f.frame}, {"inputs", {{"earth_floors", next}}}}.dump());
    if (!made) throw std::runtime_error("架構「" + f.name + "」を作り直せません: " + made.error());
    remade.insert(f.frame);
    if (!row.contains("status")) {
      row["status"] = "remade";
      row["text"] = shape ? "架構「" + f.name + "」を作り直しました：土間の中の床組（大引・根太・床板・床束）を抜き、周りに土台を入れました。"
                          : "架構「" + f.name + "」を作り直しました：土間を外し、床組を戻しました。";
      json list = json::array();
      for (const auto& r : rects) list.push_back({{"x", {r[0], r[1]}}, {"y", {r[2], r[3]}}});
      if (shape) row["earth_floors"] = list;
      // Lane houses3: the sills round the 土間 are places a beam's column may stand: one put in is told, never silent.
      json added = json::array();
      for (const gp_Pnt& p : supportColumns(m.document()))
        if (std::none_of(supported.begin(), supported.end(), [&](const gp_Pnt& q) { return p.Distance(q) < 10.0; }))
          added.push_back({std::round(p.X()), std::round(p.Y())});
      if (!added.empty()) {
        row["added_columns"] = added;
        row["text"] = row["text"].get<std::string>() + "長い梁を受ける柱を " + std::to_string(added.size()) +
                      " 本足しました（位置は added_columns）。間取りの邪魔にならないか確かめます（要確認）。";
      }
    }
    result["frames"].push_back(row);
  }
  for (const ObjectId& frame : covering) {
    for (const auto& e : json::parse(before[frame])) {
      const std::string id = e.value("foundation", std::string());
      const std::string name = e.value("name", std::string("基礎"));
      json row = {{"foundation", id}, {"name", name}};
      const json inputs = foundationInputs(m.document(), id);
      const json next = foundationEarthFloors(inputs, room, shape);
      const bool same = next == inputs.value("earth_floors", json::array());
      if (!foundations) {
        row["status"] = "left";
        row["text"] = "基礎は作り直していません（foundation: false）。";
      } else if (e.value("by", std::string()) == "pads") {
        continue;
      } else if (e.value("status", std::string()) == "modified") {
        row["status"] = "left";
        row["text"] = "基礎「" + name + "」は手で直されているので、作り直していません（土間コンクリートは入っていません）。基礎の画面で確かめてから作り直し、"
                      "もう一度「土間にする」を実行します。";
      } else if (e.value("by", std::string()) == "sources" && remade.count(frame)) {
        row["status"] = "left";
        row["text"] = "基礎「" + name + "」は土台を 1 本ずつ選んで作った基礎です。架構を作り直して土台が別の物になったので、基礎の画面で土台を選び直して"
                      "作り直し、もう一度「土間にする」を実行します。";
      } else if (same && !remade.count(frame)) {
        row["status"] = "unchanged";
        row["text"] = "基礎「" + name + "」の土間は前と同じです（作り直していません）。";
      } else {
        const auto made = m.generateFoundation(json{{"replace", id}, {"inputs", {{"earth_floors", next}}}}.dump());
        if (!made) throw std::runtime_error("基礎「" + name + "」を作り直せません: " + made.error());
        row["status"] = "remade";
        row["text"] = shape ? "基礎「" + name + "」を作り直しました：土間の周りの立上りと、土間コンクリート（厚さ " + mm(shape->thickness) + "）" +
                                  (shape->fill ? "・その下の埋め戻し" : "") + "を入れました。"
                            : "基礎「" + name + "」を作り直しました：土間コンクリートを外しました。";
        if (shape) {
          // Above the sill's underside (the foundation's top and the packing): the concrete would meet the sill.
          const double top = foundationTop(m.document(), id) + foundationInputs(m.document(), id).value("packing_mm", 0.0);
          if (top < 1e299 && shape->top() > top + 1.0)
            row["text"] = row["text"].get<std::string>() + "土間の上端（" + flText(shape->floorOffset) + "）が土台の下端より " + mm(shape->top() - top) +
                          " mm 高いので、土間コンクリートが土台の横に当たります（土間の高さか基礎天端を確かめます）。";
        }
      }
      result["foundations"].push_back(row);
    }
  }
}

}  // namespace floorparts
using namespace floorparts;

std::optional<EarthFloorShape> earthFloorOf(const Document& document, const Object& marker) {
  const auto stored = marker.attributes.find(kShape);
  if (stored == marker.attributes.end() || !isRoom(marker)) return std::nullopt;
  const json j = json::parse(stored->second, nullptr, false);
  if (!j.is_object() || !j.contains("outline") || !j.at("outline").is_array()) return std::nullopt;
  EarthFloorShape s;
  s.room = marker.id;
  const TextNote& note = std::get<TextNote>(marker.recipe.base);
  s.name = note.text;
  s.floorZ = note.position.Transformed(document.worldTransform(marker)).Z();
  for (const auto& p : j.at("outline")) {
    if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
    s.outline.emplace_back(p[0].get<double>(), p[1].get<double>(), 0.0);
  }
  if (s.outline.size() < 3) return std::nullopt;
  s.whole = j.value("whole", true);
  s.floorOffset = j.value("floor_offset", 0.0);
  s.thickness = j.value("thickness", 150.0);
  s.fill = j.value("fill", true);
  s.step = j.value("step", true);
  s.finish = j.value("finish", std::string());  // lane housefix2
  s.skirting = j.value("skirting", std::string());
  return s;
}

std::string earthFloorRowName(const EarthFloorShape& floor) { return floor.name + "（土間）"; }

Result<std::string> setEarthFloorFinish(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string()) return R::failure("土間のある室（room: 室の id）を指定します");
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  auto s = marker ? earthFloorOf(m.document(), *marker) : std::nullopt;
  if (!s) return R::failure("この室に土間はありません: " + roomId);
  if (marker->locked) return R::failure("室「" + marker->name + "」はロックされています");
  if (s->whole) return R::failure("室「" + s->name + "」は室ぜんぶが土間です。仕上げは室の仕上げ（床・巾木）で入れます");
  for (const auto& [key, value] : a.items()) {
    if (key == "room") continue;
    if (key != "finish" && key != "skirting") return R::failure("不明な項目: " + key);
    if (!value.is_string()) return R::failure(key + " は言葉です");
    const std::string words = value.get<std::string>();
    if (words.find_first_of("\r\n") != std::string::npos || words.size() > 300) return R::failure("土間の仕上げは 1 行、100 字までです");
    (key == "finish" ? s->finish : s->skirting) = words;
  }
  if (const Status done = m.setAttribute({roomId}, kShape, shapeJson(*s).dump()); !done) return R::failure(done.message());
  return json{{"room", roomId}, {"name", s->name}, {"finish", s->finish}, {"skirting", s->skirting}}.dump();
}

std::vector<EarthFloorShape> earthFloorsIn(const Document& document) {
  std::vector<EarthFloorShape> out;
  for (const Object& o : document.objects())
    if (auto s = earthFloorOf(document, o)) out.push_back(std::move(*s));
  return out;
}

Result<std::string> makeEarthFloor(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string()) return R::failure("土間にする室（room: 室の id）を指定します");
  for (const auto& [key, unused] : a.items()) {
    (void)unused;
    static const std::set<std::string> known = {"room", "outline", "floor_offset", "thickness", "fill", "step", "frame", "foundation", "doors", "finish"};
    if (!known.count(key)) return R::failure("不明な項目: " + key);
  }
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  if (!marker || !isRoom(*marker)) return R::failure("室ツールで作った室を指定します: " + roomId);
  if (marker->locked) return R::failure("室「" + marker->name + "」はロックされています");
  const std::vector<RoomInfo> rooms = m.rooms();
  const RoomInfo* room = findRoom(rooms, roomId);
  if (!room || !room->closed || room->centre.size() < 3)
    return R::failure("室「" + (room ? room->name : roomId) + "」が壁で閉じていません。壁で囲んでから土間にします");
  if (room->at.Z() > lowestFloor(rooms) + 1.0)
    return R::failure("土間は一番下の階（地面に接する階）の室に作れます。室「" + room->name + "」は上の階です");
  const auto kept = earthFloorOf(m.document(), *marker);
  const std::optional<double> was = kept ? std::optional<double>(kept->top()) : std::nullopt;
  const RoomFinish finish = roomFinishOf(*marker);
  // Lane refcompare5: the finish of a part of a room.
  if (a.contains("finish") && (!a.at("finish").is_string() || a.at("finish").get<std::string>().size() > 300 ||
                               a.at("finish").get<std::string>().find_first_of("\r\n") != std::string::npos))
    return R::failure("土間の仕上げ（finish）は 1 行、100 字くらいまでです");
  if (a.contains("finish") && a.size() == 2) {
    if (!kept) return R::failure("室「" + room->name + "」に土間がまだありません。先に土間にします");
    if (kept->whole) return R::failure("室ぜんぶが土間です。仕上げは室の「床」に入れます（set_room_finish の floor）");
    EarthFloorShape same = *kept;
    same.finish = a.at("finish").get<std::string>();
    if (const Status st = m.setAttribute({roomId}, kShape, shapeJson(same).dump()); !st) return R::failure(st.message());
    return json({{"room", roomId}, {"name", same.name}, {"whole", false}, {"finish", same.finish},
                 {"text", "室「" + same.name + "」の土間の仕上げを" + (same.finish.empty() ? std::string("未入力に戻しました。") : "「" + same.finish + "」にしました。")}}).dump();
  }
  EarthFloorShape s;
  s.room = roomId;
  s.name = room->name;
  s.floorZ = room->at.Z();
  s.whole = !a.contains("outline") || a.at("outline").is_null();
  if (s.whole) {
    s.outline = room->centre;
  } else {
    if (!a.at("outline").is_array() || a.at("outline").size() < 3 || a.at("outline").size() > 200)
      return R::failure("土間の範囲（outline）は平面の点 [x, y]（mm）を 3〜200 個です");
    for (const auto& p : a.at("outline")) {
      if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number())
        return R::failure("土間の範囲（outline）は平面の点 [x, y]（mm）です");
      s.outline.emplace_back(p[0].get<double>(), p[1].get<double>(), 0.0);
    }
    if (s.outline.size() > 3 && s.outline.front().Distance(s.outline.back()) < 1e-6) s.outline.pop_back();
    if (std::abs(area2(s.outline)) < 2.0) return R::failure("土間の範囲（outline）が面になっていません");
    for (const gp_Pnt& p : s.outline)
      if (!within(room->centre, p.X(), p.Y()))
        return R::failure("土間の範囲が室「" + room->name + "」（壁芯）の外に出ています。室の中に収めます");
    if (sameOutline(s.outline, room->centre)) s.whole = true;
  }
  if (a.contains("finish")) s.finish = a.at("finish").get<std::string>();
  else if (kept && !kept->whole) s.finish = kept->finish;
  if (s.whole && a.contains("finish") && !s.finish.empty())
    return R::failure("室ぜんぶを土間にする時の仕上げは、室の「床」に入れます（set_room_finish の floor）");
  if (s.whole) s.finish.clear();
  for (gp_Pnt& p : s.outline) p.SetZ(0.0);
  if (area2(s.outline) < 0) std::reverse(s.outline.begin(), s.outline.end());
  if (a.contains("floor_offset") && !a.at("floor_offset").is_null()) {
    if (!a.at("floor_offset").is_number()) return R::failure("床の高さ（floor_offset）は FL からの mm です（例：-180）");
    s.floorOffset = a.at("floor_offset").get<double>();
  } else if (kept) {
    s.floorOffset = kept->floorOffset;
  } else if (s.whole && finish.floorOffset) {
    s.floorOffset = *finish.floorOffset;
  } else {
    return R::failure("土間の床の高さ（floor_offset：階の FL からの mm。例：-180）を指定します");
  }
  if (!std::isfinite(s.floorOffset) || s.floorOffset > 0.0 || s.floorOffset < -2000.0)
    return R::failure("土間の床の高さは FL から 0 〜 −2000 mm です（FL より上の床は土間にしません）");
  s.thickness = kept ? kept->thickness : 150.0;
  if (a.contains("thickness")) {
    if (!a.at("thickness").is_number()) return R::failure("土間コンクリートの厚さ（thickness）は mm です");
    s.thickness = a.at("thickness").get<double>();
  }
  if (!std::isfinite(s.thickness) || s.thickness < 30.0 || s.thickness > 1000.0) return R::failure("土間コンクリートの厚さは 30〜1000 mm です");
  for (const char* key : {"fill", "step", "frame", "foundation", "doors"})
    if (a.contains(key) && !a.at(key).is_boolean()) return R::failure(std::string(key) + " は true / false です");
  s.fill = a.value("fill", kept ? kept->fill : true);
  s.step = a.value("step", kept ? kept->step : true);
  if (kept && !s.whole) s.skirting = kept->skirting;  // lane housefix2 (the finish: above)
  // No two earth floors over each other.
  for (const EarthFloorShape& other : earthFloorsIn(m.document())) {
    if (other.room == roomId || std::abs(other.floorZ - s.floorZ) > 1.0) continue;
    for (const gp_Pnt& p : s.outline)
      if (inside(other.outline, p.X(), p.Y()) && toOutline(other.outline, p.X(), p.Y()) > kOn)
        return R::failure("室「" + other.name + "」の土間と重なります");
  }

  json result = {{"room", roomId}, {"name", s.name}, {"whole", s.whole}, {"outline", points(s.outline)}, {"floor_offset", s.floorOffset},
                 {"top_z", s.top()}, {"thickness", s.thickness}, {"area_m2", std::round(std::abs(area2(s.outline)) / 2 / 1e4) / 100},
                 {"notes", json::array()}};
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("Earth Floor");
  try {
    const auto fail = [](const Status& st) {
      if (!st) throw std::runtime_error(st.message());
    };
    if (const auto old = stepsOf(m.document(), roomId); !old.empty()) fail(m.remove(old));
    if (s.whole && (!finish.floorOffset || std::abs(*finish.floorOffset - s.floorOffset) > 1e-9)) {
      RoomFinish next = finish;
      next.floorOffset = s.floorOffset;
      fail(m.setRoomFinish(roomId, next));
    }
    fail(m.setAttribute({roomId}, kShape, shapeJson(s).dump()));
    const auto opened = m.setEarthFloorOpenings(roomId, s.outline, s.floorZ);
    if (!opened) throw std::runtime_error(opened.error());
    result["floors_opened"] = *opened;
    const int doors = a.value("doors", true) ? doorsTo(m, s, s.top(), result, was) : 0;
    result["doors_lowered"] = doors;
    remake(m, roomId, &s, a.value("frame", true), a.value("foundation", true), result, doors > 0);
    // The steps, after the frames (the sills under them are the new ones).
    result["steps"] = json::array();
    if (s.step && s.floorOffset < -1.0) {
      const std::vector<RoomInfo> now = m.rooms();
      const RoomInfo* r = findRoom(now, roomId);
      bool fitted = false, unfitted = false, ran = false;
      std::vector<std::string> lost;
      for (const StepRun& run : r ? stepRuns(m.document(), *r, s) : std::vector<StepRun>()) {
        double sillTop = 0, sillWidth = 0;
        const bool sill = sillUnder(m.document(), (run.a.X() + run.b.X()) / 2, (run.a.Y() + run.b.Y()) / 2, s.floorZ, sillTop, sillWidth);
        Modeler::MemberSpec spec;
        const auto tidy = [](double v) { return std::round(v * 10) / 10; };  // the bounds are a hair off the sizes
        spec.section.width = tidy(run.width > 1.0 ? run.width : sill ? sillWidth : 120.0);
        spec.section.depth = tidy(sill && s.floorZ - sillTop > 5.0 ? std::min(s.floorZ - sillTop, -s.floorOffset) : std::min(40.0, -s.floorOffset));
        spec.anchor.up = 1;  // drawn on its top edge: the raised floor's FL
        spec.role = kStepKind;
        spec.name = "上がり框";
        const StepFit fit = fitStep(m, run, spec, s.floorZ, roomId);
        ran = true;
        fitted |= fit.moved;
        unfitted |= fit.left;
        if (fit.none) lost.push_back(run.where);
        for (const StepPiece& piece : fit.pieces)
          result["steps"].push_back({{"id", piece.id}, {"where", run.where}, {"length", std::round(piece.length)},
                                     {"width", std::round(spec.section.width * 10) / 10}, {"depth", std::round(spec.section.depth * 10) / 10}});
      }
      if (!ran)
        result["notes"].push_back("上がり框は作っていません：土間の辺に、室の中の辺も、内壁の戸もありません（外壁の戸だけの土間）。");
      for (const std::string& where : lost)
        result["notes"].push_back("上がり框（" + where + "）は、床組・柱と重ならずに置ける所が無く、作っていません。");
      if (!result["steps"].empty())
        result["notes"].push_back("上がり框は、段差の所の床の端の材を箱で描いた物です（天端は FL、見込みは下の土台の幅か壁の厚さ、成は床の厚さ）。"
                                  "寸法は描くための目安で、製品・仕様書の寸法ではありません。");
      if (fitted)
        result["notes"].push_back("上がり框は、上がる側の床（床・根太・床板）の端の外に置き（後ろの面を床組の端に合わせて土間の側へ寄せた）、"
                                  "柱・間柱・筋かいの所では框を分けました（框が床組や柱と同じ所を占めないように）。");
      if (unfitted)
        result["notes"].push_back("上がり框の一部は、床組・柱と重ならない置き方が見つからず、重なったままです（干渉検査で場所が分かります）。");
    }
  } catch (const std::exception& e) {
    m.history().abortTo(openBefore);
    return R::failure(e.what());
  }
  m.history().endGroup();
  if (result["frames"].empty())
    result["notes"].push_back("この土間の下に、通り芯から作った木造架構がありません（床組は抜いていません）。");
  if (result["foundations"].empty())
    result["notes"].push_back(anyFoundation(m.document())
                                  ? "この土間の下の架構から作った基礎がありません（土間コンクリートは作っていません）。"
                                  : "基礎がまだありません。基礎を作った後に、もう一度「土間にする」を実行すると土間コンクリートが入ります。");
  result["notes"].push_back("土間コンクリートの厚さ（" + mm(s.thickness) + " mm）は入力です。初期値 150 は描くための目安で、設計値・法令の値ではありません。");
  if (!s.whole)
    result["notes"].push_back("室の一部の土間です。室の「床の高さ」は変えていません（土間の所だけ " + flText(s.floorOffset) + "）。");
  result["text"] = "室「" + s.name + "」" + (s.whole ? "" : "の一部") + "を土間（" + flText(s.floorOffset) + "）にしました。";
  return result.dump();
}

Result<std::string> removeEarthFloor(Modeler& m, const std::string& argsJson) {
  using R = Result<std::string>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object() || !a.contains("room") || !a.at("room").is_string()) return R::failure("土間を外す室（room: 室の id）を指定します");
  const ObjectId roomId = a.at("room").get<std::string>();
  const Object* marker = m.document().find(roomId);
  if (!marker || !isRoom(*marker)) return R::failure("室ツールで作った室を指定します: " + roomId);
  const auto kept = earthFloorOf(m.document(), *marker);
  if (!kept) return R::failure("室「" + marker->name + "」に土間はありません");
  json result = {{"room", roomId}, {"name", kept->name}, {"notes", json::array()}};
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("Remove Earth Floor");
  try {
    const auto fail = [](const Status& st) {
      if (!st) throw std::runtime_error(st.message());
    };
    if (const auto old = stepsOf(m.document(), roomId); !old.empty()) fail(m.remove(old));
    fail(m.setAttribute({roomId}, kShape, ""));
    const auto closed = m.setEarthFloorOpenings(roomId, {}, kept->floorZ);
    if (!closed) throw std::runtime_error(closed.error());
    result["floors_closed"] = *closed;
    doorsTo(m, *kept, std::nullopt, result);
    remake(m, roomId, nullptr, true, true, result);
  } catch (const std::exception& e) {
    m.history().abortTo(openBefore);
    return R::failure(e.what());
  }
  m.history().endGroup();
  result["notes"].push_back("室の「床の高さ（FL から）」はそのままです。要らなければ室のプロパティで消します。");
  result["text"] = "室「" + kept->name + "」の土間を外しました。";
  return result.dump();
}

std::string earthFloorsJson(const Document& document) {
  json out = {{"earth_floors", json::array()}, {"candidates", json::array()}};
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  const bool foundation = anyFoundation(document);
  std::set<ObjectId> have;
  for (const EarthFloorShape& s : earthFloorsIn(document)) {
    have.insert(s.room);
    json problems = json::array();
    const RoomInfo* room = findRoom(rooms, s.room);
    if (!room || !room->closed) problems.push_back("室が壁で閉じていません（土間の範囲を確かめられません）。");
    else if (s.whole && !sameOutline(s.outline, room->centre))
      problems.push_back("室の形が、土間にした時から変わっています。もう一度「土間にする」（make_earth_floor）で作り直します。");
    else if (!s.whole)
      for (const gp_Pnt& p : s.outline)
        if (!within(room->centre, p.X(), p.Y())) {
          problems.push_back("土間の範囲が室の外に出ています（壁が動いた）。もう一度「土間にする」で範囲を入れ直します。");
          break;
        }
    const int framing = framingInside(document, s);
    if (framing > 0)
      problems.push_back("土間の中に床組（大引・根太・床板・床束）が " + std::to_string(framing) +
                         " 本残っています。もう一度「土間にする」（make_earth_floor）で架構を作り直します。");
    // Lane examplefix5: the door stands on the finish, not on the concrete: up to the tile and its mortar above the slab is right
    // (the same thicknesses as the 部分詳細図's; a door flush with the concrete is left to that sheet's note).
    const Object* marker = document.find(s.room);
    const DetailValues given = marker ? detailValuesOf(*marker) : DetailValues{};
    const double finish = given.number("doma_finish_thickness").value_or(10) + given.number("doma_bed_thickness").value_or(30);
    for (const OpeningRow& o : entranceDoors(document, s))
      if (o.bottom - s.top() < -5.0 || o.bottom - s.top() > finish + 5.0)
        problems.push_back(doorWords(o) + " の下端が土間より " + mm(o.bottom - s.top()) +
                           " mm " + "上にあります（立面図・断面図で、扉の下に壁が残ります）。もう一度「土間にする」（make_earth_floor）で合わせます。");
    const ObjectId concrete = concreteOf(document, s.room);
    if (foundation && concrete.empty())
      problems.push_back("基礎に土間コンクリートが入っていません。もう一度「土間にする」（make_earth_floor）で基礎を作り直します。");
    int floors = 0;
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      const auto* cut = std::get_if<BooleanFeature>(&o.recipe.base);
      if (kind == o.attributes.end() || kind->second != "slab" || !cut) continue;
      for (const BooleanOperand& op : cut->operands) floors += op.id == "doma:" + s.room;
    }
    out["earth_floors"].push_back({{"room", s.room}, {"name", s.name}, {"whole", s.whole}, {"outline", points(s.outline)},
                                   {"floor_offset", s.floorOffset}, {"top_z", s.top()}, {"thickness", s.thickness},
                                   {"finish", s.finish}, {"skirting", s.skirting},
                                   {"area_m2", std::round(std::abs(area2(s.outline)) / 2 / 1e4) / 100}, {"floors_opened", floors},
                                   {"floor_framing_inside", framing}, {"concrete", concrete.empty() ? json() : json(concrete)},
                                   {"steps", stepsOf(document, s.room).size()}, {"problems", problems}});
  }
  // Rooms that look like an earth floor and are none yet.
  const double lowest = lowestFloor(rooms);
  const RoomSchedule schedule = roomSchedule(document);
  for (std::size_t i = 0; i < rooms.size() && i < schedule.rows.size(); ++i) {
    const RoomInfo& r = rooms[i];
    const RoomRow& row = schedule.rows[i];
    if (have.count(r.id) || !r.closed || r.at.Z() > lowest + 1.0) continue;
    const Object* marker = document.find(r.id);
    if (marker && marker->attributes.count("lowered_floor_shape")) continue;  // lane refbuild3: a timber floor let down (LoweredFloor.cpp)
    std::string why;
    if (row.floorOffset && *row.floorOffset < -1.0) why = "床の高さが " + flText(*row.floorOffset) + "（FL より低い）";
    else if (row.kind == "entrance") why = "玄関（室の種類から）";
    if (why.empty()) continue;
    out["candidates"].push_back({{"room", r.id}, {"name", r.name}, {"why", why},
                                 {"floor_offset", row.floorOffset ? json(*row.floorOffset) : json()}});
  }
  const std::size_t n = out["earth_floors"].size(), c = out["candidates"].size();
  out["text"] = n == 0 && c == 0 ? std::string("土間はありません。")
                                 : "土間 " + std::to_string(n) + " 室" +
                                       (c ? "。土間にしていない候補 " + std::to_string(c) + " 室（玄関、または床の高さが FL より低い室）。"
                                              "室を選んで make_earth_floor（画面では室のプロパティの「土間にする」）。"
                                          : std::string("。"));
  return out.dump();
}

std::vector<std::string> earthFloorIssues(const Document& document) {
  std::vector<std::string> out;
  const json now = json::parse(earthFloorsJson(document));
  for (const auto& e : now.at("earth_floors"))
    for (const auto& p : e.at("problems")) out.push_back("土間「" + e.value("name", std::string()) + "」：" + p.get<std::string>());
  // A room of the lowest storey whose floor the person put under the FL, with a frame's floor still under it.
  for (const auto& c : now.at("candidates")) {
    if (!c.at("floor_offset").is_number() || c.at("floor_offset").get<double>() > -1.0) continue;
    const Object* marker = document.find(c.at("room").get<std::string>());
    const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
    const RoomInfo* room = marker ? findRoom(rooms, marker->id) : nullptr;
    if (!room) continue;
    EarthFloorShape s;
    s.outline = room->centre;
    s.floorZ = room->at.Z();
    if (framingInside(document, s) > 0)
      out.push_back("室「" + room->name + "」は床の高さが " + flText(c.at("floor_offset").get<double>()) +
                    " ですが、下に床組があり、土間の形（床組を抜く・土間コンクリート・上がり框）になっていません。室のプロパティの「土間にする」"
                    "（make_earth_floor）で土間にします。木の床のまま下げる室は「床を下げる」（lower_floor）を使います。");
  }
  return out;
}

}  // namespace sbr::doc
