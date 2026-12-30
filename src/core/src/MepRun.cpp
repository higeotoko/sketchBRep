// Lane mep1 段 2 (docs/lanes/mep1.md §10): the runs of the pipes and the cables (Mep.h): drawn by the person (the
// 配管を引く tool, set_pipe_run) or proposed by the app from the connections of 段 1, kept as polylines with their system,
// and the drain's calculation sheet set against the basis the person gives.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"  // lane auditfix2

namespace sbr::doc {

using json = nlohmann::json;

const char* const kDrainCalcTitle = "排水のための配管設備の容量及び傾斜の計算書";

namespace {
std::string attrOf(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::vector<std::pair<std::string, double>> floorsOf(const Document& document) {
  std::vector<std::pair<std::string, double>> out;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && l.basement != "yes") out.push_back({l.name, l.elevation});
  std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
  if (out.empty()) out.push_back({"", 0.0});
  return out;
}
int storeyIndex(const std::vector<std::pair<std::string, double>>& floors, double z) {
  int at = 0;
  for (std::size_t i = 0; i < floors.size(); ++i)
    if (floors[i].second <= z + 400.0) at = static_cast<int>(i);
  return at;
}
// The height a pipe runs at under a storey's floor (FL−300 on the lowest, FL−150 above).
double pipeZ(const std::vector<std::pair<std::string, double>>& floors, int storey) {
  return floors[static_cast<std::size_t>(storey)].second - (storey == 0 ? 300.0 : 150.0);
}

// Square to the axes from a to b at the height z: down (or up) from a, along x, along y, up (or down) to b.
std::vector<gp_Pnt> squarePath(const gp_Pnt& a, const gp_Pnt& b, double z) {
  std::vector<gp_Pnt> out = {a, gp_Pnt(a.X(), a.Y(), z), gp_Pnt(b.X(), a.Y(), z), gp_Pnt(b.X(), b.Y(), z), b};
  std::vector<gp_Pnt> kept;
  for (const gp_Pnt& p : out)
    if (kept.empty() || kept.back().Distance(p) > 1.0) kept.push_back(p);
  return kept;
}

std::string materialSize(const PlumbingData& d, const std::string& system) {
  for (const PipeMaterial& m : d.materials)
    if (m.system == system && !m.diameter.empty()) return m.diameter;
  return {};
}

// A drain inside the building (each run proposed is one, a fixture's or a stack's to its basin): the row of the materials
// that is not the outdoor one's (例題H A-67: the first row's, the buried 100φ, was written on every pipe indoors), and of
// several sizes in one row (「40・50・75φ」) the largest, never under what is needed; the person makes the rest smaller.
struct DrainSize {
  std::string size;
  bool chosen = false;  // the largest of several
};
DrainSize indoorDrainSize(const PlumbingData& d) {
  const PipeMaterial* row = nullptr;
  for (const PipeMaterial& m : d.materials)
    if (m.system == "drain" && !m.diameter.empty() && m.place.find("屋外") == std::string::npos) {
      row = &m;
      break;
    }
  if (!row) return {materialSize(d, "drain"), false};
  std::vector<double> sizes;
  const std::string& s = row->diameter;
  for (std::size_t i = 0; i < s.size();)
    if (std::isdigit(static_cast<unsigned char>(s[i]))) {
      std::size_t n = i;
      while (n < s.size() && (std::isdigit(static_cast<unsigned char>(s[n])) || s[n] == '.')) ++n;
      sizes.push_back(std::atof(s.substr(i, n - i).c_str()));
      i = n;
    } else {
      ++i;
    }
  if (sizes.size() < 2) return {s, false};
  char text[32];
  std::snprintf(text, sizeof text, "%gφ", *std::max_element(sizes.begin(), sizes.end()));
  return {text, true};
}

// The things a run's end may join: fixtures, the services' points (and the water heater), the basins.
struct EndPoint {
  std::string key, name;
  double x = 0, y = 0;
  std::optional<double> z{};  // lane codereview14: its storey is found by it; none: outside, of no storey
};
bool isDrainSide(const std::string& system) { return system == "drain" || system == "vent"; }
bool isSupplySide(const std::string& system) { return system == "water" || system == "hot_water" || system == "service"; }
// Lane detailrest3: which place of a fixture a run of the system ends at (none: the fixture itself), and whether its height is given.
bool hasOutlet(const std::string& system) { return isDrainSide(system) || isSupplySide(system) || system == "reheat"; }
const std::optional<gp_Pnt>& outletAt(const FixtureDetails& d, const std::string& system) {
  return isDrainSide(system) ? d.drainAt : system == "reheat" ? d.reheatAt : d.tapAt;
}
bool outletHeight(const FixtureDetails& d, const std::string& system) {
  return !isDrainSide(system) && (system == "reheat" ? d.reheat : d.tap).height.has_value();
}
// `system`: also where a fixture's tap (drain) for it is, when given: a bath's is farther from its middle than an end joins.
std::vector<EndPoint> endPoints(const Document& document, const std::string& system = {}) {
  std::vector<EndPoint> out;
  for (const FixtureInfo& f : fixturesIn(document)) {
    out.push_back({f.id, fixtureKindLabel(f.kind), f.position.X(), f.position.Y(), f.position.Z()});
    if (!hasOutlet(system)) continue;
    const FixtureDetails details = fixtureDetails(document, f);
    if (const auto& p = outletAt(details, system)) out.push_back({f.id, fixtureKindLabel(f.kind), p->X(), p->Y(), f.position.Z()});
  }
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (mepSystemOf(d.kind).empty()) continue;
    std::string label = d.kind;
    for (const auto& [key, words] : Modeler::deviceKinds())
      if (key == d.kind) label = words;
    out.push_back({d.id, d.note.empty() ? label : label + "（" + d.note + "）", d.position.X(), d.position.Y(), d.position.Z()});
  }
  for (const DrainBasin& b : drainBasins(document)) out.push_back({"basin:" + std::to_string(b.number), b.name, b.at[0], b.at[1]});
  return out;
}
// Lane codereview14: of the things one over another, the one of the end's own storey (it was the last in the list: a pipe of the
// first floor joined the toilet over it, and its end went up there).
std::string nearestEnd(const Document& document, const std::vector<EndPoint>& ends, const gp_Pnt& p, double within = 400.0) {
  const auto floors = floorsOf(document);
  const int storey = storeyIndex(floors, p.Z());
  std::string best;
  for (const bool own : {true, false}) {
    double d = within;
    for (const EndPoint& e : ends) {
      if ((!e.z || storeyIndex(floors, *e.z) == storey) != own) continue;
      if (const double h = std::hypot(e.x - p.X(), e.y - p.Y()); h <= d) d = h, best = e.key;
    }
    if (!best.empty()) break;
  }
  return best;
}
std::string endName(const std::vector<EndPoint>& ends, const std::string& key) {
  for (const EndPoint& e : ends)
    if (e.key == key) return e.name;
  return key.empty() ? std::string("―") : key;
}

std::optional<double> slopeOf(const std::string& text) {
  const auto at = text.find("1/");
  if (at == std::string::npos) return std::nullopt;
  const double n = std::atof(text.c_str() + at + 2);
  return n > 0 ? std::optional<double>(1.0 / n) : std::nullopt;
}
std::optional<double> diameterOf(const std::string& text) {
  for (std::size_t i = 0; i < text.size(); ++i)
    if (std::isdigit(static_cast<unsigned char>(text[i]))) {
      const double v = std::atof(text.c_str() + i);
      return v > 0 ? std::optional<double>(v) : std::nullopt;
    }
  return std::nullopt;
}
std::string slopeText(double s) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "1/%.0f", 1.0 / s);
  return buf;
}
}  // namespace

std::optional<double> pipeDiameterOf(const std::string& size) { return diameterOf(size); }  // lane detailrest3

const std::vector<std::pair<std::string, std::string>>& runSystems() {
  static const std::vector<std::pair<std::string, std::string>> all = [] {
    auto out = pipeSystems();
    out.push_back({"power", "電気配線"});
    out.push_back({"duct", "ダクト"});  // lane refcompare5
    out.push_back({"refrigerant", "冷媒管"});
    out.push_back({"reheat", "追焚き管"});  // lane detailrest3
    return out;
  }();
  return all;
}

bool isAirRun(const std::string& system) { return system == "duct" || system == "refrigerant"; }

std::string runSystemLabel(const std::string& system) {
  for (const auto& [key, label] : runSystems())
    if (key == system) return label;
  return system;
}

bool isPipeRun(const Object& o) { return attrOf(o, "kind") == "pipe_run" && std::holds_alternative<PolylineCurve>(o.recipe.base); }

std::vector<PipeRun> pipeRunsIn(const Document& document) {
  std::vector<PipeRun> out;
  for (const Object& o : document.objects()) {
    if (!isPipeRun(o)) continue;
    PipeRun r;
    r.id = o.id;
    r.system = attrOf(o, "pipe_system");
    r.size = attrOf(o, "pipe_size");
    r.place = attrOf(o, "pipe_place");
    r.slope = attrOf(o, "pipe_slope");
    r.note = attrOf(o, "pipe_note");
    r.sleeve = attrOf(o, "pipe_sleeve"), r.sleeveBars = attrOf(o, "pipe_sleeve_bars");  // lane elevparts1
    r.from = attrOf(o, "pipe_from");
    r.to = attrOf(o, "pipe_to");
    r.proposed = attrOf(o, "pipe_proposed") == "1";
    const gp_Trsf w = document.worldTransform(o);
    for (const gp_Pnt& p : std::get<PolylineCurve>(o.recipe.base).points) r.points.push_back(p.Transformed(w));
    for (std::size_t i = 1; i < r.points.size(); ++i) {
      r.length += r.points[i - 1].Distance(r.points[i]);
      r.run += std::hypot(r.points[i].X() - r.points[i - 1].X(), r.points[i].Y() - r.points[i - 1].Y());
    }
    if (r.points.size() >= 2) r.drop = r.points.front().Z() - r.points.back().Z();
    out.push_back(std::move(r));
  }
  return out;
}

std::vector<PipeRun> serviceRunsIn(const Document& document) {
  std::vector<PipeRun> out = pipeRunsIn(document);
  out.erase(std::remove_if(out.begin(), out.end(), [](const PipeRun& r) { return isAirRun(r.system); }), out.end());
  return out;
}

namespace {
// Lane refcompare5: what a duct or a refrigerant line joins: the ventilation's devices, the air conditioners.
std::vector<EndPoint> airEndPoints(const Document& document, const std::string& system) {
  std::vector<EndPoint> out;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    const LightDeviceKind* light = lightDeviceKind(d.kind);
    const bool conditioner = light && light->group == "air";
    const bool vent = d.kind == "exhaust_fan" || d.kind == "range_hood" || d.kind == "supply_vent";
    if (system == "refrigerant" ? conditioner : conditioner || vent) out.push_back({d.id, d.kind, d.position.X(), d.position.Y(), d.position.Z()});
  }
  return out;
}
Status checkRun(const std::string& system, const std::vector<std::string*>& texts) {
  const auto& systems = runSystems();
  if (std::none_of(systems.begin(), systems.end(), [&](const auto& s) { return s.first == system; }))
    return Status::failure("系統は service・water・hot_water・drain・vent・gas・power（電気配線）・duct（ダクト）・refrigerant（冷媒管）・reheat（追焚き管）のどれかです: " + system);
  for (const std::string* t : texts)
    if (t->size() > 300 || t->find_first_of("\r\n") != std::string::npos) return Status::failure("管径・部位・勾配・備考は1行、100 字までです");
  return Status::success();
}
}  // namespace

bool moveRunEnd(std::vector<gp_Pnt>& run, bool start, const gp_Pnt& to, bool height) {
  if (run.size() < 2) return false;
  const std::vector<gp_Pnt> was = run;
  bool done = false;
  if (start) std::reverse(run.begin(), run.end());
  const auto flat = [](const gp_Pnt& a, const gp_Pnt& b) { return gp_Vec(b.X() - a.X(), b.Y() - a.Y(), 0); };
  const gp_Pnt end = run.back();
  std::size_t first = run.size();
  while (first > 0 && flat(run[first - 1], end).Magnitude() < 1.0) --first;
  if (first > 0) {
    const gp_Vec move = flat(end, to), last = flat(run[first - 1], end);
    const bool riser = run.size() - first > 1;
    for (std::size_t k = first; k < run.size(); ++k) run[k].Translate(move);
    if (riser && height) run.back().SetZ(to.Z());
    // A leg along an axis stays so: the corner before it goes along, or a new one is put in.
    const bool alongX = std::abs(last.Y()) < 1.0, alongY = std::abs(last.X()) < 1.0;
    const gp_Vec across = alongX ? gp_Vec(0, move.Y(), 0) : alongY ? gp_Vec(move.X(), 0, 0) : gp_Vec();
    if (across.Magnitude() >= 1.0) {
      const gp_Vec before = first >= 2 ? flat(run[first - 2], run[first - 1]) : gp_Vec();
      const bool corner = before.Magnitude() >= 1.0 && std::abs(before.Dot(last)) < 1e-6 * before.Magnitude() * last.Magnitude() + 1e-9;
      if (corner) run[first - 1].Translate(across);
      else run.insert(run.begin() + static_cast<std::ptrdiff_t>(first), run[first].Translated(-across));
    }
    std::vector<gp_Pnt> kept;
    for (const gp_Pnt& p : run)
      if (kept.empty() || kept.back().Distance(p) > 1.0) kept.push_back(p);
    if (kept.size() >= 2) run = std::move(kept), done = true;
  }
  if (!done) {  // lane codereview14: no length in plan, or none left: as it was, and the caller told
    run = was;
    return false;
  }
  if (start) std::reverse(run.begin(), run.end());
  return true;
}

namespace {
// Where a run of `system` joins the thing: its tap or drain when given, its middle, a kitchen's sink.
struct JoinPlaces {
  std::optional<gp_Pnt> outlet;
  gp_Pnt middle, sink;
};
std::optional<JoinPlaces> joinPlaces(const Object& o, const gp_Trsf& world, const std::string& system) {
  const auto* note = std::get_if<TextNote>(&o.recipe.base);
  if (!note) return std::nullopt;
  const gp_Pnt at = note->position.Transformed(world);
  JoinPlaces out{std::nullopt, at, at};
  if (!isFixture(o)) return out;
  const FixtureInfo f = fixtureOf(o, world);
  out.sink = f.plumbingPoint();
  const FixtureDetails details = fixtureDetails(o, f);
  if (hasOutlet(system)) out.outlet = outletAt(details, system);
  return out;
}
}  // namespace

std::vector<Object> runsFollowing(const Document& document, const Command& step) {
  std::vector<Object> out;
  std::map<ObjectId, const ObjectDelta*> changed;
  bool relevant = false;
  for (const ObjectDelta& d : step.deltas) {
    changed[d.id] = &d;
    if (!d.before) continue;
    const std::string kind = attrOf(*d.before, "kind");
    relevant = relevant || kind == "fixture" || kind == "device" || std::holds_alternative<GroupNode>(d.before->recipe.base);
  }
  if (!relevant) return out;
  const auto was = [&](const ObjectId& id) -> const Object* {
    const auto it = changed.find(id);
    return it == changed.end() ? document.find(id) : it->second->before ? &*it->second->before : nullptr;
  };
  // The thing and where it was, when the step changed it or a group it is in.
  const auto before = [&](const ObjectId& id, const std::string& system) -> std::optional<JoinPlaces> {
    const Object* o = was(id);
    if (!o) return std::nullopt;
    bool touched = changed.count(id) > 0;
    gp_Trsf world = o->transform;
    int guard = 0;
    for (const Object* up = was(o->parent); up && guard++ < 1000; up = was(up->parent)) {
      touched = touched || changed.count(up->id) > 0;
      world = up->transform * world;
    }
    return touched ? joinPlaces(*o, world, system) : std::nullopt;
  };
  for (const PipeRun& r : pipeRunsIn(document)) {
    const Object* own = document.find(r.id);
    if (!own || own->locked || r.points.size() < 2) continue;
    Object run = *own;
    std::vector<gp_Pnt> points = r.points;
    bool moved = false, cut = false;
    for (const bool start : {true, false}) {
      const ObjectId& key = start ? r.from : r.to;
      if (key.empty()) continue;
      const Object* now = document.find(key);
      if (!now) {
        const auto gone = changed.find(key);
        if (gone == changed.end() || !gone->second->before) continue;  // (a basin, by its number)
        run.attributes.erase(start ? "pipe_from" : "pipe_to");
        cut = true;
        continue;
      }
      const auto old = before(key, r.system);
      const auto here = old ? joinPlaces(*now, document.worldTransform(*now), r.system) : std::nullopt;
      if (!here) continue;
      const gp_Pnt end = start ? points.front() : points.back();
      const auto at = [&](const gp_Pnt& p) { return std::hypot(p.X() - end.X(), p.Y() - end.Y()) < 2.0; };
      // The place it was at, and that place now. Moved together with it, the end is there already.
      std::optional<std::pair<gp_Pnt, gp_Pnt>> go;
      if (old->outlet && at(*old->outlet)) go = {*old->outlet, here->outlet.value_or(here->sink)};
      else if (at(old->sink)) go = {old->sink, here->outlet.value_or(here->sink)};
      else if (at(old->middle)) go = {old->middle, here->outlet.value_or(here->middle)};
      if (!go) continue;
      const auto& [from, to] = *go;
      const bool height = std::abs(end.Z() - from.Z()) < 2.0;
      if (at(to) && (!height || std::abs(to.Z() - from.Z()) < 1e-6)) continue;
      if (!moveRunEnd(points, start, to, height)) {
        // Lane codereview14: an upright pipe goes along whole when nothing else holds it; one that cannot reach is joined no more
        // (it stayed joined to a thing that stands elsewhere, without a word).
        const bool upright = std::all_of(points.begin(), points.end(), [&](const gp_Pnt& p) { return std::hypot(p.X() - end.X(), p.Y() - end.Y()) < 1.0; });
        const ObjectId& other = start ? r.to : r.from;
        if (upright && (other.empty() || other == key)) {
          for (gp_Pnt& p : points) p.Translate(gp_Vec(to.X() - end.X(), to.Y() - end.Y(), 0));
          if (height) (start ? points.front() : points.back()).SetZ(to.Z());
        } else {
          run.attributes.erase(start ? "pipe_from" : "pipe_to");
          cut = true;
          continue;
        }
      }
      moved = true;
    }
    if (moved) {
      bool same = points.size() == r.points.size();
      for (std::size_t i = 0; same && i < points.size(); ++i) same = points[i].Distance(r.points[i]) < 1e-6;
      moved = !same;
    }
    if (moved) {
      const gp_Trsf local = document.worldTransform(*own).Inverted();
      for (gp_Pnt& p : points) p.Transform(local);
      std::get<PolylineCurve>(run.recipe.base).points = std::move(points);
    }
    if (moved || cut) out.push_back(std::move(run));
  }
  return out;
}

int runsCutLoose(const Command& step) {
  std::set<ObjectId> gone;
  for (const ObjectDelta& d : step.deltas)
    if (d.before && !d.after) gone.insert(d.id);
  int count = 0;
  for (const ObjectDelta& d : step.deltas) {
    if (!d.before || !d.after || !isPipeRun(*d.after)) continue;
    const auto lost = [&](const char* key) { return gone.count(attrOf(*d.before, key)) > 0 && attrOf(*d.after, key).empty(); };
    count += lost("pipe_from") || lost("pipe_to");
  }
  return count;
}

int runsLeftBehind(const Command& step) {
  std::set<ObjectId> there;
  bool group = false;
  for (const ObjectDelta& d : step.deltas)
    if (d.before && d.after) there.insert(d.id), group = group || std::holds_alternative<GroupNode>(d.after->recipe.base);
  std::set<ObjectId> gone;
  for (const ObjectDelta& d : step.deltas)
    if (d.before && !d.after) gone.insert(d.id);
  int count = 0;
  for (const ObjectDelta& d : step.deltas) {
    if (!d.before || !d.after || !isPipeRun(*d.after)) continue;
    const auto lost = [&](const char* key) {
      const std::string joined = attrOf(*d.before, key);
      return !joined.empty() && attrOf(*d.after, key).empty() && !gone.count(joined) && (group || there.count(joined) > 0);
    };
    count += lost("pipe_from") || lost("pipe_to");
  }
  return count;
}

std::string runsLeftBehindText(int count) {
  return count == 0 ? std::string()
                    : "動かした器具につないであった配管・配線のうち " + std::to_string(count) + " 本は、線の形が決められず、ついて行けませんでした（端はその場所のまま、つながりは外しました。引き直すか、端を動かしてつなぎます）";
}

std::string runsCutLooseText(int count) {
  return count == 0 ? std::string()
                    : "消した器具につないであった配管・配線が " + std::to_string(count) + " 本残っています（端はその場所のまま、つながりは外しました。取り消しで戻ります）";
}

bool rejoinCopiedRun(const Document& document, Object& run, const std::map<ObjectId, ObjectId>& copyOf) {
  if (!isPipeRun(run)) return false;
  const std::string system = attrOf(run, "pipe_system");
  const auto& points = std::get<PolylineCurve>(run.recipe.base).points;
  if (points.empty()) return false;
  const gp_Trsf world = document.worldTransform(run);
  std::optional<std::vector<EndPoint>> ends;
  bool changed = false;
  for (const auto& [key, end] : {std::pair{"pipe_from", points.front()}, std::pair{"pipe_to", points.back()}}) {
    const std::string joined = attrOf(run, key);
    if (joined.empty()) continue;
    std::string now;
    if (const auto it = copyOf.find(joined); it != copyOf.end()) {
      now = it->second;
    } else {
      if (!ends) ends = isAirRun(system) ? airEndPoints(document, system) : endPoints(document, system);
      now = nearestEnd(document, *ends, end.Transformed(world));
    }
    if (now == joined) continue;
    if (now.empty()) run.attributes.erase(key);
    else run.attributes[key] = now;
    changed = true;
  }
  return changed;
}

Result<ObjectId> addPipeRun(Modeler& modeler, const PipeRunInput& given) {
  PipeRunInput r = given;
  if (const Status ok = checkRun(r.system, {&r.size, &r.place, &r.slope, &r.note, &r.sleeve, &r.sleeveBars}); !ok) return Result<ObjectId>::failure(ok.message());
  std::vector<gp_Pnt> points;
  for (const gp_Pnt& p : r.points)
    if (points.empty() || points.back().Distance(p) > 1.0) points.push_back(p);
  if (points.size() < 2) return Result<ObjectId>::failure("経路は 2 点以上（長さのある線）で引きます");
  if (!r.slope.empty() && !slopeOf(r.slope)) return Result<ObjectId>::failure("勾配は「1/100」の形です: " + r.slope);
  const auto ends = isAirRun(r.system) ? airEndPoints(modeler.document(), r.system) : endPoints(modeler.document(), r.system);
  if (r.from.empty()) r.from = nearestEnd(modeler.document(), ends, points.front());
  if (r.to.empty()) r.to = nearestEnd(modeler.document(), ends, points.back());
  if (r.to == r.from) r.to.clear();
  // Lane detailrest2: joined to a fixture whose tap (drain) has a place given: from there, not from the middle of the fixture.
  if (hasOutlet(r.system))
    for (const FixtureInfo& f : fixturesIn(modeler.document())) {
      if (f.id != r.from && f.id != r.to) continue;
      const FixtureDetails details = fixtureDetails(modeler.document(), f);
      const auto& at = outletAt(details, r.system);
      if (!at) continue;
      const bool start = f.id == r.from;
      const gp_Pnt end = start ? points.front() : points.back(), sink = f.plumbingPoint();
      const auto near400 = [&](const gp_Pnt& p) { return std::hypot(p.X() - end.X(), p.Y() - end.Y()) <= 400.0; };
      // Lane codereview14: a drain's place is one on plan alone: the height drawn stays (a wall outlet's was put on the floor).
      if (near400(*at) || near400(f.position) || near400(sink)) moveRunEnd(points, start, *at, outletHeight(details, r.system));
    }
  std::map<std::string, std::string> attrs{{"kind", "pipe_run"}, {"pipe_system", r.system}, {"pipe_size", r.size},
                                           {"pipe_place", r.place}, {"pipe_slope", r.slope}, {"pipe_note", r.note},
                                           {"pipe_from", r.from}, {"pipe_to", r.to}, {"pipe_proposed", r.proposed ? "1" : ""}};
  if (!r.sleeve.empty()) attrs["pipe_sleeve"] = r.sleeve;  // lane elevparts1
  if (!r.sleeveBars.empty()) attrs["pipe_sleeve_bars"] = r.sleeveBars;
  return modeler.createTaggedPolyline(points, runSystemLabel(r.system), "Services", attrs, "Pipe Run");
}

Status changePipeRun(Modeler& modeler, const ObjectId& id, const PipeRunChange& c) {
  const Object* o = modeler.document().find(id);
  if (!o || !isPipeRun(*o)) return Status::failure("配管・配線の経路ではありません: " + id);
  std::string system = c.system.value_or(attrOf(*o, "pipe_system"));
  std::string size = c.size.value_or(attrOf(*o, "pipe_size")), place = c.place.value_or(attrOf(*o, "pipe_place"));
  std::string slope = c.slope.value_or(attrOf(*o, "pipe_slope")), note = c.note.value_or(attrOf(*o, "pipe_note"));
  std::string sleeve = c.sleeve.value_or(std::string()), bars = c.sleeveBars.value_or(std::string());  // lane elevparts1
  if (const Status ok = checkRun(system, {&size, &place, &slope, &note, &sleeve, &bars}); !ok) return ok;
  if (!slope.empty() && !slopeOf(slope)) return Status::failure("勾配は「1/100」の形です: " + slope);
  std::map<std::string, std::string> attrs = {{"pipe_system", system}, {"pipe_size", size}, {"pipe_place", place},
                                              {"pipe_slope", slope}, {"pipe_note", note}, {"pipe_proposed", ""}};
  if (c.from) attrs["pipe_from"] = *c.from;
  if (c.to) attrs["pipe_to"] = *c.to;
  if (c.sleeve) attrs["pipe_sleeve"] = sleeve;
  if (c.sleeveBars) attrs["pipe_sleeve_bars"] = bars;
  if (c.points && c.points->size() < 2) return Status::failure("経路は 2 点以上で引きます");
  return modeler.setTaggedPolyline(id, c.points, attrs, "Edit Pipe Run");
}

RouteProposal proposePipeRoutes(const Document& document, const std::vector<std::string>& systems) {
  RouteProposal out;
  out.systems = systems;
  const auto wanted = [&](const char* s) { return systems.empty() || std::find(systems.begin(), systems.end(), s) != systems.end(); };
  const auto floors = floorsOf(document);
  const PlumbingData given = plumbingOf(document);
  const auto fixtures = fixturePlumbing(document);
  std::map<std::string, Modeler::DeviceInfo> devices;
  std::map<std::string, std::vector<Modeler::DeviceInfo>> byKind;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    devices[d.id] = d;
    byKind[d.kind].push_back(d);
  }
  const auto basins = drainBasins(document);
  const auto basinAt = [&](const std::string& key) -> std::optional<gp_Pnt> {
    for (const DrainBasin& b : basins)
      if ("basin:" + std::to_string(b.number) == key) return gp_Pnt(b.at[0], b.at[1], pipeZ(floors, 0));
    return std::nullopt;
  };
  const DrainSize drainSize = indoorDrainSize(given);
  const auto add = [&](const char* system, std::vector<gp_Pnt> points, const std::string& from, const std::string& to) {
    if (points.size() < 2) return;
    PipeRunInput r;
    r.system = system;
    r.points = std::move(points);
    r.from = from;
    r.to = to;
    r.size = r.system == "drain" ? drainSize.size : materialSize(given, system);
    r.proposed = true;
    out.runs.push_back(std::move(r));
  };
  // The drain: each fixture to its stack or basin, under its floor; each stack down and out to its basin.
  if (wanted("drain")) {
    std::map<std::string, double> stackTop;
    for (const FixturePlumbing& f : fixtures) {
      if (f.drain.key.empty()) continue;
      const int storey = storeyIndex(floors, f.position.Z());
      const double z = pipeZ(floors, storey);
      if (f.drain.stack) {
        const auto s = devices.find(f.drain.key);
        if (s == devices.end()) continue;
        add("drain", squarePath(f.drainEnd(), gp_Pnt(s->second.position.X(), s->second.position.Y(), z), z), f.id, f.drain.key);
        stackTop[f.drain.key] = std::max(stackTop.count(f.drain.key) ? stackTop[f.drain.key] : -1e9, z);
      } else if (const auto b = basinAt(f.drain.key)) {
        add("drain", squarePath(f.drainEnd(), *b, z), f.id, f.drain.key);
      }
    }
    const PlumbingSystem system = plumbingSystem(document);
    for (const Modeler::DeviceInfo& s : byKind["drain_stack"]) {
      std::string to;
      for (const SystemNode& n : system.drain)
        if (n.id == s.id) to = n.parent;
      const auto b = basinAt(to);
      if (!b) continue;
      const double z0 = pipeZ(floors, 0);
      const double top = stackTop.count(s.id) ? stackTop[s.id] : z0;
      std::vector<gp_Pnt> path = {gp_Pnt(s.position.X(), s.position.Y(), top)};
      for (const gp_Pnt& p : squarePath(gp_Pnt(s.position.X(), s.position.Y(), z0), *b, z0))
        if (path.back().Distance(p) > 1.0) path.push_back(p);
      add("drain", path, s.id, to);
    }
    if (std::any_of(fixtures.begin(), fixtures.end(), [](const FixturePlumbing& f) { return f.drain.key.empty(); }))
      out.notes.push_back("排水の行き先が決まらない器具は、経路の案を作りませんでした（敷地の排水に汚水ますを入れる）");
  }
  // The water: the meter to the stop valve, the valve (else the meter) to each fixture and outdoor tap.
  const auto first = [&](const char* kind) -> const Modeler::DeviceInfo* {
    const auto it = byKind.find(kind);
    return it == byKind.end() || it->second.empty() ? nullptr : &it->second.front();
  };
  const double z0 = pipeZ(floors, 0);
  if (wanted("water") || wanted("service")) {
    const Modeler::DeviceInfo* meter = first("water_meter");
    const Modeler::DeviceInfo* valve = first("stop_valve");
    if (meter && valve && (wanted("service") || wanted("water"))) add("service", squarePath(meter->position, valve->position, z0), meter->id, valve->id);
    const Modeler::DeviceInfo* source = valve ? valve : meter;
    if (!source) {
      out.notes.push_back("水道メーター・止水弁が無いので、給水の案を作りませんでした");
    } else if (wanted("water")) {
      for (const FixturePlumbing& f : fixtures) add("water", squarePath(source->position, f.tapEnd(), z0), source->id, f.id);
      for (const Modeler::DeviceInfo& t : byKind["outdoor_tap"]) add("water", squarePath(source->position, t.position, z0), source->id, t.id);
      if (const Modeler::DeviceInfo* heater = first("water_heater"))
        add("water", squarePath(source->position, heater->position, z0), source->id, heater->id);
    }
  }
  if (wanted("hot_water")) {
    if (const Modeler::DeviceInfo* heater = first("water_heater")) {
      for (const FixturePlumbing& f : fixtures)
        if (f.hot) add("hot_water", squarePath(heater->position, f.tapEnd(), z0), heater->id, f.id);
    } else if (std::any_of(fixtures.begin(), fixtures.end(), [](const FixturePlumbing& f) { return f.hot; })) {
      out.notes.push_back("給湯器が無いので、給湯の案を作りませんでした");
    }
  }
  if (wanted("reheat")) {  // lane detailrest3: where the bath's 循環口 is given only: its place is the product's
    const Modeler::DeviceInfo* heater = first("water_heater");
    int open = 0;
    // Lane codereview15: (f.reheat is of a house with a heater: without one, by the place given)
    if (!heater && std::any_of(fixtures.begin(), fixtures.end(), [](const FixturePlumbing& f) { return f.details.reheatAt.has_value(); }))
      out.notes.push_back("給湯器が無いので、追焚き管の案を作りませんでした");
    for (const FixturePlumbing& f : fixtures) {
      if (!f.reheat || !heater) continue;
      if (f.details.reheatAt) add("reheat", squarePath(heater->position, f.reheatEnd(), z0), heater->id, f.id);
      else ++open;
    }
    if (open > 0) out.notes.push_back("追焚きの口の位置が未入力の浴室は、追焚き管の案を作りませんでした（浴室を選び、プロパティの「品番・配管の位置」で入れる）");
  }
  if (wanted("gas")) {
    const std::vector<ObjectId> burning = gasHeaters(document);  // base504: the 給湯器 that burn gas, beside the cocks
    if (const Modeler::DeviceInfo* meter = first("gas_meter")) {
      for (const Modeler::DeviceInfo& c : byKind["gas_cock"]) add("gas", squarePath(meter->position, c.position, z0), meter->id, c.id);
      for (const Modeler::DeviceInfo& h : byKind["water_heater"])
        if (std::find(burning.begin(), burning.end(), h.id) != burning.end()) add("gas", squarePath(meter->position, h.position, z0), meter->id, h.id);
    } else if (!burning.empty()) {
      out.notes.push_back("給湯器はガスですが、ガスメーターが無いので、ガスの案を作りませんでした");
    }
  }
  // The electricity: the service point to the meter, the meter to each board, at the board's storey's FL+2,400.
  if (wanted("power")) {
    const Modeler::DeviceInfo* service = first("service_point");
    const Modeler::DeviceInfo* meter = first("power_meter");
    const auto cableZ = [&](const gp_Pnt& p) { return floors[static_cast<std::size_t>(storeyIndex(floors, p.Z()))].second + 2400.0; };
    if (service && meter) add("power", squarePath(service->position, meter->position, meter->position.Z()), service->id, meter->id);
    const Modeler::DeviceInfo* from = meter ? meter : service;
    if (from)
      for (const Modeler::DeviceInfo& b : byKind["distribution_board"])
        add("power", squarePath(from->position, b.position, cableZ(b.position)), from->id, b.id);
  }
  if (drainSize.chosen && std::any_of(out.runs.begin(), out.runs.end(), [](const PipeRunInput& r) { return r.system == "drain"; }))
    out.notes.push_back("排水管の太さは、使用材料の屋内の行にある中でいちばん太い " + drainSize.size + " にしました。細い管でよい所は経路ごとに直します");
  out.notes.push_back("案は軸にそろえた折れ線（先に X、次に Y）。梁・土台・基礎・壁は避けていません。経路にした後に、当たる所を設備図・設備の点検・経路のプロパティに出します");
  out.notes.push_back("案は水平（勾配なし）。排水の勾配は人が入れます（経路を選んでプロパティ、または set_pipe_run の slope）");
  return out;
}

Result<std::vector<ObjectId>> applyPipeRoutes(Modeler& modeler, const RouteProposal& proposal) {
  using R = Result<std::vector<ObjectId>>;
  // The pipe from the main to the meter and the valve ("service") is proposed with the water, so it goes with it.
  const auto asked = [&](const std::string& system) {
    const auto& s = proposal.systems;
    const auto has = [&](const std::string& w) { return std::find(s.begin(), s.end(), w) != s.end(); };
    return s.empty() || has(system) || (system == "service" && has("water"));
  };
  std::vector<ObjectId> old;
  for (const PipeRun& r : pipeRunsIn(modeler.document()))
    if (r.proposed && asked(r.system)) old.push_back(r.id);
  modeler.history().beginGroup("Pipe Routes");
  if (!old.empty())
    if (const Status ok = modeler.remove(old); !ok) {
      modeler.history().abortGroup();
      return R::failure(ok.message());
    }
  std::vector<ObjectId> made;
  for (const PipeRunInput& r : proposal.runs) {
    const auto id = addPipeRun(modeler, r);
    if (!id) {
      modeler.history().abortGroup();
      return R::failure(id.error());
    }
    made.push_back(id.value());
  }
  modeler.history().endGroup();
  return R(made);
}

// ---- the drain's calculation

DrainBasis drainBasisOf(const Document& document) { return plumbingOf(document).drainBasis; }

Status setDrainBasis(Modeler& modeler, const DrainBasis& basis) {
  PlumbingData d = plumbingOf(modeler.document());
  d.drainBasis = basis;
  std::sort(d.drainBasis.slopes.begin(), d.drainBasis.slopes.end(),
            [](const DrainSlopeRule& a, const DrainSlopeRule& b) { return a.maxDiameter < b.maxDiameter; });
  return modeler.setPlumbing(plumbingToJson(d), "Drain Basis");
}

std::vector<DrainCalcRow> drainCalculation(const Document& document) {
  std::vector<DrainCalcRow> out;
  const DrainBasis basis = drainBasisOf(document);
  const auto ends = endPoints(document);
  const auto floors = floorsOf(document);
  const PlumbingSystem system = plumbingSystem(document);
  std::map<std::string, std::string> parent, label;
  for (const SystemNode& n : system.drain) parent[n.id] = n.parent, label[n.id] = n.label;
  std::set<std::string> fixtureIds;
  for (const FixtureInfo& f : fixturesIn(document)) fixtureIds.insert(f.id);
  for (const PipeRun& r : pipeRunsIn(document)) {
    if (r.system != "drain") continue;
    DrainCalcRow row;
    row.run = r.id;
    row.section = endName(ends, r.from) + " → " + endName(ends, r.to);
    if (!r.points.empty()) {
      // base500 (drawreview7, 例題K): the storey its level-going part lies under the floor of, not the one its top starts in (the stack's own
      // run, from the 2nd storey's pipe down to the ます, was told as the 2nd storey's).
      constexpr double kUnderFloor = 500.0;
      double z = r.points.front().Z();
      for (std::size_t i = 1; i < r.points.size(); ++i)
        if (std::hypot(r.points[i].X() - r.points[i - 1].X(), r.points[i].Y() - r.points[i - 1].Y()) >= 1.0) {
          z = std::min(z, r.points[i].Z() + kUnderFloor);
          break;
        }
      row.level = floors[static_cast<std::size_t>(storeyIndex(floors, z))].first;
    }
    row.size = r.size;
    row.slope = r.slope;
    row.diameter = diameterOf(r.size);
    row.slopeGiven = slopeOf(r.slope);
    // The fall along the line's level-going parts only (a drop straight down from a fixture to under the floor is not
    // the pipe's slope).
    double fall = 0, along = 0;
    for (std::size_t i = 1; i < r.points.size(); ++i) {
      const double h = std::hypot(r.points[i].X() - r.points[i - 1].X(), r.points[i].Y() - r.points[i - 1].Y());
      if (h < 1.0) continue;
      along += h;
      fall += r.points[i - 1].Z() - r.points[i].Z();
    }
    if (std::abs(fall) > 1.0 && along > 1.0) row.slopeDrawn = std::abs(fall) / along;
    // The fixtures that drain through it: its upstream end and everything that drains into that.
    const std::string start = fixtureIds.count(r.from) ? r.from + "#drain" : r.from;
    std::vector<std::string> names;
    for (const auto& [id, p] : parent) {
      if (id.size() < 6 || id.compare(id.size() - 6, 6, "#drain") != 0) continue;
      for (std::string at = id; !at.empty(); at = parent.count(at) ? parent[at] : std::string())
        if (at == start) {
          names.push_back(label[id]);
          break;
        }
    }
    row.fixtures = static_cast<int>(names.size());
    for (const std::string& n : names) row.fixtureNames += (row.fixtureNames.empty() ? "" : "、") + n.substr(0, n.find("（"));
    const std::optional<double> slope = row.slopeGiven ? row.slopeGiven : row.slopeDrawn;
    if (basis.slopes.empty()) {
      row.state = "未評価";
      row.details = "算出の基準が未入力（令第129条の2の4・昭50建告第1597号に管径・勾配の数値は無い）";
    } else if (!row.diameter) {
      row.state = "未入力", row.details = "管径が未入力";
    } else if (!slope) {
      row.state = "未入力", row.details = "勾配が未入力（入力も、線の落差も無い）";
    } else {
      const DrainSlopeRule* rule = nullptr;
      for (const DrainSlopeRule& s : basis.slopes)
        if (*row.diameter <= s.maxDiameter + 1e-9) {
          rule = &s;
          break;
        }
      if (!rule) {
        row.state = "未評価", row.details = "管径が基準の表の範囲外";
      } else {
        row.required = rule->minSlope;
        const double need = *slopeOf(rule->minSlope);
        row.state = *slope + 1e-12 >= need ? "入力した基準の値内" : "入力した基準より緩い";
        row.details = "勾配 " + slopeText(*slope) + "（" + (row.slopeGiven ? "入力" : "線の落差") + "）／基準 " + rule->minSlope + " 以上";
      }
    }
    out.push_back(std::move(row));
  }
  return out;
}

draw::Table drainCalculationTable(const Document& document) {
  draw::Table t;
  t.title = kDrainCalcTitle;
  t.headers = {"区間", "階", "管径", "勾配（入力）", "勾配（線の落差）", "流す器具", "基準の最小勾配", "状態"};
  for (const DrainCalcRow& r : drainCalculation(document))
    t.rows.push_back({r.section, r.level.empty() ? "―" : r.level, r.size.empty() ? "未入力" : r.size,
                      r.slope.empty() ? "未入力" : r.slope, r.slopeDrawn ? slopeText(*r.slopeDrawn) : "―",
                      r.fixtures > 0 ? std::to_string(r.fixtures) + "（" + r.fixtureNames + "）" : "―",
                      r.required.empty() ? "―" : r.required, r.state});
  if (t.rows.empty()) t.rows.push_back({"屋内の排水の経路が未入力", "―", "―", "―", "―", "―", "―", "未入力"});
  // Lane auditfix2 (審査の目 B-15): the outdoor 汚水管 of the 配置図 (their size and slope are given there, not here again).
  for (const DrainageRoute& r : siteDrainageOf(document).routes)
    if ((r.kind == "sewage" || r.kind == "combined") && (!r.pipe.empty() || !r.slope.empty()))
      t.notes.push_back("屋外（配置図）：" + drainageRouteName(r.kind) + (r.pipe.empty() ? "" : " " + r.pipe) + "　勾配 " + (r.slope.empty() ? std::string("未入力") : r.slope));
  const DrainBasis basis = drainBasisOf(document);
  t.notes.push_back("令第129条の2の4 第3項 第一号：排出すべき雨水又は汚水の量及び水質に応じ有効な容量、傾斜及び材質を有すること"
                    "（e-Gov、2026-12-17 確認）。数値は政令に無い。");
  t.notes.push_back("昭50建告第1597号 第2（国土交通省掲載の告示、平成22年国土交通省告示第243号までの改正、2026-12-17 読み）："
                    "排水管の管径・勾配の数値は無い。第2第三号ニ：排水トラップの深さは 5 cm 以上 10 cm 以下（阻集器を兼ねる物は 5 cm 以上）"
                    "（配管設備の仕様書「排水トラップの深さ…」の項で示す）。");
  t.notes.push_back("同 第三（適用の特例）：別表第一（い）欄の用途以外の用途で、階数 2 以下かつ延べ面積 500 m² 以下の建築物は、第一"
                    "（第一号ロを除く）並びに第二第三号イ及び第四号を適用しない（当てはまるかは設計者が確かめる）。");
  t.notes.push_back(basis.slopes.empty()
                        ? std::string("算出の基準（管径ごとの最小勾配）：未入力。人が採る基準（自治体の排水設備の指針など）と資料を入れると、各区間を比べる。")
                        : "算出の基準：" + basis.name + "（" + basis.source + "）。管径ごとの最小勾配と比べた。容量（器具の数）は流す器具を示すだけで、比べていない。");
  t.notes.push_back("状態は入力した基準と比べた結果で、審査の合否ではありません。");
  return t;
}

std::string pipeRunsJson(const Document& document) {
  json runs = json::array();
  for (const PipeRun& r : pipeRunsIn(document)) {
    json pts = json::array();
    for (const gp_Pnt& p : r.points) pts.push_back({p.X(), p.Y(), p.Z()});
    runs.push_back({{"id", r.id}, {"system", r.system}, {"label", runSystemLabel(r.system)}, {"size", r.size}, {"place", r.place},
                    {"slope", r.slope}, {"note", r.note}, {"from", r.from}, {"to", r.to}, {"proposed", r.proposed},
                    {"points", pts}, {"length_mm", std::round(r.length)}, {"drop_mm", std::round(r.drop)}, {"sleeve", r.sleeve}, {"sleeve_bars", r.sleeveBars}});
  }
  json calc = json::array();
  for (const DrainCalcRow& c : drainCalculation(document))
    calc.push_back({{"run", c.run}, {"section", c.section}, {"level", c.level}, {"size", c.size}, {"slope", c.slope},
                    {"slope_drawn", c.slopeDrawn ? json(slopeText(*c.slopeDrawn)) : json(nullptr)}, {"fixtures", c.fixtures},
                    {"required", c.required}, {"state", c.state}, {"details", c.details}});
  const DrainBasis b = drainBasisOf(document);
  json slopes = json::array();
  for (const DrainSlopeRule& s : b.slopes) slopes.push_back({{"max_diameter", s.maxDiameter}, {"min_slope", s.minSlope}});
  json systems = json::array();
  for (const auto& [key, label] : runSystems()) systems.push_back({{"key", key}, {"label", label}});
  json clashes = json::array();  // lane detailrest3
  for (const PipeClash& c : pipeClashes(document))
    clashes.push_back({{"number", c.number}, {"run", c.run}, {"kind", c.kind}, {"member", c.member.empty() ? json(nullptr) : json(c.member)}, {"pipe", c.pipe},
                       {"way", c.way}, {"what", c.memberWords}, {"place", c.place}, {"height", c.height}, {"to_decide", c.decide}, {"sleeve", c.sleeve.empty() ? json(nullptr) : json(c.sleeve)}, {"sleeve_given", c.sleeveGiven},
                       {"at", {c.at.X(), c.at.Y(), c.at.Z()}}, {"inside_mm", std::round(c.inside)}, {"size_given", c.sized}});
  return json{{"runs", runs}, {"clashes", clashes}, {"drain_calculation", calc},
              {"drain_basis", {{"name", b.name}, {"source", b.source}, {"slopes", slopes}}}, {"systems", systems}}
      .dump();
}

std::string routeProposalJson(const RouteProposal& p) {
  json runs = json::array();
  for (const PipeRunInput& r : p.runs) {
    json pts = json::array();
    for (const gp_Pnt& q : r.points) pts.push_back({q.X(), q.Y(), q.Z()});
    runs.push_back({{"system", r.system}, {"from", r.from}, {"to", r.to}, {"size", r.size}, {"points", pts}});
  }
  return json{{"runs", runs}, {"notes", p.notes}}.dump();
}

}  // namespace sbr::doc
