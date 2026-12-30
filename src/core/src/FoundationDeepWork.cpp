// Lane digdetail1: the rebar and the earth of the places a foundation is dug down. See sbr/doc/FoundationDeepWork.h.
#include "sbr/doc/FoundationDeepWork.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>

#include <BRep_Tool.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepLib.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Solid.hxx>

#include "GroundWork.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/FoundationStepPassage.h"  // lane stepcrawl1
#include "sbr/doc/SpecInputs.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

void require(bool ok, const std::string& words) {
  if (!ok) throw std::runtime_error(words);
}
std::string whole(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
std::string decimals(double v, int n) {
  char text[48];
  std::snprintf(text, sizeof text, "%.*f", n, std::abs(v) < 0.5 * std::pow(10.0, -n) ? 0.0 : v);
  return text;
}
std::string plain(double v) {  // 0.5, 1, 1.25
  std::string s = decimals(v, 3);
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}

// ---- the inputs ------------------------------------------------------------------------------------------------------
void only(const json& j, const std::set<std::string>& names, const std::string& what) {
  require(j.is_object(), what + "は {…} で指定します");
  for (const auto& [k, v] : j.items()) {
    (void)v;
    require(names.count(k) > 0, what + "の不明な項目: " + k);
  }
}
double within(const json& v, double low, double high, const std::string& what) {
  require(v.is_number() && std::isfinite(v.get<double>()) && v.get<double>() >= low && v.get<double>() <= high,
          what + "は " + plain(low) + "〜" + plain(high) + " の数です");
  return v.get<double>();
}
std::string barName(const json& j, const std::string& what) {
  require(j.contains("bar") && j.at("bar").is_string(), what + "の鉄筋（bar：\"D13\" や \"φ9\"）を指定します");
  const auto b = parseRebarBar(j.at("bar").get<std::string>());
  require(b.has_value(), what + "の鉄筋は \"D13\"（異形鉄筋）や \"φ9\"（丸鋼）の形で書きます: " + j.at("bar").get<std::string>());
  return b->text;
}
bool present(const json& j, const char* key) { return j.is_object() && j.contains(key) && !j.at(key).is_null(); }
}  // namespace

json normalizeDeepWork(const json& given, bool mat) {
  if (given.is_null()) return json();
  only(given, {"work_space_mm", "bank", "wall", "haunch", "anchorage", "source"}, "掘り下げた所の入力（deep_work）");
  json out = json::object();
  if (present(given, "work_space_mm")) out["work_space_mm"] = within(given.at("work_space_mm"), 0, 3000, "余掘りの幅（work_space_mm、mm）");
  if (present(given, "bank")) out["bank"] = within(given.at("bank"), 0, 5, "法の勾配（bank、高さ 1 に対する水平）");
  if (present(given, "anchorage")) out["anchorage"] = within(given.at("anchorage"), 1, 200, "定着の長さ（anchorage、径の倍数）");
  const auto pitched = [](const json& j, const std::string& what) {
    only(j, {"bar", "pitch"}, what);
    require(j.contains("pitch"), what + "の間隔（pitch mm）を指定します");
    return json{{"bar", barName(j, what)}, {"pitch", within(j.at("pitch"), 10, 2000, what + "の間隔（pitch mm）")}};
  };
  if (present(given, "wall")) {
    const json& w = given.at("wall");
    only(w, {"vertical", "horizontal", "layers"}, "段差の壁の配筋（wall）");
    json own = json::object();
    if (present(w, "vertical")) {
      if (w.at("vertical").is_string()) {
        require(w.at("vertical") == "stem", "段差の壁の縦筋（vertical）は {bar, pitch} か \"stem\"（立上りの縦筋と同じ）です");
        own["vertical"] = "stem";
      } else own["vertical"] = pitched(w.at("vertical"), "段差の壁の縦筋");
    }
    if (present(w, "horizontal")) {
      const json& h = w.at("horizontal");
      const std::string what = "段差の壁の横筋";
      only(h, {"bar", "pitch", "count"}, what);
      require(present(h, "pitch") != present(h, "count"), what + "は間隔（pitch mm）か段数（count）のどちらか一つを指定します（替える時は、前の方を null にします）");
      if (present(h, "count")) {
        require(h.at("count").is_number_integer() && h.at("count").get<int>() >= 1 && h.at("count").get<int>() <= 50, what + "の段数は 1〜50 です");
        own["horizontal"] = {{"bar", barName(h, what)}, {"count", h.at("count").get<int>()}};
      } else own["horizontal"] = {{"bar", barName(h, what)}, {"pitch", within(h.at("pitch"), 10, 2000, what + "の間隔（pitch mm）")}};
    }
    if (present(w, "layers")) {
      require(w.at("layers").is_number_integer() && (w.at("layers") == 1 || w.at("layers") == 2), "段差の壁の配筋の列（layers）は 1（シングル）か 2（ダブル）です");
      own["layers"] = w.at("layers").get<int>();
    }
    if (!own.empty()) out["wall"] = own;
  }
  if (present(given, "haunch")) {
    require(mat, "布基礎の斜めの打ち増しは底盤の所だけなので、斜め筋（haunch）はまだ数えられません。図の注か特記仕様書に書きます");
    out["haunch"] = pitched(given.at("haunch"), "斜めの打ち増しの斜め筋");
  }
  if (present(given, "source")) {
    require(given.at("source").is_string() && given.at("source").get<std::string>().size() <= 600, "source（値の出どころ）は 200 字までの文字列です");
    if (!given.at("source").get<std::string>().empty()) out["source"] = given.at("source");
  }
  return out.empty() ? json() : out;
}

namespace {
// ---- the plan as made ------------------------------------------------------------------------------------------------
struct P2 {
  double x = 0, y = 0;
};
P2 operator+(P2 a, P2 b) { return {a.x + b.x, a.y + b.y}; }
P2 operator-(P2 a, P2 b) { return {a.x - b.x, a.y - b.y}; }
P2 operator*(P2 a, double k) { return {a.x * k, a.y * k}; }
double dot(P2 a, P2 b) { return a.x * b.x + a.y * b.y; }
double cross(P2 a, P2 b) { return a.x * b.y - a.y * b.x; }
double length(P2 a) { return std::hypot(a.x, a.y); }
double twice(const std::vector<P2>& p) {
  double a = 0;
  for (std::size_t i = 0; i < p.size(); ++i) a += cross(p[i], p[(i + 1) % p.size()]);
  return a;
}
double away(const std::vector<P2>& loop, P2 p) {
  double best = 1e300;
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const P2 a = loop[i], d = loop[(i + 1) % loop.size()] - a;
    const double l2 = dot(d, d);
    if (l2 < 1e-9) continue;
    best = std::min(best, length(p - a - d * std::clamp(dot(p - a, d) / l2, 0.0, 1.0)));
  }
  return best;
}
bool holds(const std::vector<P2>& loop, P2 p) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].y > p.y) != (loop[j].y > p.y) && p.x < (loop[j].x - loop[i].x) * (p.y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x) in = !in;
  return in;
}
struct Side {  // of an outline taken counter-clockwise: the outside is on its right
  P2 a, b;
  bool outer = false;  // the house's own outside
  P2 along() const { return (b - a) * (1.0 / length(b - a)); }
  P2 out() const { const P2 u = along(); return {u.y, -u.x}; }
};
struct Place {
  DeepFoundation deep;
  std::vector<P2> outline;
  std::vector<Side> sides;
};
struct Plan {
  const Object* root = nullptr;
  json in, work, rebar;
  bool mat = false, known = false;  // `known`: the house's outline and the sills' lines are in the record
  double base = 0, thick = 0;       // the usual slab's (footing's) top and thickness
  double stem = 0, inner = 0;       // widths
  double edgeW = 0, edgeD = 0, beamW = 0, beamD = 0;
  std::vector<P2> house;
  std::vector<std::pair<P2, P2>> lines;
  std::vector<Place> places;  // the deepest first, as they were made: where two meet at one stem, the first has it
  double wideOf(bool outer) const {  // half of what is under the stem
    const double s = (outer ? stem : inner) / 2;
    if (!mat) return in.value("footing_width", 450.0) / 2;
    return outer ? (edgeD > 0 ? std::max(edgeW / 2, s) : s) : (beamD > 0 ? std::max(beamW / 2, s) : s);
  }
};
// Where the lines a and b, each moved to its own right by da and db, meet; on one line (or nearly): the end of `a`, moved.
P2 meet(const Side& a, double da, const Side& b, double db, bool endOfA) {
  const P2 pa = a.b + a.out() * da, pb = b.a + b.out() * db, u = a.along(), v = b.along();
  const double c = cross(u, v);
  if (std::abs(c) < 1e-6) return endOfA ? pa : pb;
  return pa + u * (cross(pb - pa, v) / c);
}
// The outline with each side moved outwards by its own distance; a jog where two sides on one line have different ones.
std::vector<P2> movedLoop(const std::vector<Side>& sides, const std::function<double(const Side&)>& by) {
  std::vector<P2> out;
  for (std::size_t i = 0; i < sides.size(); ++i) {
    const Side &p = sides[(i + sides.size() - 1) % sides.size()], &q = sides[i];
    const P2 a = meet(p, by(p), q, by(q), true), b = meet(p, by(p), q, by(q), false);
    out.push_back(a);
    if (length(a - b) > 1e-6) out.push_back(b);
  }
  return out;
}
std::vector<P2> loopOf(const json& points) {
  std::vector<P2> out;
  if (points.is_array())
    for (const auto& p : points)
      if (p.is_array() && p.size() >= 2) out.push_back({p[0].get<double>(), p[1].get<double>()});
  if (twice(out) < 0) std::reverse(out.begin(), out.end());
  return out;
}
std::optional<Plan> planOf(const Document& document, const ObjectId& id) {
  const Object* root = document.find(id);
  if (!root) return std::nullopt;
  const auto stored = root->attributes.find("foundation_plan");
  if (stored == root->attributes.end()) return std::nullopt;
  const json m = json::parse(stored->second, nullptr, false);
  if (!m.is_object() || !m.contains("inputs") || !m.contains("deep_zones")) return std::nullopt;
  Plan p;
  p.root = root;
  p.in = m.at("inputs");
  p.work = p.in.value("deep_work", json::object());
  p.rebar = p.in.value("rebar", json::object());
  p.mat = p.in.value("type", std::string("strip")) == "mat";
  p.stem = p.in.value("stem_width", 150.0), p.inner = p.in.value("inner_stem_width", p.stem);
  p.thick = p.mat ? p.in.value("slab_thickness", 150.0) : p.in.value("footing_thickness", 150.0);
  p.edgeW = p.in.value("edge_width", 300.0), p.edgeD = p.mat ? p.in.value("edge_depth", 150.0) : 0.0;
  p.beamW = p.in.value("inner_width", 300.0), p.beamD = p.mat ? p.in.value("inner_depth", 0.0) : 0.0;
  if (m.contains("deep_from")) {
    p.house = loopOf(m.at("deep_from").value("outline", json::array()));
    for (const auto& l : m.at("deep_from").value("lines", json::array()))
      if (l.is_array() && l.size() == 4) p.lines.push_back({{l[0].get<double>(), l[1].get<double>()}, {l[2].get<double>(), l[3].get<double>()}});
    p.known = p.house.size() >= 3;
    // As recorded it goes along the stems' outer faces: here along their centre lines, as the places' own.
    std::vector<Side> faces;
    for (std::size_t i = 0; i < p.house.size(); ++i)
      if (const P2 next = p.house[(i + 1) % p.house.size()]; length(next - p.house[i]) > 1) faces.push_back({p.house[i], next, true});
    p.house = movedLoop(faces, [&](const Side&) { return -p.stem / 2; });
  }
  for (const DeepFoundation& d : deepFoundations(document)) {
    if (d.plan != id) continue;
    Place place;
    place.deep = d;
    for (const gp_Pnt& c : d.outline) place.outline.push_back({c.X(), c.Y()});
    if (twice(place.outline) < 0) std::reverse(place.outline.begin(), place.outline.end());
    if (place.outline.size() < 3) continue;
    p.base = d.baseZ + d.depth;
    p.places.push_back(std::move(place));
  }
  if (p.places.empty()) return std::nullopt;
  std::stable_sort(p.places.begin(), p.places.end(), [](const Place& a, const Place& b) { return a.deep.baseZ < b.deep.baseZ; });
  for (Place& place : p.places) {
    const std::size_t n = place.outline.size();
    for (std::size_t i = 0; i < n; ++i) {
      const P2 a = place.outline[i], b = place.outline[(i + 1) % n];
      const double len = length(b - a);
      if (len < 1) continue;
      const P2 u = (b - a) * (1 / len), o{u.y, -u.x};
      std::vector<double> stops{0.0, len};
      for (const P2& c : p.house)  // the house's outline leaves this line here
        if (const double t = dot(c - a, u); std::abs(cross(c - a, u)) <= p.stem / 2 + 2 && t > p.stem && t < len - p.stem) stops.push_back(t);
      std::sort(stops.begin(), stops.end());
      const std::size_t first = place.sides.size();
      for (std::size_t k = 0; k + 1 < stops.size(); ++k) {
        if (stops[k + 1] - stops[k] < 1) continue;
        const bool outer = p.known && !holds(p.house, a + u * ((stops[k] + stops[k + 1]) / 2) + o * (p.stem / 2 + 1));
        if (place.sides.size() > first && place.sides.back().outer == outer) place.sides.back().b = a + u * stops[k + 1];
        else place.sides.push_back({a + u * stops[k], a + u * stops[k + 1], outer});
      }
    }
  }
  return p;
}
std::string nameOf(const DeepFoundation& d) { return d.roomName.empty() ? "掘り下げ " + std::to_string(d.no) : "「" + d.roomName + "」の下"; }

// ---- the bars --------------------------------------------------------------------------------------------------------
struct Run {
  P2 a, b;
};
bool onLine(const Side& s, P2 p, double tolerance) {
  const P2 u = s.along();
  const double t = dot(p - s.a, u);
  return std::abs(cross(p - s.a, u)) < tolerance && t > -tolerance && t < length(s.b - s.a) + tolerance;
}
// The stretches of a side where another place lies beyond it, with that place's index (-1: none).
std::vector<std::pair<Run, int>> stretches(const Plan& plan, std::size_t own, const Side& s) {
  const P2 u = s.along(), o = s.out();
  const double len = length(s.b - s.a);
  std::vector<double> stops{0.0, len};
  for (std::size_t k = 0; k < plan.places.size(); ++k)
    if (k != own)
      for (const P2& c : plan.places[k].outline)
        if (const double t = dot(c - s.a, u); std::abs(cross(c - s.a, u)) < 5 && t > 1 && t < len - 1) stops.push_back(t);
  std::sort(stops.begin(), stops.end());
  std::vector<std::pair<Run, int>> out;
  for (std::size_t i = 0; i + 1 < stops.size(); ++i) {
    if (stops[i + 1] - stops[i] < 1) continue;
    const P2 at = s.a + u * ((stops[i] + stops[i + 1]) / 2) + o * 10.0;
    int beyond = -1;
    for (std::size_t k = 0; k < plan.places.size() && beyond < 0; ++k)
      if (k != own && holds(plan.places[k].outline, at)) beyond = static_cast<int>(k);
    if (!out.empty() && out.back().second == beyond) out.back().first.b = s.a + u * stops[i + 1];
    else out.push_back({{s.a + u * stops[i], s.a + u * stops[i + 1]}, beyond});
  }
  return out;
}
// The step's walls of a place, on the stems' centre lines: round it (a wall two places share is the deeper one's) and the stems
// that cross it, parted where another ends on them.
struct Walls {
  std::vector<Run> runs;
  std::vector<P2> nodes;  // the corners and the crossings, each once; those on a deeper place's wall are its
  double total() const {
    double l = 0;
    for (const Run& r : runs) l += length(r.b - r.a);
    return l;
  }
};
Walls wallsOf(const Plan& plan, std::size_t own) {
  const Place& place = plan.places[own];
  std::vector<Run> all;
  for (const Side& s : place.sides)
    for (const auto& [run, beyond] : stretches(plan, own, s)) {
      if (beyond >= 0 && beyond < static_cast<int>(own)) continue;
      // One wall with the last when it only goes on (an outside part, then an inside one).
      if (!all.empty() && length(all.back().b - run.a) < 1 && std::abs(cross(run.b - run.a, all.back().b - all.back().a)) < 1e-6 * length(run.b - run.a) * length(all.back().b - all.back().a))
        all.back().b = run.b;
      else all.push_back(run);
    }
  std::vector<Run> across;
  for (const auto& [a, b] : plan.lines) {
    const double len = length(b - a);
    if (len < 1) continue;
    const P2 u = (b - a) * (1 / len);
    std::vector<double> stops{0.0, len};
    for (const Side& s : place.sides) {
      const double c = cross(u, s.along());
      if (std::abs(c) < 1e-6) continue;
      const double t = cross(s.a - a, s.along()) / c;
      // (a sill cut at the face of the one it meets ends within half a stem of its line)
      if (t <= -plan.stem || t >= len + plan.stem || !onLine(s, a + u * t, 1)) continue;
      (std::abs(t) < plan.stem ? stops[0] : std::abs(t - len) < plan.stem ? stops[1] : stops.emplace_back()) = t;
    }
    std::sort(stops.begin(), stops.end());
    for (std::size_t i = 0; i + 1 < stops.size(); ++i) {
      if (stops[i + 1] - stops[i] < plan.stem) continue;
      const P2 mid = a + u * ((stops[i] + stops[i + 1]) / 2);
      if (!holds(place.outline, mid) || away(place.outline, mid) < plan.inner / 2 + 1) continue;
      const Run r{a + u * stops[i], a + u * stops[i + 1]};
      const auto same = [&](const Run& q) { return std::abs(cross(r.a - q.a, u)) < 5 && std::abs(cross(q.b - q.a, u)) < 1; };
      Run* on = nullptr;  // sills end to end are one stem
      for (Run& q : across)
        if (!on && same(q) && std::min({length(q.a - r.a), length(q.a - r.b), length(q.b - r.a), length(q.b - r.b)}) < plan.stem) on = &q;
      if (!on) { across.push_back(r); continue; }
      std::vector<P2> ends{on->a, on->b, r.a, r.b};
      std::sort(ends.begin(), ends.end(), [&](P2 p, P2 q) { return dot(p, u) < dot(q, u); });
      *on = {ends.front(), ends.back()};
    }
  }
  // A crossing stem that ends on another crossing one, within half a stem: on its line.
  for (Run& r : across)
    for (const Run& q : across) {
      if (&r == &q) continue;
      const Side line{q.a, q.b, false};
      const P2 u = (r.b - r.a) * (1 / length(r.b - r.a));
      const double c = cross(u, line.along());
      if (std::abs(c) < 1e-6) continue;
      const P2 at = r.a + u * (cross(q.a - r.a, line.along()) / c);
      if (!onLine(line, at, 1)) continue;
      if (length(at - r.a) < plan.stem) r.a = at;
      if (length(at - r.b) < plan.stem) r.b = at;
    }
  all.insert(all.end(), across.begin(), across.end());
  std::vector<P2> nodes;
  const auto add = [&](P2 p) {
    if (std::none_of(nodes.begin(), nodes.end(), [&](P2 q) { return length(p - q) < 2; })) nodes.push_back(p);
  };
  for (const Run& r : all) add(r.a), add(r.b);
  for (std::size_t i = 0; i < across.size(); ++i)  // two that cross
    for (std::size_t j = 0; j < i; ++j) {
      const P2 u = across[i].b - across[i].a, v = across[j].b - across[j].a;
      const double c = cross(u, v);
      if (std::abs(c) < 1e-6) continue;
      const double t = cross(across[j].a - across[i].a, v) / c, w = cross(across[j].a - across[i].a, u) / c;
      if (t > 0 && t < 1 && w > 0 && w < 1) add(across[i].a + u * t);
    }
  Walls out;
  for (const Run& r : all) {
    const double len = length(r.b - r.a);
    if (len < 1) continue;
    const P2 u = (r.b - r.a) * (1 / len);
    std::vector<double> stops{0.0, len};
    for (const P2& n : nodes)
      if (const double t = dot(n - r.a, u); std::abs(cross(n - r.a, u)) < 2 && t > 2 && t < len - 2) stops.push_back(t);
    std::sort(stops.begin(), stops.end());
    for (std::size_t i = 0; i + 1 < stops.size(); ++i) out.runs.push_back({r.a + u * stops[i], r.a + u * stops[i + 1]});
  }
  for (const P2& n : nodes) {
    bool deeper = false;
    for (std::size_t k = 0; k < own; ++k) deeper = deeper || away(plan.places[k].outline, n) < 2;
    if (!deeper) out.nodes.push_back(n);
  }
  return out;
}
int spaces(double len, double pitch) { return std::max(1, static_cast<int>(std::ceil(len / pitch - 1e-6))); }
// One bar at each corner and crossing, between them no wider than the pitch.
std::vector<P2> barPlaces(const Walls& w, double pitch) {
  std::vector<P2> out = w.nodes;
  for (const Run& r : w.runs)
    for (int k = 1, n = spaces(length(r.b - r.a), pitch); k < n; ++k) out.push_back(r.a + (r.b - r.a) * (static_cast<double>(k) / n));
  return out;
}
int alongWalls(const Walls& w, double pitch) { return static_cast<int>(barPlaces(w, pitch).size()); }
// Lane stepcrawl1: a 人通口 on one of these walls, and how many of the bars stand in its width.
bool onWalls(const Walls& w, const StepPassage& h) {
  return std::any_of(w.runs.begin(), w.runs.end(), [&](const Run& r) { return onLine({r.a, r.b, false}, {h.x, h.y}, 5) && std::abs(cross(r.b - r.a, {h.ax, h.ay})) < 1e-3 * length(r.b - r.a); });
}
int standingIn(const std::vector<P2>& bars, const StepPassage& h) {
  return static_cast<int>(std::count_if(bars.begin(), bars.end(), [&](P2 b) {
    const P2 v = b - P2{h.x, h.y}, u{h.ax, h.ay};
    return std::abs(cross(v, u)) < 5 && std::abs(dot(v, u)) < h.width / 2;
  }));
}
struct Bars {
  int count = 0;
  double total = 0, each = 0;  // mm; each 0: several lengths
};
// Bars along `u` over the outline, from `cover` inside its faces, no wider apart than the pitch.
Bars across(const std::vector<std::vector<P2>>& loops, P2 u, double pitch, double cover) {
  const P2 v{-u.y, u.x};
  double low = 1e300, high = -1e300;
  for (const auto& loop : loops)
    for (const P2& p : loop) low = std::min(low, dot(p, v)), high = std::max(high, dot(p, v));
  Bars out;
  low += cover, high -= cover;
  if (high < low) return out;
  const int n = high - low < 1 ? 0 : spaces(high - low, pitch);
  bool one = true;
  for (int k = 0; k <= n; ++k) {
    // (a line on a side of the outline is read a little to its inside)
    const double at = n ? low + (high - low) * k / n : low;
    std::vector<double> cuts;
    for (const auto& loop : loops) for (std::size_t i = 0; i < loop.size(); ++i) {
      const P2 a = loop[i], b = loop[(i + 1) % loop.size()];
      const double da = dot(a, v) - at - 1e-4, db = dot(b, v) - at - 1e-4;
      if ((da > 0) == (db > 0)) continue;
      cuts.push_back(dot(a, u) + (dot(b, u) - dot(a, u)) * da / (da - db));
    }
    std::sort(cuts.begin(), cuts.end());
    for (std::size_t i = 0; i + 1 < cuts.size(); i += 2) {
      const double len = cuts[i + 1] - cuts[i] - 2 * cover;
      if (len < 1) continue;
      one = one && (out.count == 0 || std::abs(len - out.each) < 0.5);
      out.each = len, out.total += len, ++out.count;
    }
  }
  if (!one) out.each = 0;
  return out;
}
// Lane stepcrawl1: places side by side with one depth have one slab: which they are, and the sides round all of them (loops; a
// hole's go the other way). One place, or sides that do not close: its own.
struct Slab {
  std::vector<std::size_t> places;
  std::vector<std::vector<Side>> loops;
};
Slab slabOf(const Plan& plan, std::size_t own) {
  Slab out{{own}, {plan.places[own].sides}};
  std::vector<std::size_t> all{own};
  const auto in = [&](std::size_t k) { return std::find(all.begin(), all.end(), k) != all.end(); };
  for (std::size_t i = 0; i < all.size(); ++i)
    for (const Side& s : plan.places[all[i]].sides)
      for (const auto& [run, beyond] : stretches(plan, all[i], s))
        if (beyond >= 0 && !in(static_cast<std::size_t>(beyond)) && std::abs(plan.places[static_cast<std::size_t>(beyond)].deep.baseZ - plan.places[own].deep.baseZ) < 0.5)
          all.push_back(static_cast<std::size_t>(beyond));
  if (all.size() < 2) return out;
  std::vector<Side> left;
  for (const std::size_t k : all)
    for (const Side& s : plan.places[k].sides)
      for (const auto& [run, beyond] : stretches(plan, k, s))
        if (beyond < 0 || !in(static_cast<std::size_t>(beyond))) left.push_back({run.a, run.b, s.outer});
  std::vector<std::vector<Side>> loops;
  while (!left.empty()) {
    std::vector<Side> loop{left.back()};
    left.pop_back();
    while (length(loop.back().b - loop.front().a) > 5) {
      const auto next = std::find_if(left.begin(), left.end(), [&](const Side& s) { return length(s.a - loop.back().b) <= 5; });
      if (next == left.end()) return out;
      const Side s = *next;
      left.erase(next);
      if (loop.back().outer == s.outer && std::abs(cross(loop.back().along(), s.along())) < 1e-6) loop.back().b = s.b;
      else loop.push_back(s);
    }
    if (loop.size() > 1 && loop.back().outer == loop.front().outer && std::abs(cross(loop.back().along(), loop.front().along())) < 1e-6) loop.front().a = loop.back().a, loop.pop_back();
    if (loop.size() < 3) return out;
    loops.push_back(std::move(loop));
  }
  std::sort(all.begin(), all.end(), [&](std::size_t a, std::size_t b) { return plan.places[a].deep.no < plan.places[b].deep.no; });
  return {all, loops};
}
std::string shown(const json& row) {  // D13@200 / 2-D13
  const std::string bar = row.value("bar", std::string());
  return row.contains("pitch") ? bar + "@" + plain(row.at("pitch").get<double>()) : bar;
}
double diameter(const json& row) {
  const auto b = parseRebarBar(row.value("bar", std::string()));
  return b ? b->dia : 0.0;
}
// The wall's vertical bars as given: of its own, or the stems' (without them: nothing).
json verticalOf(const Plan& p) {
  const json wall = p.work.value("wall", json::object());
  if (!wall.contains("vertical")) return json();
  if (wall.at("vertical").is_object()) return wall.at("vertical");
  const json stem = p.rebar.value("vertical", json());
  return stem.is_object() && stem.contains("bar") && stem.contains("pitch") ? json{{"bar", stem.at("bar")}, {"pitch", stem.at("pitch")}} : json();
}
std::optional<double> anchorageOf(const Plan& p) {
  if (p.work.contains("anchorage")) return p.work.at("anchorage").get<double>();
  if (p.rebar.is_object() && p.rebar.contains("anchorage") && p.rebar.at("anchorage").is_number()) return p.rebar.at("anchorage").get<double>();
  return std::nullopt;
}
std::optional<double> coverOf(const Plan& p) {
  return p.rebar.is_object() && p.rebar.contains("cover_base") ? std::optional<double>(p.rebar.at("cover_base").get<double>()) : std::nullopt;
}
constexpr const char* kAgain = "この基礎は前の版で作った物なので、基礎を作り直すと数えます";
constexpr const char* kUnjudged = "段差の壁が受ける土の圧力・強さ・打ち継ぎ・止水は未評価です。この表は、入力した鉄筋を並べて数えた量で、足りるかどうかを見たものではありません。";

// ---- the earth -------------------------------------------------------------------------------------------------------
gp_Pnt at(P2 p, double z) { return gp_Pnt(p.x, p.y, z); }
void face(BRepBuilderAPI_Sewing& sewing, const std::vector<gp_Pnt>& corners) {
  std::vector<gp_Pnt> own;
  for (const gp_Pnt& p : corners)
    if (own.empty() || own.back().Distance(p) > 1e-3) own.push_back(p);
  while (own.size() > 1 && own.front().Distance(own.back()) <= 1e-3) own.pop_back();
  if (own.size() < 3) return;
  gp_Vec turn;
  for (std::size_t i = 1; i + 1 < own.size(); ++i) turn += gp_Vec(own[0], own[i]).Crossed(gp_Vec(own[0], own[i + 1]));
  if (turn.Magnitude() < 1e-3) return;
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : own) wire.Add(p);
  wire.Close();
  BRepBuilderAPI_MakeFace made(wire.Wire(), true);
  if (!made.IsDone()) throw std::runtime_error("余掘りの面");
  sewing.Add(made.Face());
}
TopoDS_Shape solidOf(BRepBuilderAPI_Sewing& sewing) {
  sewing.Perform();
  for (TopExp_Explorer e(sewing.SewedShape(), TopAbs_SHELL); e.More(); e.Next()) {
    if (!BRep_Tool::IsClosed(e.Current())) break;  // an open one has no volume to be trusted
    TopoDS_Solid solid = BRepBuilderAPI_MakeSolid(TopoDS::Shell(e.Current())).Solid();
    BRepLib::OrientClosedSolid(solid);
    return solid;
  }
  throw std::runtime_error("余掘りの形");
}
TopoDS_Shape column(const std::vector<P2>& loop, double z0, double z1) {
  BRepBuilderAPI_MakePolygon wire;
  for (std::size_t i = 0; i < loop.size(); ++i)
    if (length(loop[i] - loop[(i + 1) % loop.size()]) > 1e-3) wire.Add(at(loop[i], z0));
  wire.Close();
  return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(wire.Wire(), true).Face(), gp_Vec(0, 0, z1 - z0)).Shape();
}
// What is dug outside each side of a loop from z0 up to z1: `room` mm at the bottom, `bank` more per mm of height. At a corner that
// stands out the two meet; at one that goes in each ends square on it (they lie in one another).
struct Bank {
  Side side;
  double room = 0, bank = 0;
};
std::vector<TopoDS_Shape> banks(const std::vector<Bank>& sides, double z0, double z1) {
  std::vector<TopoDS_Shape> out;
  const std::size_t n = sides.size();
  for (std::size_t i = 0; i < n; ++i) {
    const Bank &p = sides[(i + n - 1) % n], &s = sides[i], &q = sides[(i + 1) % n];
    const double h = z1 - z0;
    if (h < 1e-6 || s.room + s.bank * h < 1e-6 || length(s.side.b - s.side.a) < 1e-3) continue;
    const auto corner = [&](const Bank& a, const Bank& b, bool end, double up) {
      const Bank& own = end ? a : b;
      const double off = own.room + own.bank * up;
      const P2 square = (end ? own.side.b : own.side.a) + own.side.out() * off;
      if (cross(a.side.along(), b.side.along()) < 1e-6) return square;
      return meet(a.side, a.room + a.bank * up, b.side, b.room + b.bank * up, end);
    };
    const gp_Pnt a0 = at(s.side.a, z0), b0 = at(s.side.b, z0), a1 = at(s.side.a, z1), b1 = at(s.side.b, z1);
    const gp_Pnt c0 = at(corner(p, s, false, 0), z0), d0 = at(corner(s, q, true, 0), z0), c1 = at(corner(p, s, false, h), z1), d1 = at(corner(s, q, true, h), z1);
    BRepBuilderAPI_Sewing sewing(1e-3);
    face(sewing, {a0, b0, d0, c0});
    face(sewing, {a1, b1, d1, c1});
    face(sewing, {a0, b0, b1, a1});
    // (no room at the bottom: the foot of the bank is the side's own line, gone on past its ends)
    if (s.room < 1e-6) face(sewing, {c0, a0, b0, d0, d1, c1});
    else face(sewing, {c0, d0, d1, c1});
    face(sewing, {a0, c0, c1}), face(sewing, {a0, c1, a1});  // the ends need not be flat where the two sides differ
    face(sewing, {b0, d0, d1}), face(sewing, {b0, d1, b1});
    out.push_back(solidOf(sewing));
  }
  return out;
}
template <class Operation>
TopoDS_Shape combined(const std::vector<TopoDS_Shape>& arguments, const std::vector<TopoDS_Shape>& tools) {
  TopTools_ListOfShape first, second;
  for (const auto& s : arguments) first.Append(BRepBuilderAPI_Copy(s).Shape());
  for (const auto& s : tools) second.Append(BRepBuilderAPI_Copy(s).Shape());
  Operation op;
  op.SetArguments(first), op.SetTools(second);
  op.SetNonDestructive(true);
  op.SetFuzzyValue(1e-4);
  op.Build();
  if (!op.IsDone() || op.HasErrors()) throw std::runtime_error("余掘りの体積");
  return op.Shape();
}
// The volume of the parts, what lies in more than one of them once, without what the tools take. Part by part: many of them at
// once have come out of the kernel empty with no word of it. Each is checked: what is left and what is taken are the part.
double less(const std::vector<TopoDS_Shape>& parts, std::vector<TopoDS_Shape> tools) {
  double sum = 0;
  for (const TopoDS_Shape& part : parts) {
    const double all = geom::volume(part);
    double left = all;
    if (!tools.empty()) {
      left = geom::volume(combined<BRepAlgoAPI_Cut>({part}, tools));
      const double taken = geom::volume(combined<BRepAlgoAPI_Common>({part}, tools));
      if (left < -1e3 || taken < -1e3 || std::abs(left + taken - all) > 1e4 + 1e-6 * all) throw std::runtime_error("余掘りの体積が合いません");
    }
    sum += left;
    tools.push_back(part);
  }
  return sum;
}
// How much more is dug than for the usual foundation, mm3: the two pits built and taken from each other. `ground`: the GL (what is
// laid under the concrete makes every pit that much deeper: the same as a GL that much higher).
double dugMore(const Document& document, const Plan& plan, double room, double bank, double ground) {
  const double under = plan.base - plan.thick;
  const double usual = plan.mat ? under : plan.base;  // the ground inside the house, before
  double lowest = 1e300;
  for (const Place& p : plan.places) lowest = std::min(lowest, p.deep.baseZ - plan.thick);
  const double floor = lowest - std::max(plan.edgeD, plan.beamD) - 100, sky = std::max(ground, plan.base) + 100;
  std::vector<Side> outline;
  for (std::size_t i = 0; i < plan.house.size(); ++i)
    if (length(plan.house[(i + 1) % plan.house.size()] - plan.house[i]) > 1) outline.push_back({plan.house[i], plan.house[(i + 1) % plan.house.size()], true});
  const auto wide = [&](const Side& s) { return plan.wideOf(s.outer); };
  const auto widened = [&](const std::vector<Side>& sides) {
    std::vector<Side> out;
    for (std::size_t i = 0; i < sides.size(); ++i) {
      const Side &p = sides[(i + sides.size() - 1) % sides.size()], &s = sides[i], &q = sides[(i + 1) % sides.size()];
      out.push_back({meet(p, wide(p), s, wide(s), false), meet(s, wide(s), q, wide(q), true), s.outer});
    }
    return out;
  };
  const std::vector<P2> house = movedLoop(outline, wide);
  const TopoDS_Shape inside = column(house, floor, sky);

  // Inside the house: the places themselves; round them the room to work where the concrete goes down upright.
  std::vector<TopoDS_Shape> now, before{column(house, usual, sky)};
  for (const Object& o : document.objects()) {
    const auto owner = o.attributes.find("foundation_owner"), kind = o.attributes.find("kind");
    if (owner == o.attributes.end() || kind == o.attributes.end() || owner->second != plan.root->id || o.shape.IsNull()) continue;
    const bool band = kind->second == "foundation_edge_footing" || kind->second == "foundation_ground_beam" || kind->second == "foundation_footing";
    const TopoDS_Shape shape = document.worldShape(o);
    if (!isDeepPart(o)) {
      if (band) before.push_back(shape);
      continue;
    }
    now.push_back(shape);
    if (!band) continue;
    gp_Trsf up;  // where it was before the digging
    up.SetTranslation(gp_Vec(0, 0, json::parse(o.attributes.at(kFoundationDeepDepth), nullptr, false).get<double>()));
    before.push_back(BRepBuilderAPI_Transform(shape, up, true).Shape());
  }
  std::vector<TopoDS_Shape> work, outside;
  for (const Place& p : plan.places) {
    const double low = p.deep.baseZ, foot = low - plan.thick;
    now.push_back(column(movedLoop(p.sides, wide), plan.mat ? foot : low, usual));
    const std::vector<Side> sides = widened(p.sides);
    std::vector<Bank> in, out;
    for (const Side& s : sides) {
      const bool sloped = !s.outer && p.deep.slope > 0;
      // The end of an outside pit at a sloped side goes up with the slope of its concrete.
      out.push_back(sloped ? Bank{s, 0.0, p.deep.slope / p.deep.depth} : Bank{s, room, bank});
      in.push_back({s, !plan.mat || !sloped ? room : 0.0, !plan.mat || !sloped ? bank : 0.0});
    }
    if (ground > foot - plan.edgeD)
      for (auto& b : banks(out, foot - plan.edgeD, ground)) outside.push_back(std::move(b));
    std::vector<Bank> inner;
    for (Bank b : in) {
      if (b.side.outer) b.room = b.bank = 0;
      inner.push_back(b);
    }
    for (auto& b : banks(inner, foot - plan.beamD, usual)) work.push_back(std::move(b));
    if (!plan.mat)  // the usual footing had its own there
      for (auto& b : banks(inner, under, usual)) before.push_back(std::move(b));
  }
  for (const TopoDS_Shape& w : work) {  // (not past the outer walls: that is the pit's outside)
    const TopoDS_Shape in = combined<BRepAlgoAPI_Common>({w}, {inside});
    if (geom::volume(in) > 1e3) now.push_back(in);
  }
  double all = less(now, before);
  if (!outside.empty()) {
    std::vector<TopoDS_Shape> tools{inside};
    std::vector<Bank> usualBanks;
    for (const Side& s : widened(outline)) usualBanks.push_back({s, room, bank});
    if (ground > under - plan.edgeD)
      for (auto& b : banks(usualBanks, under - plan.edgeD, ground)) tools.push_back(std::move(b));
    all += less(outside, tools);
  }
  return all;
}

struct Layer {
  std::string name, words;
  std::optional<double> thickness;  // mm; 0: none is laid
};
Layer layerOf(const SpecInputs& inputs, const char* key, const char* name) {
  const auto it = inputs.items.find(key);
  Layer l{name, it == inputs.items.end() ? std::string() : it->second, std::nullopt};
  if (l.words.rfind("なし", 0) == 0 || l.words.rfind("無し", 0) == 0) l.thickness = 0.0;
  else if (!l.words.empty()) l.thickness = thicknessIn(l.words);
  return l;
}
std::vector<ObjectId> dugPlans(const Document& document) {
  std::vector<ObjectId> out;
  for (const DeepFoundation& d : deepFoundations(document))
    if (std::find(out.begin(), out.end(), d.plan) == out.end()) out.push_back(d.plan);
  return out;
}
double tenth(double v) { return std::round(std::round(v * 1e4) / 1e3) / 10; }  // the table's and the answer's one rounding: 40.15 is 40.2
constexpr const char* kByHand = "基礎の部品が手で直されています。基礎を作り直すと数えます";
constexpr const char* kAsPlanned = "基礎の部品が手で直されています。形どおりの根切り・残土・鉄筋の本数は、直す前の計画の数です。";
// Is a part of the foundation not as it was made (its shape or its place)?
bool changedByHand(const Document& document, const Object& root) {
  const json m = json::parse(root.attributes.at("foundation_plan"), nullptr, false);
  const json from = m.is_object() ? m.value("deep_from", json::object()) : json::object();
  if (!from.contains("parts")) return false;  // made before this was kept
  const json& made = from.at("parts");
  std::size_t found = 0;
  for (const Object& o : document.objects()) {
    const auto owner = o.attributes.find("foundation_owner");
    if (owner == o.attributes.end() || owner->second != root.id) continue;
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "foundation_pile") continue;
    const auto was = made.find(o.id);
    if (was == made.end() || o.shape.IsNull()) return true;
    ++found;
    const json now = deepPartMade(document.worldShape(o));
    if (now.size() != was->size()) return true;
    for (std::size_t k = 0; k < now.size(); ++k)  // 0.001 m³; 1 mm
      if (std::abs(now[k].get<double>() - (*was)[k].get<double>()) > (k == 0 ? 1e6 : 1.0)) return true;
  }
  return found != made.size();
}
std::string partly(const DeepEarth& e) { return e.missing.empty() ? std::string() : e.missing + "は未入力で、0 とした仮の量"; }
std::string earthShort(const DeepEarth& e) {
  if (!e.why.empty()) return "根切りの計・埋戻し 未評価（" + e.why + "）、残土 " + decimals(e.surplusM3, 2) + " m³（地山の量）";
  if (!e.digM3) return "余掘り・埋戻し 未入力（コンクリートの形どおり、余掘りを含まない）、残土 " + decimals(e.surplusM3, 2) + " m³（地山の量）";
  if (!e.missing.empty())
    return "根切りの計 " + decimals(*e.digM3, 2) + " m³、埋戻し " + decimals(*e.backfillM3, 2) + " m³（" + partly(e) + "）、残土 " + decimals(e.surplusM3, 2) + " m³（地山の量）";
  return "余掘り・法を入れた根切りの計 " + decimals(*e.digM3, 2) + " m³、埋戻し " + decimals(*e.backfillM3, 2) + " m³、残土 " + decimals(e.surplusM3, 2) + " m³（地山の量）";
}
}  // namespace

json deepPartMade(const TopoDS_Shape& shape) {
  if (shape.IsNull()) return json::array();
  std::array<double, 6> b{};
  geom::exactBounds(shape).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
  json out = json::array({std::round(geom::roughVolume(shape))});
  for (const double v : b) out.push_back(std::round(v * 100) / 100);
  return out;
}

std::vector<DeepBar> deepBars(const Document& document, const ObjectId& id) {
  std::vector<DeepBar> out;
  const auto plan = planOf(document, id);
  if (!plan) return out;
  const Plan& p = *plan;
  const auto anchorage = anchorageOf(p), cover = coverOf(p);
  const json wall = p.work.value("wall", json::object());
  std::vector<StepPassage> holes = stepPassages(document, id);  // lane stepcrawl1
  holes.erase(std::remove_if(holes.begin(), holes.end(), [](const StepPassage& h) { return !h.made; }), holes.end());
  const std::optional<double> coverStem = p.rebar.is_object() && p.rebar.contains("cover_stem") ? std::optional<double>(p.rebar.at("cover_stem").get<double>()) : std::nullopt;
  const double edge = coverStem.value_or(0.0);  // from the opening's edge to where a bar ends
  const std::string edgeWords = coverStem ? "かぶり " + plain(*coverStem) + " を引く" : std::string("立上りのかぶりは未入力で引いていない");
  for (std::size_t own = 0; own < p.places.size(); ++own) {
    const Place& place = p.places[own];
    const double depth = place.deep.depth;
    const auto row = [&](const std::string& part) {
      DeepBar b;
      b.zone = place.deep.no, b.place = nameOf(place.deep), b.part = part;
      return b;
    };
    const auto missing = [&](const std::string& part, const std::string& what) {
      DeepBar b = row(part);
      b.how = what;
      out.push_back(std::move(b));
    };
    const auto put = [&](const std::string& part, const json& bar, int count, double each, double total, const std::string& how) {
      DeepBar b = row(part);
      b.bar = shown(bar), b.count = count, b.eachMm = each, b.totalM = total / 1000, b.how = how, b.given = true;
      out.push_back(std::move(b));
    };
    const Walls walls = p.known ? wallsOf(p, own) : Walls{};
    const double round = walls.total();
    // The lowered slab, or the lowered footings: the plan's own bars.
    if (p.mat) {
      const json slab = p.rebar.value("slab", json());
      if (!slab.is_object()) missing("掘り下げた耐圧盤", "未入力：底盤の補強筋（配筋の入力）");
      else if (!cover) {
        missing("掘り下げた耐圧盤", "本数は未入力：底盤のかぶり厚さが無い");
        out.back().bar = shown(slab);
      } else if (!p.known) missing("掘り下げた耐圧盤", kAgain);
      else if (const Slab whole = slabOf(p, own); p.places[whole.places.front()].deep.no != place.deep.no) {  // lane stepcrawl1: counted once
        missing("掘り下げた耐圧盤", nameOf(p.places[whole.places.front()].deep) + "と続いた 1 枚の耐圧盤なので、そちらの行に入れた");
        out.back().bar = shown(slab);
      } else {
        std::vector<std::vector<P2>> loop;
        const Side* longest = nullptr;
        for (const auto& sides : whole.loops) {
          loop.push_back(movedLoop(sides, [&](const Side& s) { return (s.outer ? p.stem : p.inner) / 2; }));
          for (const Side& s : sides)
            if (!longest || length(s.b - s.a) > length(longest->b - longest->a) + 1) longest = &s;
        }
        std::string joined;
        for (const std::size_t k : whole.places) joined += (joined.empty() ? "" : "・") + nameOf(p.places[k].deep);
        const P2 u = longest->along();
        const int layers = slab.value("layers", 1);
        const auto lay = [&](const char* part, P2 way) {
          Bars b = across(loop, way, slab.at("pitch").get<double>(), *cover);
          put(part, slab, b.count * layers, b.each, b.total * layers,
              std::string("外の面からかぶり ") + plain(*cover) + " を引き、間隔以下で割る" + (layers == 2 ? "。上下 2 段" : "") + (b.each > 0 ? "" : "。長さは所ごとに違う") +
                  (whole.places.size() > 1 ? "。" + joined + "は同じ深さで続くので、1 枚の耐圧盤として数えた" : ""));
        };
        lay("掘り下げた耐圧盤・長い向き", u);
        if (slab.value("both_ways", false)) lay("掘り下げた耐圧盤・短い向き", {-u.y, u.x});
      }
    } else {
      const json footing = p.rebar.value("footing", json()), edge = p.rebar.value("footing_edge", json());
      const double width = p.in.value("footing_width", 450.0);
      if (!footing.is_object()) missing("掘り下げた底盤", "未入力：底盤の補強筋（配筋の入力）");
      else if (!cover) {
        missing("掘り下げた底盤", "本数は未入力：底盤のかぶり厚さが無い");
        out.back().bar = shown(footing);
      } else if (!p.known) missing("掘り下げた底盤", kAgain);
      else {
        const int n = alongWalls(walls, footing.at("pitch").get<double>());
        const double each = std::max(0.0, width - 2 * *cover);
        put("掘り下げた底盤", footing, n, each, n * each, "角・交わる所に 1 本、その間を間隔以下で割る。長さは底盤の幅 − かぶり×2");
      }
      if (!edge.is_object()) missing("掘り下げた底盤の両端の筋", "未入力：底盤の両端の鉄筋（配筋の入力）");
      else if (!p.known) missing("掘り下げた底盤の両端の筋", kAgain);
      else put("掘り下げた底盤の両端の筋", edge, 2, 0, 2 * round, "2 本 × 底盤の芯の長さ " + decimals(round / 1000, 2) + " m。重ね・定着は含まない");
    }
    // The main bar in the concrete under the walls: down with it.
    if (const json bottom = p.rebar.value("bottom", json()); !bottom.is_object()) missing("段差の壁の下の主筋", "未入力：立上りの下部の主筋（配筋の入力）");
    else if (!p.known) missing("段差の壁の下の主筋", kAgain);
    else {
      const int n = bottom.value("count", 1);
      put("段差の壁の下の主筋", bottom, n, 0, n * round, std::to_string(n) + " 本 × 壁の芯の長さ " + decimals(round / 1000, 2) + " m。重ね・定着は含まない");
    }
    // The step's walls: only what is given for them.
    const auto fixed = [&](const json& bar) { return anchorage ? *anchorage * diameter(bar) : 0.0; };
    const std::string fixedWords = anchorage ? "＋定着 " + plain(*anchorage) + "×径 を両端に" : "。定着は未入力（長さに入れていない）";
    const bool layered = wall.contains("layers");  // lane stepcrawl1: one row or two not given: no number of bars
    const int layers = wall.value("layers", 1);
    const auto open = [&](const std::string& part, const json& bar, int one, const std::string& how) {
      missing(part, "本数は未入力：段差の壁の配筋の列（シングル・ダブル）が無い。1 列なら " + std::to_string(one) + " 本（" + how + "）");
      out.back().bar = shown(bar), out.back().perLayer = one;
    };
    std::vector<const StepPassage*> through;
    for (const StepPassage& h : holes)
      if (p.known && onWalls(walls, h)) through.push_back(&h);
    if (const json bar = verticalOf(p); !bar.is_object())
      missing("段差の壁の縦筋", wall.contains("vertical") ? "未入力：立上りの縦の補強筋（「立上りと同じ」と入れてある）" : "未入力：段差の壁の縦筋");
    else if (!p.known) missing("段差の壁の縦筋", kAgain);
    else {
      const auto at = barPlaces(walls, bar.at("pitch").get<double>());
      int n = static_cast<int>(at.size());
      const double each = depth + 2 * fixed(bar);
      struct Cut { const StepPassage* hole; int bars, pieces; double each, total; };
      std::vector<Cut> cuts;  // the bars that stand in a 人通口's width and reach it
      for (const StepPassage* h : through) {
        const double foot = place.deep.baseZ - fixed(bar), head = p.base + fixed(bar), under = h->z0 - edge, over = h->z1 + edge;
        const int k = standingIn(at, *h);
        if (k == 0 || under > head - 0.5) continue;
        const double lower = std::max(0.0, under - foot), upper = over < p.base ? head - over : 0.0;
        const int pieces = (lower > 0) + (upper > 0);
        cuts.push_back({h, k, pieces, pieces == 1 ? lower + upper : 0.0, k * (lower + upper)});
        n -= k;
      }
      const std::string how = "角・交わる所に 1 本、その間を間隔以下で割る", lengthWords = "長さは段差 " + whole(depth) + fixedWords;
      if (!layered) open("段差の壁の縦筋", bar, n, how + "。" + lengthWords);
      else put("段差の壁の縦筋", bar, n * layers, each, n * layers * each, how + (layers == 2 ? "、2 列" : "") + "。" + lengthWords + (cuts.empty() ? "" : "。人通口で切れる物は別の行"));
      for (const Cut& c : cuts) {
        const std::string part = "段差の壁の縦筋（人通口 " + std::to_string(c.hole->no) + " で切れる物）";
        const std::string words = "開口の幅の中に並ぶ " + std::to_string(c.bars) + " 本" + (layers == 2 ? " × 2 列" : "") + (c.pieces == 2 ? "が上下 2 つに分かれる" : "") + "。開口の縁で切れる（" + edgeWords + "）" +
                                  (anchorage ? "。要確認：開口の側の定着が真っすぐには入らない（納まりは設計で決める）" : "。定着は未入力");
        if (!layered) open(part, bar, c.bars * c.pieces, words);
        else put(part, bar, c.bars * c.pieces * layers, c.each, c.total * layers, words);
        out.back().passage = c.hole->no;
      }
    }
    if (const json bar = wall.value("horizontal", json()); !bar.is_object()) missing("段差の壁の横筋", "未入力：段差の壁の横筋");
    else if (!p.known) missing("段差の壁の横筋", kAgain);
    else {
      const int rows = bar.contains("count") ? bar.at("count").get<int>() : spaces(depth, bar.at("pitch").get<double>()) + 1;
      double gone = 0;  // lane stepcrawl1: of one 列, what the 人通口 take
      std::string cutWords;
      for (const StepPassage* h : through) {
        int k = 0;
        for (int i = 0; i < rows; ++i)
          if (const double z = place.deep.baseZ + (rows == 1 ? depth / 2 : depth * i / (rows - 1)); z > h->z0 - edge + 0.5 && z < h->z1 + edge - 0.5) ++k;
        gone += k * (h->width + 2 * edge);
        if (k) cutWords += "。人通口 " + std::to_string(h->no) + " の所で " + std::to_string(k) + " 段が切れる（開口の幅を引いた。" + edgeWords + "。要確認：段の位置を動かすか、端の納まりを決める）";
      }
      const std::string how = (bar.contains("count") ? std::to_string(rows) + " 段" : "上と下に 1 段、間を間隔以下で割り " + std::to_string(rows) + " 段") +
                              std::string(layers == 2 ? " × 2 列" : "") + " × 壁の芯の長さ " + decimals(round / 1000, 2) + " m。重ね・定着は含まない" + cutWords;
      if (!layered) open("段差の壁の横筋", bar, rows, how);
      else put("段差の壁の横筋", bar, rows * layers, 0, layers * (rows * round - gone), how);
    }
    // Lane stepcrawl1: round each 人通口, only what is given for it.
    for (const StepPassage* h : through) {
      const std::string head = "人通口 " + std::to_string(h->no) + " の";
      const json& rf = h->reinforcement;
      const std::size_t first = out.size();
      const auto rowOf = [&](const std::string& part, const char* bar, const char* reach, const char* count, double each, int times, const std::string& how) {
        if (!rf.contains(bar)) return missing(head + part, "未入力：" + part + "の径（補強の入力）");
        std::string lack;
        if (reach && !rf.contains(reach)) lack = std::string(reach) == "extend" ? "延ばす長さ" : "定着の長さ";
        if (!rf.contains(count)) lack += (lack.empty() ? "" : "・") + std::string("本数");
        const json what = {{"bar", rf.at(bar)}};
        if (!lack.empty()) {
          missing(head + part, "本数は未入力：" + lack + "が無い");
          out.back().bar = shown(what);
        } else if (const int n = rf.at(count).get<int>() * times; n > 0) put(head + part, what, n, each, n * each, how);
        else {
          missing(head + part, "無し（0 本の入力）");
          out.back().bar = shown(what);
        }
      };
      if (rf.empty()) missing(head + "補強筋", "未入力：補強の仕様（人通口の補強の入力）");
      else {
        const double extend = rf.value("extend", 0.0), leg = rf.value("anchorage", 0.0), left = h->stemTop - h->z1;
        const std::string sides = "長さは開口の幅＋両側へ " + plain(extend);
        const json bar = rf.contains("bar") ? json{{"bar", rf.at("bar")}} : json{{"bar", ""}};
        rowOf("上の横筋", "bar", "extend", "over", h->width + 2 * extend, 1,
              sides + (coverStem && left < 2 * edge + rf.value("over", 0) * diameter(bar) ? "。要確認：開口の上に残るコンクリート " + whole(left) + " に、かぶりを取って入らない" : ""));
        rowOf("下の横筋", "bar", "extend", "under", h->width + 2 * extend, 1, sides);
        rowOf("斜め筋", "diagonal", "anchorage", "corner", 2 * leg, 1, "開口の角から両側へ定着 " + plain(leg));
        if (!rf.contains("side")) missing(head + "脇の縦筋", "未入力：開口の脇の縦筋（補強の入力）");
        else if (!rf.at("side").contains("count")) {
          missing(head + "脇の縦筋", "本数は未入力：片側の本数が無い");
          out.back().bar = shown(rf.at("side"));
        } else {
          const int n = rf.at("side").at("count").get<int>() * 2;
          if (n == 0) missing(head + "脇の縦筋", "無し（0 本の入力）");
          else put(head + "脇の縦筋", {{"bar", rf.at("side").at("bar")}}, n, h->height + 2 * fixed(rf.at("side")), n * (h->height + 2 * fixed(rf.at("side"))), "両脇。長さは開口の高さ" + fixedWords);
        }
      }
      for (std::size_t k = first; k < out.size(); ++k) out[k].passage = h->no;
    }
    if (place.deep.slope <= 0 || !place.deep.inner) continue;
    if (!p.mat) {
      missing("斜めの打ち増しの筋", "数えていません：布基礎の斜めの打ち増しは、直角に取り付く底盤の所だけ");
      continue;
    }
    if (const json bar = p.work.value("haunch", json()); !bar.is_object()) missing("斜めの打ち増しの斜め筋", "未入力：斜めの打ち増しの斜め筋");
    else if (!p.known) missing("斜めの打ち増しの斜め筋", kAgain);
    else {
      int count = 0;
      double total = 0, each = 0, along = 0;
      bool same = true;
      for (const Side& s : place.sides) {
        if (s.outer) continue;
        for (const auto& [run, beyond] : stretches(p, own, s)) {
          const double drop = beyond < 0 ? depth : depth - p.places[static_cast<std::size_t>(beyond)].deep.depth;
          if (drop <= 0.5) continue;
          const int n = spaces(length(run.b - run.a), bar.at("pitch").get<double>()) + 1;
          const double len = std::hypot(drop, place.deep.slope * drop / depth) + 2 * fixed(bar);
          same = same && (count == 0 || std::abs(len - each) < 0.5);
          count += n, total += n * len, each = len, along += length(run.b - run.a);
        }
      }
      if (count)
        put("斜めの打ち増しの斜め筋", bar, count, same ? each : 0, total,
            "境の壁の芯の長さ " + decimals(along / 1000, 2) + " m を間隔以下で割って＋1。長さは斜面" + fixedWords);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const DeepBar& a, const DeepBar& b) { return a.zone < b.zone; });
  return out;
}

DeepBar stepStemCut(const Document& document, const ObjectId& id, int passage) {
  DeepBar b;
  b.passage = passage, b.part = "人通口 " + std::to_string(passage) + " で切れる立上りの縦筋";
  const auto plan = planOf(document, id);
  if (!plan || !plan->known) return b;
  const Plan& p = *plan;
  const json bar = p.rebar.value("vertical", json());
  if (!bar.is_object()) {
    b.how = "未入力：立上りの縦の補強筋（配筋の入力）";
    return b;
  }
  b.bar = shown(bar);
  const double edge = p.rebar.value("cover_stem", 0.0);
  for (const StepPassage& h : stepPassages(document, id)) {
    if (h.no != passage || !h.made) continue;
    b.place = h.places;
    const double gone = std::min(h.z1 + edge, h.stemTop) - std::max(h.z0 - edge, p.base);
    for (std::size_t own = 0; own < p.places.size(); ++own) {
      const Walls walls = wallsOf(p, own);
      if (!onWalls(walls, h)) continue;
      b.zone = p.places[own].deep.no;
      b.count = gone > 0 ? standingIn(barPlaces(walls, bar.at("pitch").get<double>()), h) : 0;
      b.eachMm = std::max(0.0, gone), b.totalM = b.count * b.eachMm / 1000, b.given = true;
      b.how = std::string("交差する所に 1 本、その間を間隔以下で割った時に、開口の幅の中に並ぶ本数。1 本の長さは無くなる分") + (p.rebar.contains("cover_stem") ? "（かぶりを足す）" : "（立上りのかぶりは未入力で足していない）");
      break;
    }
  }
  return b;
}

std::string deepEarthLine(const DeepEarth& e) { return e.any ? earthShort(e) : std::string(); }

namespace {
DeepEarth earthOf(const Document& document, const ObjectId& id, const std::optional<Plan>& plan) {
  DeepEarth e;
  if (!plan) return e;
  const Plan& p = *plan;
  e.any = true;
  double slopes = 0;
  for (const Place& place : p.places) e.shapeM3 += place.deep.excavationM3, slopes += place.deep.slopeAreaM2;
  const SpecInputs inputs = specInputsOf(document);
  double laid = 0;
  std::string open;
  for (const Layer& l : {layerOf(inputs, "ground_blinding", "捨てコンクリート"), layerOf(inputs, "ground_base", "砕石など")}) {
    if (l.thickness) laid += *l.thickness;
    else open += (open.empty() ? "" : "・") + l.name;
  }
  e.beddingM3 = slopes * laid / 1000;
  e.surplusM3 = e.shapeM3 + e.beddingM3;
  if (p.work.contains("work_space_mm")) e.workSpace = p.work.at("work_space_mm").get<double>();
  if (p.work.contains("bank")) e.bank = p.work.at("bank").get<double>();
  if (e.workSpace.has_value() != e.bank.has_value()) e.missing = e.bank ? "余掘りの幅" : "法の勾配";  // lane stepcrawl1
  const bool byHand = changedByHand(document, *p.root);
  if (byHand) e.why = kByHand, e.notes.push_back(kAsPlanned);
  if (!open.empty()) e.notes.push_back(open + "の厚さが未入力なので、その分の深さは入れていません。");
  if (byHand) {
  } else if (!e.workSpace && !e.bank) {
    e.notes.push_back("根切りはコンクリートの形どおりで、余掘りを含みません（余掘りの幅と法の勾配が未入力）。埋戻しも、入力があれば数えます。");
  } else {
    if (!e.workSpace) e.notes.push_back("余掘りの幅は未入力なので、0 で数えています。");
    if (!e.bank) e.notes.push_back("法の勾配は未入力なので、垂直に掘る形で数えています。");
    const auto depth = foundationDepths(document);
    const std::optional<double> ground = depth.empty() ? std::nullopt : depth.front().ground;
    const double usual = p.mat ? p.base - p.thick : p.base;
    if (!p.known) e.why = kAgain;
    else if (!ground) e.why = "GL が未入力";
    else if (*ground < usual + 1) e.why = "ふだんの基礎の下が GL より高い";
    else {
      const double room = e.workSpace.value_or(0), bank = e.bank.value_or(0);
      // Kept by what it is made from: many drawings and tables ask for it.
      static std::mutex guard;
      static std::map<std::string, double> known;
      std::string key = p.root->attributes.at("foundation_plan") + "/" + decimals(*ground + laid, 4) + "/" + decimals(room, 3) + "/" + decimals(bank, 5);
      for (const Object& o : document.objects())
        if (const auto owner = o.attributes.find("foundation_owner"); owner != o.attributes.end() && owner->second == id && !o.shape.IsNull())
          key += "/" + decimals(geom::roughVolume(document.worldShape(o)), 0);
      std::optional<double> dug;
      {
        const std::lock_guard<std::mutex> lock(guard);
        if (const auto it = known.find(key); it != known.end()) dug = it->second;
      }
      if (!dug) {
        try {
          dug = dugMore(document, p, room, bank, *ground + laid) / 1e9;
        } catch (const Standard_Failure&) {
        } catch (const std::exception&) {
        }
        const std::lock_guard<std::mutex> lock(guard);
        if (known.size() > 32) known.clear();
        if (dug) known[key] = *dug;
      }
      // Never less than the concrete's own shape (to the third figure its rows are kept to).
      if (!dug || *dug < e.shapeM3 - 0.002 * static_cast<double>(p.places.size() + 1)) e.why = "余掘りの形を作れませんでした";
      else {
        e.backfillM3 = std::max(0.0, *dug - e.shapeM3);
        e.digM3 = e.shapeM3 + e.beddingM3 + *e.backfillM3;
        double deepest = 0;
        for (const Place& place : p.places)
          if (std::any_of(place.sides.begin(), place.sides.end(), [](const Side& s) { return s.outer; }))
            deepest = std::max(deepest, *ground + laid - (place.deep.baseZ - p.thick - p.edgeD));
        if (deepest > 0) e.reachMm = room + bank * deepest;
      }
    }
    if (e.digM3) {
      e.notes.push_back("余掘りは基礎の一番外の面から。家の内側は、" + std::string(p.mat ? "斜めの打ち増しのある境では土をその面に削って余掘りをとらず、垂直の境だけに余掘りをとる" : "段差の壁の底盤の外に余掘りをとる") +
                        "形です。ふだんの基礎にも同じ余掘りと法があるとして、その分を引いています。");
      e.notes.push_back("地面は GL の高さで平らとしています（敷地の高低差は入れていません）。土の種類と深さによる法の決まりは確かめていません。");
    }
  }
  if (!p.mat) e.notes.push_back("布基礎の家の内側の地面は、底盤の上端の高さとしています。");
  e.notes.push_back("残土は、掘った土を全部埋戻しに使えるとした時の、残りの量です。土の量は地山（掘る前）の体積で、ほぐれて増える分・締め固める分は掛けていません。");
  return e;
}
}  // namespace
DeepEarth deepEarth(const Document& document, const ObjectId& id) { return earthOf(document, id, planOf(document, id)); }
DeepEarth deepEarthWith(const Document& document, const ObjectId& id, const json& work) {
  auto plan = planOf(document, id);
  if (plan) plan->work = work.is_object() ? work : json::object();
  return earthOf(document, id, plan);
}

std::optional<double> deepDigMm(const Document& document) {
  const auto depth = foundationDepths(document);
  const std::vector<DeepFoundation> dug = deepFoundations(document);
  if (dug.empty() || depth.empty() || !depth.front().ground) return std::nullopt;
  double laid = 0, lowest = 1e300;
  const SpecInputs inputs = specInputsOf(document);
  for (const Layer& l : {layerOf(inputs, "ground_blinding", ""), layerOf(inputs, "ground_base", "")}) {
    if (!l.thickness) return std::nullopt;
    laid += *l.thickness;
  }
  for (const DeepFoundation& d : dug) lowest = std::min(lowest, d.bottomZ);
  return std::max(0.0, *depth.front().ground - lowest) + laid;
}

std::string deepEarthWords(const Document& document, const DeepFoundation& deep) {
  int last = 0, places = 0;
  for (const DeepFoundation& d : deepFoundations(document))
    if (d.plan == deep.plan) last = std::max(last, d.no), ++places;
  if (deep.no != last) return {};
  const DeepEarth e = deepEarth(document, deep.plan);
  return e.any ? (places > 1 ? "掘り下げた " + std::to_string(places) + " か所の計（根切りの形どおりの計 " + decimals(e.shapeM3, 2) + " m³）：" : std::string()) + earthShort(e) : std::string();
}

std::string deepBarWords(const Document& document, const ObjectId& id) {
  const auto plan = planOf(document, id);
  if (!plan) return {};
  std::string out;
  const auto add = [&](const std::string& words) { out += (out.empty() ? "" : "、") + words; };
  const json wall = plan->work.value("wall", json::object());
  if (const json v = verticalOf(*plan); v.is_object()) add("段差の壁の縦筋 " + shown(v));
  if (const json h = wall.value("horizontal", json()); h.is_object()) add("段差の壁の横筋 " + shown(h) + (h.contains("count") ? " " + std::to_string(h.at("count").get<int>()) + " 段" : ""));
  if (!out.empty()) add(!wall.contains("layers") ? "列（シングル・ダブル）は未入力" : wall.at("layers") == 2 ? "ダブル" : "シングル");
  if (const json h = plan->work.value("haunch", json()); h.is_object()) add("斜め筋 " + shown(h));
  return out;
}

draw::Table deepBarTable(const Document& document) {
  draw::Table t;
  t.title = "基礎の段差の配筋表（鉄筋の拾い）";
  t.headers = {"所", "部位", "鉄筋", "本数", "1 本の長さ mm", "延べ長さ m", "数え方"};
  std::string source;
  bool byHand = false;
  for (const ObjectId& id : dugPlans(document)) {
    for (const DeepBar& b : deepBars(document, id))
      t.rows.push_back({b.place, b.part, b.bar.empty() ? "未入力" : b.bar, b.given ? std::to_string(b.count) : "—",
                        !b.given ? "—" : b.eachMm > 0 ? whole(b.eachMm) : "所による", b.given ? decimals(tenth(b.totalM), 1) : "—", b.how});
    const auto plan = planOf(document, id);
    if (plan && changedByHand(document, *plan->root)) byHand = true;
    if (plan && plan->work.contains("source")) source += (source.empty() ? "" : "、") + plan->work.at("source").get<std::string>();
  }
  if (t.rows.empty()) return t;
  t.notes = {kUnjudged, "掘り下げた所だけの拾いです（家のほかの所の鉄筋は入っていません）。重さは、鉄筋の単位質量の資料を入れていないので出していません。"};
  if (byHand) t.notes.push_back(kAsPlanned);
  if (!source.empty()) t.notes.push_back("値の出どころ：" + source);
  return t;
}

draw::Table deepEarthTable(const Document& document) {
  draw::Table t;
  t.title = "基礎の段差の土と地業の量（掘り下げた所）";
  t.headers = {"項目", "量", "数え方"};
  const SpecInputs inputs = specInputsOf(document);
  const auto plans = dugPlans(document);
  for (const ObjectId& id : plans) {
    const DeepEarth e = deepEarth(document, id);
    const Object* root = document.find(id);
    const std::string head = plans.size() > 1 && root ? root->name + "：" : std::string();
    const auto cubic = [](double v) { return decimals(v, 2) + " m³"; };
    double area = 0;
    for (const DeepFoundation& d : deepFoundations(document)) {
      if (d.plan != id) continue;
      area += d.areaM2 + d.slopeAreaM2;
      t.rows.push_back({head + "根切り（" + nameOf(d) + "）", cubic(d.excavationM3), "ふだんより増える分。コンクリートの形どおり、余掘りを含まない"});
    }
    if (e.beddingM3 > 0) t.rows.push_back({head + "根切り（斜めの面の地業の分）", cubic(e.beddingM3), "斜めの面の面積 × 地業の厚さ（底の下の分は増えない）"});
    const std::string open = !e.why.empty() ? "未評価" : "未入力";
    std::string how = (e.workSpace ? "余掘りの幅 " + whole(*e.workSpace) : std::string("余掘りの幅 未入力")) + "、" + (e.bank ? "法 1：" + plain(*e.bank) + "（高さ：水平）" : std::string("法 未入力"));
    if (!e.why.empty()) how = e.why;
    const auto counted = [&](const std::optional<double>& v) { return !v ? open : cubic(*v) + (e.missing.empty() ? "" : "（仮）"); };  // lane stepcrawl1
    if (e.digM3 && !e.missing.empty()) how += "。" + partly(e);
    t.rows.push_back({head + "余掘り・法の分", counted(e.backfillM3), how});
    t.rows.push_back({head + "根切りの計", counted(e.digM3), e.digM3 ? "上の行の和" : "余掘りの入力が無いので、計は出していません"});
    t.rows.push_back({head + "埋戻し", counted(e.backfillM3), "余掘り・法の分を元の土で戻す"});
    const auto soil = inputs.items.find("surplus_soil");
    t.rows.push_back({head + "残土", cubic(e.surplusM3), "根切りの計 − 埋戻し" + (soil == inputs.items.end() || soil->second.empty() ? std::string() : "。処分：" + soil->second)});
    for (const Layer& l : {layerOf(inputs, "ground_blinding", "捨てコンクリート"), layerOf(inputs, "ground_base", "砕石など")})
      t.rows.push_back({head + l.name, l.thickness ? cubic(area * *l.thickness / 1000) : "未入力",
                        !l.words.empty() && l.thickness == 0.0 ? "敷かない（入力）" : "掘り下げた所の全部：底と斜めの面 " + decimals(area, 2) + " m² × " + (l.thickness ? "厚さ " + whole(*l.thickness) : l.words.empty() ? "厚さ（未入力）" : "厚さ（読めない：" + l.words + "）")});
    const Layer sheet = layerOf(inputs, "ground_damp", "防湿シート");
    t.rows.push_back({head + sheet.name, sheet.words.empty() ? "未入力" : sheet.words.rfind("なし", 0) == 0 || sheet.words.rfind("無し", 0) == 0 ? "0 m²" : decimals(area, 2) + " m²",
                      sheet.words.empty() ? "敷くかどうかの入力が無い（面は " + decimals(area, 2) + " m²）" : sheet.words + "。掘り下げた所の全部（底と斜めの面）。重ねは入れていない"});
    for (const std::string& n : e.notes) t.notes.push_back(head + n);
  }
  // Lane panelfix2 (codereview12 の 6): what is an addition and what is the whole.
  if (!t.rows.empty())
    t.notes.push_back("土の量（根切り・余掘り・埋戻し・残土）は、ふだんの基礎より増える分です。捨てコンクリート・砕石・防湿シートは、掘り下げた所の全部の量で、"
                      "下げなくても要る底の分を含みます。家全体の地業の量に足す時は、底の分を重ねて数えません。");
  return t;
}

std::vector<draw::Table> deepWorkTables(const Document& document, bool works) {
  std::vector<draw::Table> out;
  if (auto bars = deepBarTable(document); !bars.rows.empty()) out.push_back(std::move(bars));
  if (auto passages = stepPassageTable(document); !passages.rows.empty()) out.push_back(std::move(passages));  // lane stepcrawl1
  if (works)
    if (auto earth = deepEarthTable(document); !earth.rows.empty()) out.push_back(std::move(earth));
  return out;
}

json deepWorkJson(const Document& document, const ObjectId& id) {
  const DeepEarth e = deepEarth(document, id);
  if (!e.any) return nullptr;
  const auto r3 = [](double v) { return std::round(v * 1000) / 1000; };
  const auto maybe = [&](const std::optional<double>& v) { return v ? json(r3(*v)) : json(); };
  json bars = json::array();
  for (const DeepBar& b : deepBars(document, id)) {
    json row = {{"zone", b.zone}, {"place", b.place}, {"part", b.part}, {"bar", b.bar.empty() ? json("未入力") : json(b.bar)}, {"how", b.how}};
    if (b.given) row["count"] = b.count, row["each_mm"] = b.eachMm > 0 ? json(std::round(b.eachMm)) : json(), row["total_m"] = tenth(b.totalM);
    else row["count"] = nullptr;
    if (b.perLayer) row["count_per_layer"] = b.perLayer;  // lane stepcrawl1
    if (b.passage) row["passage"] = b.passage;
    bars.push_back(std::move(row));
  }
  json out = {{"foundation", id},
          {"bars", std::move(bars)},
          {"earth", {{"shape_m3", r3(e.shapeM3)}, {"bedding_on_slopes_m3", r3(e.beddingM3)}, {"work_space_mm", maybe(e.workSpace)}, {"bank", maybe(e.bank)},
                     {"excavation_m3", maybe(e.digM3)}, {"backfill_m3", maybe(e.backfillM3)}, {"surplus_m3", r3(e.surplusM3)},
                     {"reach_mm", e.digM3 ? json(std::round(e.reachMm)) : json()}, {"status", !e.why.empty() ? "未評価" : e.digM3 ? (e.missing.empty() ? "計算" : "一部未入力") : "未入力"}, {"missing", e.missing}, {"why", e.why}, {"notes", e.notes}}},
          {"unassessed", kUnjudged}};
  if (json passages = stepPassagesJson(document, id); !passages.empty()) out["passages"] = std::move(passages);  // lane stepcrawl1
  out["ways"] = stepWaysJson(document, id);
  return out;
}

DeepBarShapes deepBarShapes(const Document& document, const DeepFoundation& deep, const DeepSection& s, const std::vector<gp_Pnt2d>& concrete,
                            const std::vector<std::size_t>& edges, bool ribs, std::vector<std::string>& notes) {
  DeepBarShapes out;
  const auto plan = planOf(document, deep.plan);
  if (!plan) return out;
  const Plan& p = *plan;
  const json wall = p.work.value("wall", json::object());
  const double cs = p.rebar.value("cover_stem", 40.0), cb = p.rebar.value("cover_base", 60.0);
  const double foot = s.low - s.thick, beamFoot = foot - s.beam;
  const auto anchorage = anchorageOf(p);
  std::vector<StemBar> cuts, sides;
  std::set<std::string> left;  // what did not go in
  const auto put = [&](const char* role, draw::BarShape shape) {
    const auto clash = [&](const StemBar& b) { return barsClash(b.shape, shape); };
    if (shape.outline.empty() || draw::barCover(shape, concrete, edges) < 0 || std::any_of(cuts.begin(), cuts.end(), clash) || std::any_of(sides.begin(), sides.end(), clash)) return false;
    (shape.cut ? cuts : sides).push_back({role, std::move(shape)});
    return true;
  };
  const std::map<std::string, std::string> roleWords{{"vertical", "段差の壁の縦筋"}, {"bottom", "下端主筋"}, {"across", "段差の壁の横筋"}, {"haunch", "斜め筋"}, {"slab", "底盤筋"}, {"slab_across", "底盤筋"}, {"footing", "底盤筋"}};
  // The bend round the bottom bar: as given, else as wide as that bar.
  const bool bendGiven = p.rebar.contains("bend");
  const auto radius = [&](const std::string& role, double dia) {
    if (bendGiven) return p.rebar.at("bend").get<double>() / 2 * dia;
    const json low = role == "vertical" ? p.rebar.value("bottom", json()) : json();
    return low.is_object() ? diameter(low) / 2 : dia;
  };
  const auto bent = [&](const char* role, const json& bar, std::vector<gp_Pnt2d> points) {
    draw::BarPath path;
    const auto b = parseRebarBar(bar.value("bar", std::string()));
    path.dia = diameter(bar), path.deformed = !b || b->deformed, path.points = std::move(points), path.bendRadius = radius(role, path.dia);
    if (!put(role, draw::barFromSide(path, ribs))) left.insert(roleWords.at(role));
  };
  // Only what is drawn has a name.
  const auto name = [&](const std::string& role, double u, double v, const std::string& words) {
    const auto is = [&](const StemBar& b) { return b.role == role; };
    if (std::any_of(cuts.begin(), cuts.end(), is) || std::any_of(sides.begin(), sides.end(), is)) out.names.push_back({gp_Pnt2d(u, v), words});
  };
  std::vector<std::string> open;
  bool any = false;
  const int layers = wall.value("layers", 1);
  const json vertical = verticalOf(p), across = wall.value("horizontal", json());
  const double dv = vertical.is_object() ? diameter(vertical) : 0.0;
  const json base = p.rebar.value(p.mat ? "slab" : "footing", json()), bottom = p.rebar.value("bottom", json());
  const double db = base.is_object() ? diameter(base) : 0.0;
  std::vector<double> faces{0.0};
  if (layers == 2) faces = {-(s.half - cs - dv / 2), s.half - cs - dv / 2};
  // The wall's vertical bars first: the others lie against them. Their feet on the footing's bars, or level with the slab's.
  double legV = beamFoot + cb + (!p.mat && base.is_object() ? db : 0.0) + dv / 2;
  if (vertical.is_object()) {
    any = true;
    bool tall = false, wideLeg = false;
    const double a = anchorage ? *anchorage * dv : 0.0;
    for (const double u : faces) {
      // Down into the concrete under the wall as far as its cover, the rest of the anchorage along it; up into the stem. In a
      // mat both turn into the lowered slab (the other side is the slope, or the ground outside); in a footing, each its own way.
      const double most = s.low - legV, down = anchorage ? std::min(a, most) : most, top = anchorage ? std::min(s.base + a, s.stemTop - cs) : s.stemTop - cs;
      const double way = !p.mat && u < 0 ? -1 : 1, room = std::max(0.0, (p.mat && s.beam <= 0 ? s.right : s.wide - cb) - way * u);
      const double leg = std::min(anchorage ? a - down : s.half + 150.0, room);
      std::vector<gp_Pnt2d> line;
      if (leg > 1) line.push_back(gp_Pnt2d(u + way * leg, s.low - down));
      line.push_back(gp_Pnt2d(u, s.low - down));
      line.push_back(gp_Pnt2d(u, top));
      bent("vertical", vertical, std::move(line));
      tall = tall || (a > 0 && s.base + a > s.stemTop - cs + 1);
      wideLeg = wideLeg || (a > 0 && leg < a - down - 1);
    }
    if (tall) notes.push_back("要確認：段差の壁の縦筋の定着 " + whole(a) + " mm は、立上りの高さの中に真っすぐには入りません（納まりは設計で決めます）。");
    if (wideLeg) notes.push_back("要確認：段差の壁の縦筋の定着 " + whole(a) + " mm は、底盤の幅の中で曲げても入りきりません（納まりは設計で決めます）。");
    name("vertical", faces.back(), s.low + (s.base - s.low) * 0.3, "段差の壁の縦筋 " + shown(vertical) + (layers == 2 ? " ダブル" : wall.contains("layers") ? "" : "（列は未入力）"));
  } else open.push_back("段差の壁の縦筋");
  if (bottom.is_object()) {
    any = true;
    // On the feet, against the wall's inner bar.
    const double d = diameter(bottom), v = vertical.is_object() ? legV + (dv + d) / 2 : beamFoot + cb + d / 2 + (!p.mat && base.is_object() ? db : 0.0);
    const int n = bottom.value("count", 1);
    const double u0 = vertical.is_object() ? faces.front() + dv / 2 + std::max(d / 2, radius("vertical", dv)) : n > 1 ? -(s.half - cs - d / 2) : 0.0;
    const double u1 = layers == 2 && vertical.is_object() ? std::max(u0, faces.back() - (dv + d) / 2) : vertical.is_object() ? std::max(s.half - cs - d / 2, u0 + (n - 1) * 2 * d) : s.half - cs - d / 2;
    for (int k = 0; k < n; ++k)
      if (!put("bottom", draw::barCut({n > 1 ? u0 + (u1 - u0) * k / (n - 1) : u0, v}, d))) left.insert(roleWords.at("bottom"));
    name("bottom", u0, v, "下端主筋 " + std::to_string(n) + "-" + shown(bottom));
  } else open.push_back("下部の主筋");
  if (across.is_object()) {
    any = true;
    const double d = diameter(across), depth = s.base - s.low;
    const int rows = across.contains("count") ? across.at("count").get<int>() : spaces(depth, across.at("pitch").get<double>()) + 1;
    for (const double u : faces)
      for (int k = 0; k < rows; ++k)
        if (!put("across", draw::barCut({u + (u < 0 ? 1 : -1) * (dv + d) / 2, rows == 1 ? s.low + depth / 2 : s.low + depth * k / (rows - 1)}, d))) left.insert(roleWords.at("across"));
    const int seen = rows > 2 ? rows - 2 : 0;
    name("across", faces.back() + (faces.back() < 0 ? 1 : -1) * (dv + d) / 2, s.low + depth * (rows > 1 ? static_cast<double>(seen) / (rows - 1) : 0.5),
         "段差の壁の横筋 " + shown(across) + (across.contains("count") ? " " + std::to_string(rows) + " 段" : ""));
  } else open.push_back("段差の壁の横筋");
  // The sloped concrete's bar: its ends level with the slabs' lower bars.
  if (p.mat && deep.inner && deep.slope > 0) {
    if (const json b = p.work.value("haunch", json()); b.is_object()) {
      any = true;
      const double d = diameter(b), len = std::hypot(deep.slope, deep.depth), a = anchorage ? *anchorage * d : s.half + 150.0;
      const gp_Pnt2d low(-s.wide, foot), high(-s.wide - deep.slope, foot + deep.depth);
      const gp_Vec2d along((high.X() - low.X()) / len, (high.Y() - low.Y()) / len), in(along.Y(), -along.X());
      const gp_Pnt2d on = low.Translated(in * (cb + d / 2));
      const auto level = [&](double v) { return gp_Pnt2d(on.X() + along.X() / along.Y() * (v - on.Y()), v); };
      const gp_Pnt2d p0 = level(foot + cb + d / 2), p1 = level(foot + deep.depth + cb + d / 2);
      bent("haunch", b, {gp_Pnt2d(std::min(p0.X() + a, s.right), p0.Y()), p0, p1, gp_Pnt2d(std::max(p1.X() - a, s.left), p1.Y())});
      name("haunch", (p0.X() + p1.X()) / 2, (p0.Y() + p1.Y()) / 2, "斜め筋 " + shown(b));
    } else open.push_back("斜めの打ち増しの斜め筋");
  }
  // The lowered slab's (footing's), and the usual slab's on the other side.
  if (base.is_object()) {
    any = true;
    if (p.mat) {
      const double pitch = base.at("pitch").get<double>();
      const bool both = base.value("both_ways", false);
      const auto slab = [&](double from, double to, double dotsFrom, double dotsTo, double top) {
        for (int layer = 0; layer < base.value("layers", 1); ++layer) {
          const double v = layer == 0 ? top - s.thick + cb + db / 2 : top - cs - db / 2, dots = both ? v + (layer == 0 ? db : -db) : v;
          if (both) bent("slab", base, {gp_Pnt2d(from, v), gp_Pnt2d(to, v)});
          for (const double shift : {0.0, pitch / 2}) {
            std::vector<draw::BarShape> all;
            for (double u = dotsFrom + pitch / 2 + shift; u < dotsTo - db; u += pitch) all.push_back(draw::barCut({u, dots}, db));
            const bool clear = std::none_of(all.begin(), all.end(), [&](const draw::BarShape& one) {
              return std::any_of(cuts.begin(), cuts.end(), [&](const StemBar& b) { return barsClash(one, b.shape); });
            });
            if (!clear && shift == 0.0) continue;
            for (draw::BarShape& one : all)
              if (!put("slab_across", std::move(one))) left.insert(roleWords.at("slab_across"));
            break;
          }
        }
      };
      slab(-s.half + cs, s.right, s.half, s.right, s.low);
      if (deep.inner) slab(s.left, s.half - cs, s.left, -s.wide - deep.slope, s.base);
      double at = 0;
      for (const StemBar& b : cuts)
        if (b.role == "slab_across") at = std::max(at, b.shape.centre[0].X());
      name(both ? "slab_across" : "slab", at, foot + cb + (both ? 1.5 : 0.5) * db, "底盤筋 " + shown(base) + (both ? " 縦横" : "") + (base.value("layers", 1) == 2 ? " ダブル" : " シングル"));
    } else {
      bent("footing", base, {gp_Pnt2d(-s.wide + cb, foot + cb + db / 2), gp_Pnt2d(s.wide - cb, foot + cb + db / 2)});
      name("footing", s.wide * 0.6, foot + cb + db / 2, "底盤筋 " + shown(base));
    }
  } else open.push_back("底盤の補強筋");
  if (!anchorage) open.push_back("定着");
  if (!wall.contains("layers") && (vertical.is_object() || across.is_object()))  // lane stepcrawl1
    notes.push_back("段差の壁の配筋の列（シングル・ダブル）は 未入力です。図は壁の芯に 1 列で描いた目印で、本数は出していません。");
  std::string names;
  for (const std::string& o : open) names += (names.empty() ? "" : "・") + o;
  if (any) {
    notes.push_back("鉄筋は基礎計画の入力から描いています（位置は、かぶり厚さの入力" +
                    std::string(p.rebar.contains("cover_stem") && p.rebar.contains("cover_base") ? "" : "。無い所は描くための目安：壁 40・底盤 60 mm") + "）。本数と長さは表「基礎の段差の配筋表（鉄筋の拾い）」。");
    std::string dropped;
    for (const std::string& l : left) dropped += (dropped.empty() ? "" : "・") + l;
    if (!left.empty()) notes.push_back("要確認：" + dropped + " に、入力の寸法・かぶりのままではコンクリートの中に納まらない、または重なる物があります（その分は描いていません。納まりは設計で決めます）。");
    if (!bendGiven && vertical.is_object()) notes.push_back("鉄筋の曲げの内法は 未入力 です（図の曲げは絵のための形で、数字は示していません）。");
    if (!names.empty()) notes.push_back("未入力（描いていません）：" + names + "。構造の設計で決めて入れます。");
  } else notes.push_back("鉄筋は描いていません：段差の所の配筋・定着は 未入力（構造の設計で決めます）。");
  out.bars = std::move(cuts);
  for (StemBar& b : sides) out.bars.push_back(std::move(b));
  return out;
}
}  // namespace sbr::doc
