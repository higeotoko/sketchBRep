#include "sbr/doc/OpeningFollow.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>

#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Ax1.hxx>
#include <gp_Ax2.hxx>
#include <nlohmann/json.hpp>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/WallSupport.h"
#include "sbr/doc/RoughOpening.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
using OpeningInfo = Modeler::OpeningInfo;

constexpr double kBeside = 105.0;     // a column whose face is nearer to the edge than this is the opening's side (ConstructionFrame openingFraming)
constexpr double kLintel = 105.0;     // where the wall has no まぐさ to read it from
constexpr double kOnLine = 40.0;      // a member this near the wall's line stands in it
constexpr double kClear = 1.0;        // an overlap up to this is none

std::string attr(const Object& o, const char* name) {
  const auto it = o.attributes.find(name);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) { return std::to_string(std::lround(v)); }
bool starts(const std::string& s, const std::string& with) { return s.rfind(with, 0) == 0; }
bool columnKind(const std::string& k) { return k == "column" || k == "through_column"; }
bool beamKind(const std::string& k) { return k == "rim_beam" || k == "floor_beam" || k == "eave_beam" || k == "roof_beam" || k == "beam"; }

const GroupNode* generatedFrame(const Object& o) {
  const auto* g = std::get_if<GroupNode>(&o.recipe.base);
  return g && !g->constructionFrame.empty() ? g : nullptr;
}
const Object* frameOf(const Document& d, const Object& part) {
  for (const Object* o = &part; o; o = o->parent.empty() ? nullptr : d.find(o->parent))
    if (generatedFrame(*o)) return o;
  return nullptr;
}

struct Part {
  ObjectId id, frame;
  std::string kind, key;
  gp_Pnt a, b;                         // its centre line's ends (world)
  double s0 = 0, s1 = 0, n0 = 0, n1 = 0, z0 = 0, z1 = 0;  // its extent: along, across, up
  double sa = 0, sb = 0;               // its ends along
  bool vertical = false, along = false, level = false;
  bool timber = false, locked = false, byHand = false, jack = false, post = false, panel = false, movable = false, mirrored = false;
  std::string origin;                  // "opening_follow_from": the key and the place it had before it followed
  std::string note;

  double s() const { return (sa + sb) / 2; }
  double half() const { return (s1 - s0) / 2; }
};

struct Span { double lo = 0, hi = 0; };
struct Hole {  // an opening on the wall's line
  std::string id;
  double e0 = 0, e1 = 0, z0 = 0, z1 = 0;
  bool raked = false;
  std::size_t index = 0;
  double side = 0, head = 0, foot = 0;  // lane roughopen1: how far e0..e1 and z0..z1 (the frame's hole) go past the opening itself
  double middle() const { return (e0 + e1) / 2; }
};
bool overlap(double a0, double a1, double b0, double b1, double by = kClear) { return std::min(a1, b1) - std::max(a0, b0) > by; }

// The opening's key in the plan: its number among the frame's openings is known when the plan is applied.
std::string keyOf(const std::string& opening, const std::string& rest) { return "opening/@" + opening + "@/" + rest; }
}  // namespace

struct OpeningFollow::Line {
  const Document& d;
  ObjectId host;
  std::string hostName;
  gp_Dir n{0, 1, 0}, u{1, 0, 0};
  double line = 0;                 // the wall's reference line, along n
  double w0 = -1e300, w1 = 1e300;  // the wall's ends along u
  std::vector<Part> parts;         // of the line, and what crosses it
  struct Meeting { double s = 0, z0 = 0, z1 = 0; bool corner = false; };
  std::vector<Meeting> meetings;
  struct Band { double s0 = 0, s1 = 0, z0 = 0, z1 = 0; };
  std::vector<Band> bands;
  std::vector<double> stations;    // the grid lines crossing the wall, along u (not those without columns of their own)
  std::vector<std::pair<double, int>> gridAt;  // every grid line crossing it: where, its number
  std::optional<GridSpec> grid;  // a copy: the document changes meanwhile
  gp_Trsf gridWorld;
  bool ready = false;
  std::set<std::string> suppressed;
  std::map<std::string, Part> models;  // a まぐさ and a 窓台 of the frame, wherever they are
  std::set<std::string> jointsAt;      // the ends the person gave a 金物 (set_column_joints), by their keys
  // A column with one keeps its name when it moves: the 金物 is held by it.
  bool keepsName(const std::string& key) const {
    const std::string stem = key.size() > 2 && key.substr(key.size() - 2) == "/1" ? key.substr(0, key.size() - 2) : key;
    return jointsAt.count(stem + "/foot") || jointsAt.count(stem + "/head");
  }
  struct Swallowed { std::string key; double s = 0, z0 = 0, z1 = 0; };
  std::vector<Swallowed> swallowed;    // columns of the grid a window took the place of (the frame's record keeps them)

  Line(const Document& document, const ObjectId& id) : d(document), host(id) {}

  double alongOf(const gp_Pnt& p) const { return gp_Vec(p.XYZ()).Dot(gp_Vec(u)); }
  double acrossOf(const gp_Pnt& p) const { return gp_Vec(p.XYZ()).Dot(gp_Vec(n)); }
  gp_Pnt at(double s, double z) const {
    gp_XYZ p = gp_Vec(u).XYZ() * s + gp_Vec(n).XYZ() * line;
    p.SetZ(z);
    return gp_Pnt(p);
  }

  std::string placeName(const gp_Pnt& p) const {
    if (!grid || grid->x.empty() || grid->y.empty()) return {};
    const gp_Pnt q = p.Transformed(gridWorld.Inverted());
    const auto near = [](const std::vector<GridAxis>& axes, double v) {
      const auto it = std::min_element(axes.begin(), axes.end(), [&](const GridAxis& a, const GridAxis& b) { return std::abs(a.offset - v) < std::abs(b.offset - v); });
      const double off = v - it->offset;
      return it->name + (std::abs(off) < 1 ? "" : (off > 0 ? "+" : "-") + mm(std::abs(off)));
    };
    return near(grid->x, q.X()) + "・" + near(grid->y, q.Y());
  }

  void read(const std::vector<OpeningInfo>& openings) {
    const Object* wall = d.find(host);
    if (!wall || wall->shape.IsNull()) return;
    hostName = wall->name;
    const auto reference = construction::wallReferenceLine(*wall, d);
    if (!openings.empty()) n = openings.front().normal;
    else if (reference) n = gp_Dir(reference->Direction().Crossed(gp::DZ()));
    else return;
    if (std::abs(n.Z()) > 1e-6) return;
    u = gp_Dir(gp::DZ().Crossed(n));
    if (reference && std::abs(gp_Vec(reference->Direction()).Dot(gp_Vec(n))) < 1e-6) line = acrossOf(reference->Location());
    else if (!openings.empty()) line = acrossOf(openings.front().center) - openings.front().depth / 2;
    else return;
    Bnd_Box near = d.worldBounds(*wall);
    if (near.IsVoid()) return;
    w0 = 1e300, w1 = -1e300;
    for (TopExp_Explorer v(d.worldShape(*wall), TopAbs_VERTEX); v.More(); v.Next()) {
      const double s = alongOf(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
      w0 = std::min(w0, s), w1 = std::max(w1, s);
    }
    double x0, y0, z0, x1, y1, z1;
    near.Get(x0, y0, z0, x1, y1, z1);
    Bnd_Box box;
    box.Update(x0 - 300, y0 - 300, z0 - 1500, x1 + 300, y1 + 300, z1 + 1500);
    std::map<ObjectId, json> records;
    const Object* most = nullptr;
    for (const Object& o : d.objects()) {
      const std::string kind = attr(o, "kind");
      const auto* own = std::get_if<LinearMember>(&o.recipe.base);
      const bool instance = std::holds_alternative<ComponentInstance>(o.recipe.base);
      if ((!own && !instance) || o.shape.IsNull() || (attr(o, "display_only") == "true" && kind != "column_connection")) continue;
      if (kind.empty() && !own) continue;
      const Bnd_Box bounds = d.worldBounds(o);
      if (bounds.IsVoid()) continue;
      if ((kind == "lintel" || kind == "window_sill") && instance && !std::get<ComponentInstance>(o.recipe.base).mirrored && !o.locked && o.recipe.modifiers.empty() && !models.count(kind))
        if (const Object* frame = frameOf(d, o)) {  // a pattern for a wall that has none itself
          double mx0, my0, mz0, mx1, my1, mz1;
          bounds.Get(mx0, my0, mz0, mx1, my1, mz1);
          Part p;
          p.id = o.id, p.kind = kind, p.frame = frame->id, p.timber = p.level = p.along = p.movable = true;
          const double thick = std::min(mx1 - mx0, my1 - my0);
          p.n0 = line - thick / 2, p.n1 = line + thick / 2, p.z0 = mz0, p.z1 = mz1;
          models.emplace(kind, std::move(p));
        }
      if (bounds.IsOut(box)) continue;
      Part p;
      p.id = o.id, p.kind = kind, p.key = attr(o, "frame_key"), p.locked = o.locked;
      p.timber = own || attr(o, "material_class") == "timber";
      p.jack = o.attributes.count("opening_jack") > 0, p.post = o.attributes.count("opening_post") > 0;
      p.panel = p.key.find("/panel/") != std::string::npos;
      p.origin = attr(o, "opening_follow_from"), p.note = attr(o, "opening_jack");
      const gp_Trsf world = d.worldTransform(o);
      const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
      if (own) {
        p.a = own->start.Transformed(world), p.b = own->end.Transformed(world);
        p.movable = o.recipe.modifiers.empty();
      } else {
        Object plain = o;
        plain.attributes.erase("member_anchor_up"), plain.attributes.erase("member_anchor_side");
        // Lane codereview16: a mirrored part has its line too (else it is no column, and one in the window was not told at all).
        // It stays where it is, and is told: its shape is not the shared one's.
        if (ref->mirrored) {
          p.mirrored = true;
          std::get<ComponentInstance>(plain.recipe.base).mirrored = false;
          plain.transform = plain.transform * componentMirror();
        }
        const auto member = p.kind == "column_connection" ? std::nullopt : construction::frameMemberObject(d, plain);
        if (member) {
          const auto& m = std::get<LinearMember>(member->recipe.base);
          const gp_Trsf place = d.parentTransform(o) * member->transform;
          p.a = m.start.Transformed(place), p.b = m.end.Transformed(place);
          p.movable = o.recipe.modifiers.empty() && !ref->mirrored;
        } else {
          p.a = p.b = gp_Pnt(0, 0, 0).Transformed(world);
          p.movable = !ref->mirrored;
          p.timber = p.timber && p.kind != "column_connection";
        }
      }
      p.s0 = p.n0 = p.z0 = 1e300, p.s1 = p.n1 = p.z1 = -1e300;
      for (TopExp_Explorer v(o.shape, TopAbs_VERTEX); v.More(); v.Next()) {
        const gp_Pnt q = BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Transformed(world);
        const double s = alongOf(q), across = acrossOf(q);
        p.s0 = std::min(p.s0, s), p.s1 = std::max(p.s1, s), p.n0 = std::min(p.n0, across), p.n1 = std::max(p.n1, across);
        p.z0 = std::min(p.z0, q.Z()), p.z1 = std::max(p.z1, q.Z());
      }
      if (p.s1 < p.s0) continue;
      p.sa = alongOf(p.a), p.sb = alongOf(p.b);
      if (own && p.timber) {  // drawn with its line at an edge of its section: told by its middle
        p.sa += (p.s0 + p.s1) / 2 - (p.sa + p.sb) / 2 * 1.0, p.sb = p.sa;
        if (p.a.Distance(p.b) > 1 && std::abs(gp_Vec(p.a, p.b).Dot(gp_Vec(u))) > 1) p.sa = alongOf(p.a), p.sb = alongOf(p.b);
      }
      const gp_Vec v(p.a, p.b);
      if (v.Magnitude() > 1) {
        const gp_Dir dir(v);
        p.vertical = std::abs(dir.Z()) > 1 - 1e-6, p.level = std::abs(dir.Z()) < 1e-3;
        p.along = std::abs(gp_Vec(dir).Dot(gp_Vec(u))) > 1 - 1e-4;
      }
      if (own && p.kind.empty() && p.vertical && std::min(p.s1 - p.s0, p.n1 - p.n0) >= 75) p.kind = "column";
      if (p.kind.empty()) continue;
      if (const Object* frame = frameOf(d, o)) {
        p.frame = frame->id;
        if (!records.count(frame->id)) records[frame->id] = json::parse(generatedFrame(*frame)->constructionFrame, nullptr, false);
        const json& record = records.at(frame->id);
        if (record.is_object()) {
          const json& known = record.contains("objects") ? record.at("objects") : record;
          const json chosen = record.value("inputs", json::object()).value("member_sections", json::object());
          p.byHand = !known.contains(o.id) || known.at(o.id) != construction::frameFingerprint(o) || (chosen.is_object() && chosen.contains(p.key));
        }
        if (inLine(p)) most = frame;
      } else {
        p.byHand = true;
      }
      parts.push_back(std::move(p));
    }
    if (std::none_of(parts.begin(), parts.end(), [&](const Part& p) { return p.timber && inLine(p); })) {
      parts.clear();
      return;
    }
    ready = true;
    for (const auto& [key, mark] : Modeler::columnJointsOf(d)) if (!mark.empty()) jointsAt.insert(key);
    const bool alongX = std::abs(u.X()) > 1 - 1e-6, square = alongX || std::abs(u.Y()) > 1 - 1e-6;
    const auto walls = construction::drawnWalls(d);
    double h0 = 1e300, h1 = -1e300;
    for (const auto& w : walls)
      if (w.id == host) h0 = std::min(alongX ? u.X() * w.a : u.Y() * w.a, alongX ? u.X() * w.b : u.Y() * w.b), h1 = std::max(alongX ? u.X() * w.a : u.Y() * w.a, alongX ? u.X() * w.b : u.Y() * w.b);
    const double lineAt = alongX ? line * n.Y() : line * n.X();  // the wall's line in the drawing's own Y or X
    for (const auto& w : walls) {
      if (!square || w.id == host || w.alongX == alongX) continue;
      const double thick = std::abs(w.across1 - w.across0) / 2 + 120;
      if (w.a > lineAt + thick || w.b < lineAt - thick) continue;
      Meeting m{(alongX ? u.X() : u.Y()) * w.line, w.z0, w.z1};
      m.corner = (std::abs(w.a - lineAt) < thick || std::abs(w.b - lineAt) < thick) && (std::abs(m.s - h0) < 150 || std::abs(m.s - h1) < 150);
      meetings.push_back(m);
    }
    // Lane codereview16: where one of the two is askew (drawnWalls holds none that are): by the lines they were drawn on. A corner's
    // column there went along with the window beside it.
    for (const Object& o : d.objects()) {
      if (o.id == host || attr(o, "kind") != "wall" || o.isContainer() || o.shape.IsNull()) continue;
      const auto other = construction::wallReferenceLine(o, d);
      if (!other) continue;
      const gp_Vec v(other->Direction());
      if (square && (std::abs(v.X()) >= 0.9999 || std::abs(v.Y()) >= 0.9999)) continue;  // read above
      const double across = v.Dot(gp_Vec(n));
      if (std::abs(across) < 0.02) continue;  // side by side, or one after the other
      double from = 1e300, to = -1e300;
      const gp_Trsf world = d.worldTransform(o);
      for (TopExp_Explorer k(o.shape, TopAbs_VERTEX); k.More(); k.Next()) {
        const double t = gp_Vec(other->Location(), BRep_Tool::Pnt(TopoDS::Vertex(k.Current())).Transformed(world)).Dot(v);
        from = std::min(from, t), to = std::max(to, t);
      }
      const double t = (line - acrossOf(other->Location())) / across, near_ = 200 / std::abs(across);  // where it crosses this wall's line
      if (t < from - near_ || t > to + near_) continue;
      const Bnd_Box bounds = d.worldBounds(o);
      if (bounds.IsVoid()) continue;
      Meeting m{alongOf(other->Location().Translated(v * t)), bounds.CornerMin().Z(), bounds.CornerMax().Z()};
      m.corner = (std::abs(t - from) < near_ || std::abs(t - to) < near_) && (std::abs(m.s - w0) < near_ || std::abs(m.s - w1) < near_);
      meetings.push_back(m);
    }
    for (const auto& b : construction::bearingBands(d)) {
      if (!square || b.alongX != alongX || std::abs(b.line - lineAt) > kOnLine) continue;
      const double p = (alongX ? u.X() : u.Y()) * b.a, q = (alongX ? u.X() : u.Y()) * b.b;
      bands.push_back({std::min(p, q), std::max(p, q), b.z0, b.z1});
    }
    if (most) {
      const json& record = records.at(most->id);
      if (record.is_object()) {
        for (const auto& k : record.value("suppressed_keys", json::array())) suppressed.insert(k.get<std::string>());
        for (const auto& c : record.value("opening_follow_out", json::array())) {
          const gp_Pnt at(c.value("x", 0.0), c.value("y", 0.0), 0);
          if (std::abs(acrossOf(at) - line) < kOnLine) swallowed.push_back({c.value("key", std::string()), alongOf(at), c.value("z0", 0.0), c.value("z1", 0.0)});
        }
        // (a part deleted by hand since: not to come back either)
        const json keysOf = record.value("keys", json::object());
        for (const auto& [id, key] : keysOf.items())
          if (!d.find(id) && key.is_string()) suppressed.insert(key.get<std::string>());
        const std::string gridId = record.value("grid", std::string());
        if (const Object* g = d.find(gridId))
          if (const auto* node = std::get_if<GroupNode>(&g->recipe.base); node && node->grid) grid = *node->grid, gridWorld = d.worldTransform(*g);
        if (grid) {
          std::set<std::string> aside;
          const json secondary = record.value("inputs", json::object()).value("secondary_axes", json::object());
          const gp_Dir gx = gp::DX().Transformed(gridWorld), gy = gp::DY().Transformed(gridWorld);
          const bool overX = std::abs(gp_Vec(gx).Dot(gp_Vec(u))) > 1 - 1e-6, overY = std::abs(gp_Vec(gy).Dot(gp_Vec(u))) > 1 - 1e-6;
          if (overX || overY) {
            const auto& axes = overX ? grid->x : grid->y;
            if (secondary.is_object())
              for (const auto& i : secondary.value(overX ? "x" : "y", json::array())) aside.insert(i.is_string() ? i.get<std::string>() : "#" + i.dump());
            for (std::size_t i = 0; i < axes.size(); ++i) {
              const double s = alongOf((overX ? gp_Pnt(axes[i].offset, 0, 0) : gp_Pnt(0, axes[i].offset, 0)).Transformed(gridWorld));
              gridAt.emplace_back(s, static_cast<int>(i));
              if (!aside.count(axes[i].name) && !aside.count("#" + std::to_string(i))) stations.push_back(s);
            }
            std::sort(stations.begin(), stations.end());
          }
        }
      }
    }
  }
  bool inLine(const Part& p) const { return std::abs((p.n0 + p.n1) / 2 - line) <= kOnLine && (p.vertical || p.along || p.kind == "brace"); }

  // Lane roughopen1: the hole of the frame round an opening, as the generator makes it (RoughOpening.h).
  struct Room {
    double side = 0, head = 0, foot = 0;
    bool operator==(const Room& r) const { return std::abs(side - r.side) + std::abs(head - r.head) + std::abs(foot - r.foot) < 0.01; }
  };
  std::map<std::size_t, Room> asked, made;  // before the edit, by the opening's number: by the rule, and as its parts stand
  Room roomOf(const OpeningInfo& o) const {
    const Object* wall = d.find(host);
    const RoughOpening r = wall ? roughOpening(d, *wall, o) : RoughOpening{};
    return {r.aside(), r.above(), r.below()};
  }
  static Hole hole(const Line& l, const OpeningInfo& o, const Room& r) {
    const double s = l.alongOf(o.center);
    return {o.id, s - o.along / 2 - r.side, s + o.along / 2 + r.side, o.bottom - r.foot, o.bottom + o.height + r.head, o.dropLeft > 1e-6 || o.dropRight > 1e-6, o.index, r.side, r.head, r.foot};
  }
  // A frame made before that rule, and one with less room under a beam, goes along as it stands: its parts keep their distance.
  void readRooms(const std::vector<OpeningInfo>& openings) {
    for (const auto& o : openings) {
      if (std::abs(o.normal.Z()) > 1e-6) continue;
      const Room rule = roomOf(o);
      Room r = rule;
      asked[o.index] = rule;
      const Hole h = hole(*this, o, Room{});
      if (!h.raked && (rule.side > 0 || rule.head > 0 || rule.foot > 0))
        for (const Part& p : parts) {
          if (!inLine(p)) continue;
          if ((p.kind == "lintel" || p.kind == "window_sill") && p.along && h.middle() > p.s0 && h.middle() < p.s1) {
            const bool head = p.kind == "lintel";
            const double off = head ? p.z0 - h.z1 : h.z0 - p.z1;
            if (off > -1 && off < (head ? rule.head : rule.foot) - 0.6) (head ? r.head : r.foot) = std::max(0.0, off);
          } else if ((p.post || p.jack) && p.vertical && p.z0 < (h.z0 + h.z1) / 2 && p.z1 > (h.z0 + h.z1) / 2) {
            const double off = p.s() < h.middle() ? h.e0 - p.s1 : p.s0 - h.e1;
            if (off > -1 && off < rule.side - 0.6) r.side = std::min(r.side, std::max(0.0, off));
          }
        }
      made[o.index] = r;
    }
  }
};

OpeningFollow::OpeningFollow(const Document& document, const ObjectId& host) : line_(std::make_unique<Line>(document, host)) {
  if (!document.find(host)) return;
  const auto openings = Modeler::openingsIn(document, host);
  line_->read(openings ? *openings : std::vector<OpeningInfo>{});
  if (openings && line_->ready) line_->readRooms(*openings);
}
OpeningFollow::~OpeningFollow() = default;
OpeningFollow::OpeningFollow(OpeningFollow&&) noexcept = default;
bool OpeningFollow::any() const { return line_->ready; }

namespace {
// The planning of one edit: the parts as they stand while the openings are taken one by one.
template <class Line>
struct Planner {
  const Line& l;
  std::vector<Part> now;
  std::vector<Hole> before, after;
  FollowPlan out;
  std::map<ObjectId, std::size_t> changed;  // a part's change in `out`
  std::set<std::size_t> gone;               // of `now`
  std::set<std::size_t> handled;            // told, or a side already
  std::vector<Span> zones;                  // where the studs are looked at again
  std::vector<double> storeyAt;             // the height of each opening changed, for its studs
  struct Upright { double s = 0; bool post = false; };
  std::vector<std::tuple<double, double, double>> posts;  // new or moved posts: the edge's side (sign), the edge, a height
  std::vector<std::tuple<double, double, double>> postsWere;

  explicit Planner(const Line& line) : l(line), now(line.parts) {}

  bool live(std::size_t i) const { return !gone.count(i); }
  bool column(std::size_t i) const { return live(i) && columnKind(now[i].kind) && now[i].vertical && l.inLine(now[i]); }

  struct Support { double z = 0; std::size_t part = 0; };
  std::optional<Support> under(double s, double middle) const {
    std::optional<Support> best;
    for (std::size_t i = 0; i < now.size(); ++i) {
      const Part& p = now[i];
      if (!live(i) || !p.level || !p.along || !l.inLine(p) || (p.kind != "sill" && !beamKind(p.kind))) continue;
      if (s < p.s0 - kClear || s > p.s1 + kClear || p.z1 > middle) continue;
      if (!best || p.z1 > best->z) best = Support{p.z1, i};
    }
    return best;
  }
  std::optional<Support> over(double s, double above) const {
    std::optional<Support> best;
    for (std::size_t i = 0; i < now.size(); ++i) {
      const Part& p = now[i];
      if (!live(i) || !p.level || !p.along || !l.inLine(p) || !beamKind(p.kind)) continue;
      if (s < p.s0 - kClear || s > p.s1 + kClear || p.z0 < above - 1) continue;
      if (!best || p.z0 < best->z) best = Support{p.z0, i};
    }
    return best;
  }
  double lintelDepth() const {
    for (const Part& p : now) if (p.kind == "lintel" && l.inLine(p)) return p.z1 - p.z0;
    return kLintel;
  }
  double sillDepth() const {
    for (const Part& p : now) if (p.kind == "window_sill" && l.inLine(p)) return p.z1 - p.z0;
    return kLintel;
  }
  // The column at an opening's edge (sign: which way the wall goes on from it).
  std::optional<std::size_t> beside(double edge, double sign, const Hole& h, const std::set<std::size_t>& but = {}) const {
    std::optional<std::size_t> best;
    double nearest = 1e300;
    for (std::size_t i = 0; i < now.size(); ++i) {
      if (!column(i) || but.count(i)) continue;
      const Part& p = now[i];
      if (p.z0 > h.z1 - 1 || p.z1 < h.z1 + 1) continue;
      const double gap = sign * (p.s() - edge) - p.half();
      if (sign * (p.s() - edge) <= -p.half() + 0.5 || gap >= kBeside - 1e-6 || gap < -p.half()) continue;
      if (std::abs(gap) < nearest) nearest = std::abs(gap), best = i;
    }
    return best;
  }

  std::string where(const Part& p) const {
    const std::string name = l.placeName(p.a);
    return name.empty() ? "" : "（" + name + "）";
  }

  // Why a column is not moved on its own; empty: it may be. `own`: the opening it goes with.
  std::vector<std::string> reasons(std::size_t i, const std::string& own) const {
    const Part& p = now[i];
    std::vector<std::string> why;
    const auto say = [&](const std::string& s) { if (std::find(why.begin(), why.end(), s) == why.end()) why.push_back(s); };
    if (p.locked) say("ロックしてある柱");
    if (p.mirrored) say("裏返した架構の柱（形が元の部材と左右逆なので、窓・戸に付けて動かせない）");
    else if (!p.movable) say("形を手で直した柱（まっすぐな材として動かせない）");
    if (p.kind == "through_column") say("通し柱（1 階と 2 階を 1 本で通す柱）");
    for (const auto& m : l.meetings)
      if (std::abs(m.s - p.s()) <= p.half() + 1 && overlap(m.z0, m.z1, p.z0, p.z1, 300)) say(m.corner ? "隅の柱（家の角）" : "壁どうしが交わる所の柱");
    for (std::size_t k = 0; k < now.size(); ++k) {
      if (k == i || !live(k)) continue;
      const Part& q = now[k];
      const bool touches = overlap(q.s0, q.s1, p.s0, p.s1) && overlap(q.n0, q.n1, p.n0, p.n1);
      if (!touches) continue;
      if (q.kind == "brace" && overlap(q.z0, q.z1, p.z0, p.z1, 50)) say("筋かいの端の柱");
      if (q.kind == "wall_panel" && !q.along && overlap(q.z0, q.z1, p.z0, p.z1, 50)) say("耐力壁の端の柱");
      if (columnKind(q.kind) && q.vertical && q.z0 >= p.z1 - 1 && q.z0 <= p.z1 + 700) say("真上に上の階の柱が立つ柱");
      if (beamKind(q.kind) && q.level && q.z0 <= p.z1 + 60 && q.z1 >= p.z1 - 5 && q.z0 > p.z0 + 500) {
        // (a crossing beam a few mm over the edge of a window's post is on the column beside it, not on the post)
        if (!q.along) { if (q.s() >= p.s0 - 1 && q.s() <= p.s1 + 1) say("上の梁を受ける柱"); }
        else if (l.inLine(q) && (std::abs(q.s0 - p.s()) <= p.half() + 1 || std::abs(q.s1 - p.s()) <= p.half() + 1)) say("上の梁の端（継ぎ目）を受ける柱");
      }
    }
    for (const auto& b : l.bands)
      if (overlap(b.z0, b.z1, p.z0, p.z1, 300) && (std::abs(b.s0 - p.s()) <= p.half() + 1 || std::abs(b.s1 - p.s()) <= p.half() + 1) &&
          std::find(why.begin(), why.end(), "筋かいの端の柱") == why.end())
        say("耐力壁の端の柱");
    for (const Hole& h : after) {
      if (h.id == own || !overlap(h.z0, h.z1, p.z0, p.z1, 50)) continue;
      const double left = h.e0 - p.s() - p.half(), right = p.s() - h.e1 - p.half();
      if ((left > -p.half() && left < kBeside - 1e-6) || (right > -p.half() && right < kBeside - 1e-6)) say("隣の窓・戸の脇も兼ねる柱");
    }
    return why;
  }

  std::string labelOf(const Part& p) const {
    if (p.kind == "lintel") return "まぐさ";
    if (p.kind == "window_sill") return "窓台";
    if (p.kind == "stud") return p.jack ? "まぐさ・窓台の受け" : "間柱";
    if (p.kind == "through_column") return "通し柱";
    return p.post ? "窓・戸の脇の柱" : "柱";
  }

  FollowChange& change(std::size_t i, FollowChange::What what) {
    Part& p = now[i];
    const auto it = changed.find(p.id);
    if (it != changed.end() && !p.id.empty()) return out.changes[it->second];
    FollowChange c;
    c.what = what, c.id = p.id, c.kind = p.kind, c.label = labelOf(p), c.key = c.wasKey = p.key, c.from = p.a, c.to = p.b, c.byHand = p.byHand;
    c.width = p.vertical ? p.s1 - p.s0 : p.z1 - p.z0, c.depth = p.n1 - p.n0;
    changed[p.id] = out.changes.size();
    out.changes.push_back(c);
    return out.changes.back();
  }
  // The part goes `ds` along and its ends up or down; nothing recorded where it stays.
  void shift(std::size_t i, double sa, double sb, double za, double zb) {
    Part& p = now[i];
    if (std::max({std::abs(sa), std::abs(sb), std::abs(za), std::abs(zb)}) < 1e-3) return;
    FollowChange& c = change(i, FollowChange::What::Moved);
    const gp_Vec start = gp_Vec(l.u) * sa + gp_Vec(gp::DZ()) * za, end = gp_Vec(l.u) * sb + gp_Vec(gp::DZ()) * zb;
    p.a.Translate(start), p.b.Translate(end);
    const bool startsLow = p.sa <= p.sb;
    p.sa += sa, p.sb += sb;
    p.s0 += startsLow ? sa : sb, p.s1 += startsLow ? sb : sa;
    const bool up = p.vertical ? p.a.Z() <= p.b.Z() : true;
    p.z0 += up ? za : zb, p.z1 += up ? zb : za;
    if (!p.vertical) p.z1 += za - zb;
    c.from = p.a, c.to = p.b, c.atStart += start, c.atEnd += end;
    c.along += (sa + sb) / 2;
  }
  void remove(std::size_t i) {
    if (gone.count(i)) return;
    gone.insert(i);
    const Part p = now[i];
    if (const auto it = changed.find(p.id); it != changed.end() && out.changes[it->second].what == FollowChange::What::Added) {
      out.changes[it->second].what = FollowChange::What::Removed, out.changes[it->second].id.clear();
      return;
    }
    change(i, FollowChange::What::Removed).what = FollowChange::What::Removed;
    for (const std::size_t f : fittingsOf(p)) if (live(f)) remove(f);
  }
  std::vector<std::size_t> fittingsOf(const Part& p) const {
    std::vector<std::size_t> found;
    if (!columnKind(p.kind)) return found;
    std::string stem = p.key;  // column/i/j/1 -> column/i/j/foot, column/i/j/2 -> column/i/j/2/foot (ConstructionFrame verticals())
    if (starts(stem, "column/") && stem.size() > 2 && stem.substr(stem.size() - 2) == "/1") stem.resize(stem.size() - 2);
    for (std::size_t i = 0; i < now.size(); ++i) {
      const Part& f = now[i];
      if (f.kind != "column_connection" || f.vertical) continue;
      const bool named = !p.key.empty() && (f.key == stem + "/foot" || f.key == stem + "/head" || f.key == p.key + "/foot" || f.key == p.key + "/head");
      if (!named) continue;
      if (std::abs(f.s() - p.s()) > p.half() + 1) continue;
      found.push_back(i);
    }
    return found;
  }
  // A column goes along with its fittings, standing on and reaching what is there.
  void moveColumn(std::size_t i, double to, std::optional<double> foot, std::optional<double> head, const std::string& key) {
    const std::vector<std::size_t> fittings = fittingsOf(now[i]);
    const double ds = to - now[i].s();
    const double z0 = foot ? *foot - now[i].z0 : 0, z1 = head ? *head - now[i].z1 : 0;
    const double middle = (now[i].z0 + now[i].z1) / 2;
    const bool up = now[i].a.Z() <= now[i].b.Z();
    const std::string was = now[i].key;
    for (const std::size_t f : fittings) {
      const bool low = now[f].a.Z() < middle;
      shift(f, ds, ds, low ? z0 : z1, low ? z0 : z1);
      if (!key.empty() && key != was && changed.count(now[f].id)) {
        now[f].key = key + (low ? "/foot" : "/head");
        out.changes[changed.at(now[f].id)].key = now[f].key;
      }
    }
    if (std::abs(ds) < 1e-3 && std::abs(z0) < 1e-3 && std::abs(z1) < 1e-3) return;
    shift(i, ds, ds, up ? z0 : z1, up ? z1 : z0);
    if (!key.empty() && key != was) {
      now[i].key = key;
      out.changes[changed.at(now[i].id)].key = key;
    }
  }
  // A part made like another: at s (its ends), from z to z.
  std::size_t add(const Part& like, double sa, double sb, double za, double zb, const std::string& key) {
    Part p = like;
    p.id = "+" + std::to_string(out.changes.size());
    p.key = key, p.byHand = false, p.origin.clear();
    const double half = like.vertical ? like.half() : 0;
    p.a = l.at(sa, za), p.b = l.at(sb, zb);
    p.sa = sa, p.sb = sb, p.s0 = std::min(sa, sb) - half, p.s1 = std::max(sa, sb) + half;
    if (like.vertical) p.z0 = std::min(za, zb), p.z1 = std::max(za, zb);
    else p.z0 = za - (like.z1 - like.z0) / 2, p.z1 = za + (like.z1 - like.z0) / 2;
    now.push_back(p);
    FollowChange& c = change(now.size() - 1, FollowChange::What::Added);
    c.id = like.id, c.wasKey.clear();
    return now.size() - 1;
  }
  // A column to make another like: the opening's other side, else the commonest section of the storey's columns here.
  std::optional<std::size_t> columnLike(double z, std::optional<std::size_t> first) const {
    if (first && column(*first) && now[*first].kind == "column" && !now[*first].id.empty() && now[*first].id[0] != '+') return first;
    std::map<std::pair<long, long>, std::pair<int, std::size_t>> by;
    for (std::size_t i = 0; i < l.parts.size(); ++i) {
      const Part& p = l.parts[i];
      if (p.kind != "column" || !p.vertical || p.z0 > z || p.z1 < z || !p.movable) continue;
      auto& [count, one] = by[{std::lround(p.s1 - p.s0), std::lround(p.n1 - p.n0)}];
      if (!count++) one = i;
    }
    std::optional<std::size_t> best;
    int most = 0;
    for (const auto& [size, found] : by) if (found.first > most) most = found.first, best = found.second;
    return best;
  }
  // Whether a column may stand at s: nothing of the wall's other openings and columns there.
  std::string standsAt(double s, double half, const Hole& h, const std::set<std::size_t>& but) const {
    for (const Hole& other : after)
      if (other.id != h.id && overlap(other.z0, other.z1, h.z0, h.z1, 1) && overlap(other.e0, other.e1, s - half, s + half)) return "動かす先が隣の窓・戸に当たる";
    for (std::size_t i = 0; i < now.size(); ++i)
      if (column(i) && !but.count(i) && overlap(now[i].z0, now[i].z1, h.z0, h.z1) && overlap(now[i].s0, now[i].s1, s - half, s + half)) return "動かす先に別の柱がある";
    if (s - half < l.w0 - 60 || s + half > l.w1 + 60) return "動かす先が壁の外になる";
    return {};
  }
  void stay(std::size_t i, const std::vector<std::string>& why, bool inTheWay, const std::string& done) {
    for (auto& s : out.stays)
      if (s.id == now[i].id) {
        s.inTheWay |= inTheWay;
        if (!done.empty()) s.done = done;
        return;
      }
    out.stays.push_back({now[i].id, labelOf(now[i]), l.placeName(now[i].a), why, inTheWay, done});
  }

  std::optional<std::size_t> pieceOver(const Hole& h, const char* kind) const {
    for (std::size_t i = 0; i < now.size(); ++i) {
      const Part& p = now[i];
      if (!live(i) || p.kind != kind || !p.along || !l.inLine(p) || h.middle() < p.s0 || h.middle() > p.s1) continue;
      const double off = std::string(kind) == "lintel" ? p.z0 - h.z1 : p.z1 - h.z0;
      if (std::abs(off) <= 60 || (h.raked && std::string(kind) == "lintel" && off < 60 && p.z1 > h.z0)) return i;
    }
    return std::nullopt;
  }

  bool generatedHere(double z) const {
    return std::any_of(now.begin(), now.end(), [&](const Part& p) {
      return !p.frame.empty() && (columnKind(p.kind) || p.kind == "stud") && l.inLine(p) && p.z0 < z && p.z1 > z;
    });
  }

  // One opening: as it was (none: added) and as it is (none: removed).
  void opening(const Hole* was, const Hole* is) {
    const Hole& h = is ? *is : *was;
    const double z = (h.z0 + h.z1) / 2;
    storeyAt.push_back(z);
    if (was) zones.push_back({was->e0, was->e1});
    if (is) zones.push_back({is->e0, is->e1});
    std::optional<std::size_t> side[2], upright[2];
    if (was)
      for (int k = 0; k < 2; ++k) {
        side[k] = beside(k == 0 ? was->e0 : was->e1, k == 0 ? -1 : 1, *was);
        if (side[k] && now[*side[k]].post) postsWere.emplace_back(k == 0 ? -1 : 1, k == 0 ? was->e0 : was->e1, z);
      }
    const std::optional<std::size_t> lintel = was ? pieceOver(*was, "lintel") : std::nullopt, windowSill = was ? pieceOver(*was, "window_sill") : std::nullopt;
    std::vector<std::size_t> jacks;
    if (was)
      for (std::size_t i = 0; i < now.size(); ++i)
        if (live(i) && now[i].jack && now[i].vertical && l.inLine(now[i]) && now[i].z1 <= was->z1 + 5 && now[i].z0 < was->z1 &&
            (std::abs(now[i].s1 - was->e0) < 3 || std::abs(now[i].s0 - was->e1) < 3))
          jacks.push_back(i);
    if (!is) return removed(*was, side, lintel, windowSill, jacks);

    double wasAt[2] = {0, 0};
    for (int k = 0; k < 2; ++k)
      if (side[k]) wasAt[k] = now[*side[k]].s();
    std::set<std::size_t> own;
    for (const auto& s : side) if (s) own.insert(*s);
    // What stands in the opening as it is now, other than its sides.
    std::vector<std::size_t> free;
    for (std::size_t i = 0; i < now.size(); ++i) {
      if (!column(i) || own.count(i) || !overlap(now[i].z0, now[i].z1, is->z0, is->z1, 50) || !overlap(now[i].s0, now[i].s1, is->e0, is->e1)) continue;
      const auto why = reasons(i, is->id);
      if (why.empty()) free.push_back(i);
      else if (!was || !overlap(now[i].s0, now[i].s1, was->e0, was->e1)) stay(i, why, true, "");
    }
    const auto freeNow = [&](double edge) -> std::optional<std::size_t> {
      std::optional<std::size_t> best;
      for (const std::size_t i : free)
        if (live(i) && (!best || std::abs(now[i].s() - edge) < std::abs(now[*best].s() - edge))) best = i;
      return best;
    };
    const auto useFree = [&](std::size_t i) { free.erase(std::remove(free.begin(), free.end(), i), free.end()); };
    const double lintelHigh = lintel ? now[*lintel].z1 - now[*lintel].z0 : lintelDepth();
    // The place for a column at the edge: what it stands on and what is over it.
    const auto place = [&](double s, std::string& why) -> std::optional<Span> {
      const auto foot = under(s, z), head = over(s, is->z1 + lintelHigh);
      const auto low = head ? head : over(s, is->z1 - is->head + lintelHigh);  // lane roughopen1: with less room for the frame
      if (!head && foot && low) return Span{foot->z, low->z};
      if (!foot) why = "動かす先の下に、土台・梁が無い";
      else if (!head) why = "動かす先の上に、梁・桁が無い";
      else return Span{foot->z, head->z};
      return std::nullopt;
    };

    // First the ones that go, so that neither is in the other's way.
    struct Going { std::size_t i; double to; std::optional<Span> z; int k; };
    std::vector<Going> going;
    bool make[2] = {false, false};
    const bool generated = generatedHere(z);
    for (int k = 0; k < 2; ++k) {
      const double sign = k == 0 ? -1 : 1, edge = k == 0 ? is->e0 : is->e1;
      if (!side[k]) {
        if (was) continue;
        if (const auto there = beside(edge, sign, *is)) upright[k] = there;
        else make[k] = generated;
        continue;
      }
      const std::size_t i = *side[k];
      const double delta = edge - (k == 0 ? was->e0 : was->e1);
      const Part& p = now[i];
      const double gap = sign * (p.s() - edge) - p.half();
      const bool fits = gap > -0.5 && gap < kBeside - 1e-6;
      if (std::abs(delta) < 1e-3 || (fits && !p.post)) {
        upright[k] = i;
        continue;
      }
      std::set<std::size_t> but = own;
      but.insert(free.begin(), free.end());
      const auto other = beside(edge, sign, *is, but);
      std::vector<std::string> why = reasons(i, is->id);
      const bool inTheWay = overlap(p.s0, p.s1, is->e0, is->e1);
      if (why.empty() && other) {
        upright[k] = other;
        if (p.post || inTheWay) {
          if (p.byHand && !inTheWay) stay(i, {"手で直した柱"}, false, "新しい端には、もう別の柱が立っています。要らなければ消します");
          else {
            if (p.byHand) out.notes.push_back("手で決めた柱" + where(p) + "は、窓・戸の中に入り、新しい端には別の柱があるので外しました（元に戻すで戻ります）");
            remove(i);
          }
        }
        continue;
      }
      if (why.empty()) {
        double to = p.s() + delta;
        // Lane roughopen1: a column of the grid lines that was the window's side at some distance (the generator takes one nearer
        // than a column's width) goes to the edge as the window's own post, not that distance off; back where the grid has it
        // when the window comes back to it.
        if (!p.byHand) {
          const json from = p.origin.empty() ? json() : json::parse(p.origin, nullptr, false);
          if (from.is_object() && starts(from.value("key", std::string()), "column/")) {
            const double home = l.alongOf(gp_Pnt(from.value("x", 0.0), from.value("y", 0.0), 0)), off = sign * (home - edge) - p.half();
            if (off > -0.5 && off < kBeside - 1e-6) to = home;
          } else if (!p.post && starts(p.key, "column/")) {
            to = edge + sign * p.half();
          }
        }
        std::string no = standsAt(to, p.half(), *is, but);
        std::optional<Span> stands;
        if (no.empty()) {
          const auto foot = under(p.s(), z), head = over(p.s(), was->z1);
          if (foot && head && std::abs(foot->z - p.z0) < 3 && std::abs(head->z - p.z1) < 3) stands = place(to, no);
        }
        if (no.empty()) {
          going.push_back({i, to, stands, k});
          upright[k] = i;
          continue;
        }
        why.push_back(no);
      }
      if (fits) {
        upright[k] = i;
        continue;
      }
      stay(i, why, inTheWay, "");
      if (other) upright[k] = other;
      else if (inTheWay && sign * (p.s() - edge) > -p.half()) upright[k] = i;  // it stands across the edge
      else make[k] = !p.frame.empty();
    }
    for (const Going& g : going) {
      const Part p = now[g.i];
      std::string key = p.key;
      const bool back = !p.origin.empty() && [&] {
        const json from = json::parse(p.origin, nullptr, false);
        return from.is_object() && std::abs(l.alongOf(gp_Pnt(from.value("x", 0.0), from.value("y", 0.0), 0)) - g.to) < 1;
      }();
      if (back) key = json::parse(p.origin).value("key", p.key);
      else if (starts(p.key, "column/") && !l.keepsName(p.key)) key = keyOf(is->id, "post/" + std::to_string(g.k));
      moveColumn(g.i, g.to, g.z ? std::optional<double>(g.z->lo) : std::nullopt, g.z ? std::optional<double>(g.z->hi) : std::nullopt, key);
      posts.emplace_back(g.k == 0 ? -1 : 1, g.k == 0 ? is->e0 : is->e1, z);
      upperOff(g.i, p);
    }
    for (int k = 0; k < 2; ++k) {
      if (!make[k]) continue;
      const double sign = k == 0 ? -1 : 1, edge = k == 0 ? is->e0 : is->e1;
      const std::string side_ = "post/" + std::to_string(k);
      std::string no;
      if (const auto have = freeNow(edge)) {
        const double to = edge + sign * now[*have].half();
        std::set<std::size_t> but(free.begin(), free.end());
        no = standsAt(to, now[*have].half(), *is, but);
        if (const auto stands = no.empty() ? place(to, no) : std::nullopt) {
          const Part p = now[*have];
          moveColumn(*have, to, stands->lo, stands->hi, starts(p.key, "column/") && !l.keepsName(p.key) ? keyOf(is->id, side_) : p.key);
          posts.emplace_back(sign, edge, z);
          upright[k] = *have;
          useFree(*have);
          upperOff(*have, p);
          continue;
        }
      }
      const auto like = columnLike(z, side[1 - k]);
      if (like) {
        const Part p = *like < now.size() ? now[*like] : l.parts[*like];
        const double to = edge + sign * p.half();
        no = standsAt(to, p.half(), *is, std::set<std::size_t>(free.begin(), free.end()));
        if (const auto stands = no.empty() ? place(to, no) : std::nullopt) {
          const std::size_t made = add(p, to, to, stands->lo, stands->hi, keyOf(is->id, side_));
          now[made].kind = "column", now[made].post = true;
          FollowChange& c = out.changes[changed.at(now[made].id)];
          c.label = labelOf(now[made]), c.kind = "column";
          c.note = is->z0 <= stands->lo + 250 ? "戸の柱" : "窓柱";
          for (const std::size_t f : fittingsNear(p))
            add(now[f], to, to, std::abs(now[f].a.Z() - p.z0) < std::abs(now[f].a.Z() - p.z1) ? stands->lo : stands->hi, 0,
                keyOf(is->id, side_ + (std::abs(now[f].a.Z() - p.z0) < std::abs(now[f].a.Z() - p.z1) ? "/foot" : "/head")));
          posts.emplace_back(sign, edge, z);
          upright[k] = made;
          for (auto& s : out.stays)
            if (side[k] && s.id == now[*side[k]].id) s.done = "そのまま残し、新しい端に柱を 1 本足しました";
          continue;
        }
      }
      if (no.empty()) no = "同じ階に、手本にする柱が無い";
      out.notes.push_back(std::string("窓・戸の") + (k == 0 ? "左" : "右") + "の端には、柱を立てられませんでした（" + no + "）");
    }
    for (const std::size_t i : std::vector<std::size_t>(free)) {
      if (now[i].byHand) out.notes.push_back("手で決めた柱" + where(now[i]) + "は、窓・戸の中に入るので外しました（元に戻すで戻ります）");
      remove(i);
    }

    // The まぐさ and the 窓台, from upright to upright.
    const double top = was ? is->z1 - was->z1 : 0, bottom = was ? is->z0 - was->z0 : 0;
    const auto follow = [&](std::size_t i, double dz) {
      const Part& p = now[i];
      const bool startsLow = p.sa <= p.sb;
      double d[2];
      for (int k = 0; k < 2; ++k) {
        const double end = k == 0 ? std::min(p.sa, p.sb) : std::max(p.sa, p.sb), edge = k == 0 ? was->e0 : was->e1;
        const double newEdge = k == 0 ? is->e0 : is->e1;
        if (upright[k] && side[k]) d[k] = now[*upright[k]].s() + (end - wasAt[k]) - end;
        else if (upright[k]) d[k] = now[*upright[k]].s() - end;
        else d[k] = newEdge - edge;
      }
      shift(i, startsLow ? d[0] : d[1], startsLow ? d[1] : d[0], dz, dz);
    };
    const bool sameShape = was && !was->raked && !is->raked;
    const auto fixed = [&](std::size_t i) { return now[i].locked || !now[i].movable; };
    if (lintel) {
      const double wide = now[*lintel].s1 - now[*lintel].s0;
      const bool rigid = was && std::abs((is->e1 - is->e0) - (was->e1 - was->e0)) < 1e-3 && std::abs((is->z1 - is->z0) - (was->z1 - was->z0)) < 1e-3;
      if (fixed(*lintel)) out.notes.push_back("まぐさ（窓・戸の上の横材）は、ロックか手直しの形なので動かしていません");
      else if (sameShape) follow(*lintel, top);
      else if (rigid) shift(*lintel, is->e0 - was->e0, is->e0 - was->e0, top, top);
      else out.notes.push_back("上の辺が斜めの窓の形を変えたので、まぐさは前のままです。木造架構を作り直すと合います");
      if (now[*lintel].s1 - now[*lintel].s0 > wide + 1)
        out.notes.push_back("まぐさが長くなりました（" + mm(wide) + " → " + mm(now[*lintel].s1 - now[*lintel].s0) + " mm）。太さは前のまま。足りるかは未評価です");
    }
    if (windowSill && !fixed(*windowSill)) follow(*windowSill, bottom);
    if (!was && generated && upright[0] && upright[1]) {
      const auto like = [&](const char* kind) -> std::optional<Part> {
        for (const Part& p : l.parts) if (p.kind == kind && p.along && p.movable && !p.frame.empty()) return p;
        if (const auto it = l.models.find(kind); it != l.models.end()) return it->second;
        return std::nullopt;
      };
      const double a = now[*upright[0]].s(), b = now[*upright[1]].s();
      if (is->raked) out.notes.push_back("上の辺が斜めの窓のまぐさは、木造架構を作り直すと入ります");
      else if (const auto p = like("lintel")) {
        const double high = p->z1 - p->z0;
        double under = is->z1;  // (no higher than the timber over it)
        if (const auto beam = over(is->middle(), is->z1 - is->head + high)) under = std::clamp(beam->z - high, is->z1 - is->head, is->z1);
        add(*p, a, b, under + high / 2, under + high / 2, keyOf(is->id, "head"));
      }
      else out.notes.push_back("この骨組みに手本のまぐさが無いので、まぐさは足していません");
      const auto foot = under(is->middle(), z);
      if (foot && is->z0 > foot->z + 250) {
        if (const auto p = like("window_sill")) add(*p, a, b, is->z0 - (p->z1 - p->z0) / 2, is->z0 - (p->z1 - p->z0) / 2, keyOf(is->id, "sill"));
        else out.notes.push_back("この骨組みに手本の窓台が無いので、窓台は足していません");
      }
    }
    for (const std::size_t i : jacks) {
      const bool left = std::abs(now[i].s1 - was->e0) < 3;
      const double ds = left ? is->e0 - was->e0 : is->e1 - was->e1, dz = std::abs(now[i].z1 - was->z1) < 3 ? top : bottom;
      const bool up = now[i].a.Z() <= now[i].b.Z();
      if (!fixed(i)) shift(i, ds, ds, up ? 0 : dz, up ? dz : 0);
    }
    // A door whose 土台 is cut: the cut stays where the foundation has it.
    if (was && !under(was->middle(), z) && std::abs(is->middle() - was->middle()) > 1 && side[0] && !now[*side[0]].frame.empty()) {
      out.notes.push_back("この戸の下は土台が切れています。土台・基礎の切れ目は動かしていないので、別に直します");
    }

    braces(was, *is);
    for (std::size_t i = 0; i < now.size(); ++i)
      if (live(i) && now[i].kind == "bracket" && was && now[i].s() > was->e0 - 200 && now[i].s() < was->e1 + 200 && std::abs(is->e0 - was->e0) > 1) {
        out.notes.push_back("出窓を受ける材（持ち出し材）は動かしていません。別に直します");
        break;
      }
    propose(*is);
  }

  // The column of the storey above stood on this one's head no more, or this one stands beside the one under it now.
  void upperOff(std::size_t i, const Part& was) {
    for (std::size_t k = 0; k < now.size(); ++k)
      if (k != i && column(k) && now[k].z1 <= was.z0 + 1 && now[k].z1 >= was.z0 - 700 && std::abs(now[k].s() - was.s()) < 2 && std::abs(now[i].s() - was.s()) > 2) {
        out.notes.push_back("要確認：2 階の柱" + where(now[i]) + "が、1 階の柱の真上から外れました。間の梁（胴差）で受けます。梁の大きさが足りるかは未評価です");
        return;
      }
  }
  std::vector<std::size_t> fittingsNear(const Part& p) const {
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < l.parts.size(); ++i) {
      const Part& f = l.parts[i];
      if (f.kind != "column_connection" || std::abs(f.s() - p.s()) > 2 || std::abs((f.n0 + f.n1) / 2 - (p.n0 + p.n1) / 2) > 5) continue;
      if (std::abs(f.a.Z() - p.z0) < 5 || std::abs(f.a.Z() - p.z1) < 5) found.push_back(i);
    }
    return found;
  }

  void braces(const Hole* was, const Hole& is) {
    for (std::size_t i = 0; i < now.size(); ++i) {
      const Part& p = now[i];
      if (!live(i) || p.kind != "brace" || !l.inLine(p) || !overlap(p.z0, p.z1, is.z0, is.z1, 50) || !overlap(p.s0, p.s1, is.e0, is.e1, 10)) continue;
      if (was && overlap(p.s0, p.s1, was->e0, was->e1, 10)) continue;
      const bool told = std::any_of(out.stays.begin(), out.stays.end(), [&](const FollowStay& s) { return s.label == "筋かい"; });
      if (!told) out.stays.push_back({p.id, "筋かい", l.placeName(p.a), {"地震・風に耐える斜めの材"}, true, ""});
    }
    if (std::any_of(out.stays.begin(), out.stays.end(), [](const FollowStay& s) { return s.label == "筋かい"; })) return;
    for (const auto& b : l.bands)
      if (overlap(b.z0, b.z1, is.z0, is.z1, 50) && overlap(b.s0, b.s1, is.e0, is.e1, 10) && !(was && overlap(b.s0, b.s1, was->e0, was->e1, 10))) {
        out.stays.push_back({"", "耐力壁", l.placeName(l.at(b.s0, 0)) + "〜" + l.placeName(l.at(b.s1, 0)), {"地震・風に耐える壁"}, true, ""});
        return;
      }
  }

  // The nearest place clear of what cannot give way, or how wide it can be where it is.
  void propose(const Hole& is) {
    if (std::none_of(out.stays.begin(), out.stays.end(), [](const FollowStay& s) { return s.inTheWay; })) return;
    std::vector<Span> blocks;
    for (std::size_t i = 0; i < now.size(); ++i) {
      if (!live(i) || !l.inLine(now[i]) || !overlap(now[i].z0, now[i].z1, is.z0, is.z1, 50)) continue;
      if (now[i].kind == "brace" || (column(i) && !reasons(i, is.id).empty())) blocks.push_back({now[i].s0, now[i].s1});
    }
    for (const auto& b : l.bands)
      if (overlap(b.z0, b.z1, is.z0, is.z1, 50)) blocks.push_back({b.s0, b.s1});
    for (const Hole& h : after)
      if (h.id != is.id && overlap(h.z0, h.z1, is.z0, is.z1, 0)) blocks.push_back({h.e0 - 105, h.e1 + 105});
    std::optional<double> best;
    const auto clear = [&](double by) {
      if (is.e0 + by < l.w0 + 60 || is.e1 + by > l.w1 - 60) return false;
      return std::none_of(blocks.begin(), blocks.end(), [&](const Span& b) { return overlap(b.lo, b.hi, is.e0 + by, is.e1 + by); });
    };
    for (const Span& b : blocks)
      for (const double raw : {b.hi - is.e0, b.lo - is.e1}) {
        const double by = raw > 0 ? std::ceil(raw - 1e-6) : std::floor(raw + 1e-6);
        if (std::abs(by) > 0.5 && clear(by) && (!best || std::abs(by) < std::abs(*best))) best = by;
      }
    double lo = is.e0, hi = is.e1;  // the widest clear stretch inside it
    std::vector<double> cuts{lo, hi};
    for (const Span& b : blocks)
      if (overlap(b.lo, b.hi, lo, hi)) cuts.push_back(std::clamp(b.lo, lo, hi)), cuts.push_back(std::clamp(b.hi, lo, hi));
    std::sort(cuts.begin(), cuts.end());
    double widest = 0;
    for (std::size_t i = 0; i + 1 < cuts.size(); ++i)
      if (std::none_of(blocks.begin(), blocks.end(), [&](const Span& b) { return overlap(b.lo, b.hi, cuts[i], cuts[i + 1], 0.01); })) widest = std::max(widest, cuts[i + 1] - cuts[i]);
    out.opening = is.id;
    if (best) {
      out.moveBy = *best;
      out.proposals.push_back("窓・戸を" + std::string(*best > 0 ? "右" : "左") + "へ " + mm(std::abs(*best)) + " mm 寄せると、当たらなくなります（窓を付けた面から見て）");
    }
    if (widest - 2 * is.side >= 300 && widest < hi - lo - 1) {
      out.widthTo = std::floor(widest - 2 * is.side + 1e-6);  // (the opening's own, its frame's sides off)
      out.proposals.push_back("幅を " + mm(*out.widthTo) + " mm までにして、空いている側へ寄せても収まります");
    }
    if (!best && !out.widthTo) out.proposals.push_back("この壁には、この幅のまま当たらずに置ける所がありません。元の位置へ戻すか、別の壁へ移します");
  }

  void removed(const Hole& was, const std::optional<std::size_t> (&side)[2], const std::optional<std::size_t>& lintel,
               const std::optional<std::size_t>& windowSill, const std::vector<std::size_t>& jacks) {
    for (const auto& piece : {lintel, windowSill})
      if (piece) {
        if (now[*piece].locked) out.notes.push_back(labelOf(now[*piece]) + "はロックしてあるので残しました");
        else remove(*piece);
      }
    for (const std::size_t i : jacks) if (!now[i].locked) remove(i);
    for (int k = 0; k < 2; ++k) {
      if (!side[k] || !live(*side[k])) continue;
      const std::size_t i = *side[k];
      const Part p = now[i];
      if (!p.post && !starts(p.key, "opening/")) continue;
      const auto why = reasons(i, was.id);
      if (!why.empty()) {
        stay(i, why, false, "窓・戸は無くなりましたが、柱は残しました");
        continue;
      }
      if (!p.origin.empty()) {
        const json from = json::parse(p.origin, nullptr, false);
        const double home = from.is_object() ? l.alongOf(gp_Pnt(from.value("x", 0.0), from.value("y", 0.0), 0)) : p.s();
        if (standsAt(home, p.half(), was, {i}).empty()) {
          const auto foot = under(home, (p.z0 + p.z1) / 2), head = over(home, p.z1 - 700);
          moveColumn(i, home, foot && std::abs(foot->z - p.z0) < 700 ? std::optional<double>(foot->z) : std::nullopt, head ? std::optional<double>(head->z) : std::nullopt, from.value("key", p.key));
          continue;
        }
      }
      if (p.byHand) stay(i, {"手で決めた柱"}, false, "窓・戸は無くなりましたが、柱は残しました。要らなければ消します");
      else remove(i);
    }
  }

  // --- the studs -------------------------------------------------------------------------------------------------------
  double bayHalf(double s) const {
    double a = -1e300, b = 1e300;
    for (const double x : l.stations) {
      if (x < s - 1) a = std::max(a, x);
      if (x > s + 1) b = std::min(b, x);
    }
    return a > -1e299 && b < 1e299 ? (b - a) / 2 : 455.0;
  }
  // What of a stud's height is left by the openings; none beside a post nearer than half the studs' spacing, or in a column.
  std::vector<Span> left(double s, double half, const Span& whole, const std::vector<Hole>& holes, const std::vector<Part>& parts,
                         const std::vector<std::tuple<double, double, double>>& uprights, bool isNow) const {
    for (std::size_t i = 0; i < parts.size(); ++i) {
      if (isNow && gone.count(i)) continue;
      const Part& p = parts[i];
      if (columnKind(p.kind) && p.vertical && l.inLine(p) && overlap(p.z0, p.z1, whole.lo, whole.hi, 50) && overlap(p.s0, p.s1, s - half, s + half)) return {};
    }
    for (const auto& [sign, edge, z] : uprights)
      if (z > whole.lo && z < whole.hi && sign * (s - edge) > 0 && std::abs(s - (edge + sign * half)) < bayHalf(s) / 2 - 1e-6) return {};
    std::vector<Span> spans{whole};
    for (const Hole& h : holes) {
      if (s + half <= h.e0 + 0.5 || s - half >= h.e1 - 0.5) continue;
      std::vector<Span> next;
      for (const Span& p : spans) {
        if (h.z1 <= p.lo || h.z0 >= p.hi) {
          next.push_back(p);
          continue;
        }
        const double low = h.z0 - sillDepth(), high = h.z1 + lintelDepth();
        if (low - p.lo > 1) next.push_back({p.lo, std::min(p.hi, low)});
        if (p.hi - high > 1) next.push_back({std::max(p.lo, high), p.hi});
      }
      spans = std::move(next);
    }
    return spans;
  }
  void studs() {
    const std::vector<Part> were = l.parts;
    const auto inZone = [&](double s) { return std::any_of(zones.begin(), zones.end(), [&](const Span& z) { return s > z.lo - 480 && s < z.hi + 480; }); };
    const auto bare = [](const std::string& key) { return key.substr(0, key.rfind('/')); };
    std::set<long> storeys;
    for (const double z : storeyAt) {
      std::optional<Span> whole;  // of a whole stud of this storey
      const Part* pattern = nullptr;
      std::map<std::string, std::vector<std::size_t>> groups;
      std::optional<Span> storey;
      for (const Part& p : were)
        if (columnKind(p.kind) && p.kind == "column" && p.vertical && l.inLine(p) && p.z0 < z && p.z1 > z) storey = storey ? Span{std::min(storey->lo, p.z0), std::max(storey->hi, p.z1)} : Span{p.z0, p.z1};
      for (std::size_t i = 0; i < were.size(); ++i) {
        const Part& p = were[i];
        if (p.kind != "stud" || p.jack || p.panel || !p.vertical || !l.inLine(p)) continue;
        if (storey ? (p.z0 < storey->lo - 60 || p.z1 > storey->hi + 60) : (p.z0 > z || p.z1 < z)) continue;
        groups[p.key.empty() || p.key.find('/') == std::string::npos ? p.id : bare(p.key)].push_back(i);
        whole = whole ? Span{std::min(whole->lo, p.z0), std::max(whole->hi, p.z1)} : Span{p.z0, p.z1};
        if (!p.frame.empty() && p.movable && (!pattern || p.z1 - p.z0 > pattern->z1 - pattern->z0)) pattern = &p;
      }
      if (!whole || !storeys.insert(std::lround(whole->lo)).second) continue;
      std::set<long> taken;
      for (const auto& [name, pieces] : groups) {
        const double s = were[pieces.front()].s(), half = were[pieces.front()].half();
        taken.insert(std::lround(s));
        if (!inZone(s)) continue;
        Span full = *whole;  // its own head and foot where it has them
        double lo = 1e300, hi = -1e300;
        for (const std::size_t i : pieces) lo = std::min(lo, were[i].z0), hi = std::max(hi, were[i].z1);
        const auto was = left(s, half, full, before, were, postsWere, false), is = left(s, half, full, after, now, posts, true);
        const auto same = [](const std::vector<Span>& a, const std::vector<Span>& b) {
          return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Span& x, const Span& y) { return std::abs(x.lo - y.lo) < 0.5 && std::abs(x.hi - y.hi) < 0.5; });
        };
        if (same(was, is)) continue;
        // A head or a foot of its own (under a beam of another depth) stays.
        const auto fit = [&](Span x) {
          if (std::abs(x.hi - full.hi) < 0.5 && !was.empty() && std::abs(was.back().hi - full.hi) < 0.5) x.hi = hi;
          if (std::abs(x.lo - full.lo) < 0.5 && !was.empty() && std::abs(was.front().lo - full.lo) < 0.5) x.lo = lo;
          return x;
        };
        std::set<std::size_t> used;
        int number = 0;
        for (const Span& raw : is) {
          const Span x = fit(raw);
          std::optional<std::size_t> own;
          for (const std::size_t i : pieces)
            if (!used.count(i) && overlap(were[i].z0, were[i].z1, x.lo, x.hi, 0) && (!own || std::min(were[i].z1, x.hi) - std::max(were[i].z0, x.lo) > std::min(were[*own].z1, x.hi) - std::max(were[*own].z0, x.lo))) own = i;
          const std::string key = name + "/" + std::to_string(number++);
          if (own && (now[*own].locked || !now[*own].movable)) {
            used.insert(*own);
            continue;
          }
          if (own) {
            used.insert(*own);
            const bool up = now[*own].a.Z() <= now[*own].b.Z();
            const double low = x.lo - now[*own].z0, high = x.hi - now[*own].z1;
            if (now[*own].byHand && low <= 0.5 && high >= -0.5) continue;  // set by hand: cut where it must be, never made longer
            shift(*own, 0, 0, up ? low : high, up ? high : low);
          } else if (!were[pieces.front()].frame.empty()) {
            add(were[pieces.front()], s, s, x.lo, x.hi, key);
          }
        }
        for (const std::size_t i : pieces) {
          if (used.count(i)) continue;
          if (now[i].locked) continue;
          if (now[i].byHand && !std::any_of(after.begin(), after.end(), [&](const Hole& h) { return overlap(h.e0, h.e1, now[i].s0, now[i].s1) && overlap(h.z0, h.z1, now[i].z0, now[i].z1); })) continue;
          remove(i);
        }
      }
      if (!pattern) continue;
      // The studs the opening took away, where it is no more.
      for (std::size_t k = 0; k + 1 < l.stations.size(); ++k) {
        const double s = (l.stations[k] + l.stations[k + 1]) / 2, half = pattern->half();
        if (taken.count(std::lround(s)) || !inZone(s) || l.stations[k + 1] - l.stations[k] < 300) continue;
        const auto was = left(s, half, *whole, before, were, postsWere, false), is = left(s, half, *whole, after, now, posts, true);
        if (!was.empty() || is.empty() || !under(s, z)) continue;
        const std::string key = stationKey(pattern->key, l.stations[k], l.stations[k + 1]);
        if (key.empty() || l.suppressed.count(key + "/0")) continue;
        int number = 0;
        for (const Span& x : is) add(*pattern, s, s, x.lo, x.hi, key + "/" + std::to_string(number++));
      }
      crossings(z, *whole);
    }
  }
  int gridNumber(double s) const {
    for (const auto& [at, i] : l.gridAt) if (std::abs(at - s) < 1) return i;
    return -1;
  }
  // stud/<floor>[/inner]/x|y/<i>/<j>/<n>: the same line's stud of another bay.
  std::string stationKey(const std::string& like, double a, double b) const {
    std::vector<std::string> p;
    std::string part;
    for (const char c : like + "/") {
      if (c == '/') p.push_back(part), part.clear();
      else part += c;
    }
    const auto axis = std::find_if(p.begin(), p.end(), [](const std::string& x) { return x == "x" || x == "y"; });
    if (p.empty() || p.front() != "stud" || axis == p.end() || p.end() - axis != 4) return {};
    const int i = std::min(gridNumber(a), gridNumber(b));
    if (i < 0) return {};
    *(axis + (*axis == "x" ? 1 : 2)) = std::to_string(i);
    std::string key;
    for (std::size_t k = 0; k + 1 < p.size(); ++k) key += (k ? "/" : "") + p[k];
    return key;
  }
  // The column of a grid crossing the opening had taken out, where the crossings on both sides have theirs.
  // The grid's columns a window had taken the place of, again where it has left.
  void swallowedAgain(double z) {
    for (const auto& c : l.swallowed) {
      if (c.z0 > z || c.z1 < z || c.key.empty() || l.suppressed.count(c.key)) continue;
      const auto pattern = columnLike(z, std::nullopt);
      if (!pattern) continue;
      const Part like = l.parts[*pattern];
      const double half = like.half();
      if (std::any_of(after.begin(), after.end(), [&](const Hole& h) { return overlap(h.z0, h.z1, c.z0, c.z1) && overlap(h.e0, h.e1, c.s - half - 1, c.s + half + 1, 0); })) continue;
      if (std::any_of(now.begin(), now.end(), [&](const Part& p) { return p.key == c.key && !gone.count(static_cast<std::size_t>(&p - now.data())); })) continue;
      if (!standsAt(c.s, half, Hole{"", c.s, c.s, z - 1, z + 1}, {}).empty()) continue;
      const auto foot = under(c.s, z), head = over(c.s, z);
      if (!foot || !head) continue;
      const std::string stem = c.key.size() > 2 && c.key.substr(c.key.size() - 2) == "/1" ? c.key.substr(0, c.key.size() - 2) : c.key;
      const auto fittings = fittingsNear(like);
      add(like, c.s, c.s, foot->z, head->z, c.key);
      for (const std::size_t f : fittings) {
        const bool low = std::abs(l.parts[f].a.Z() - like.z0) < std::abs(l.parts[f].a.Z() - like.z1);
        add(l.parts[f], c.s, c.s, low ? foot->z : head->z, 0, stem + (low ? "/foot" : "/head"));
      }
    }
  }
  void crossings(double z, const Span& whole) {
    swallowedAgain(z);
    const auto standing = [&](double s) -> std::optional<std::size_t> {
      for (std::size_t i = 0; i < now.size(); ++i)
        if (column(i) && std::abs(now[i].s() - s) < 2 && now[i].z0 < z && now[i].z1 > z) return i;
      return std::nullopt;
    };
    for (std::size_t k = 1; k + 1 < l.stations.size(); ++k) {
      const double s = l.stations[k];
      const bool covered = std::any_of(before.begin(), before.end(), [&](const Hole& h) { return s > h.e0 - 1 && s < h.e1 + 1 && h.z0 < z + 1 && h.z1 > whole.lo && h.z0 < whole.hi && inside(h, z); });
      if (!covered || standing(s)) continue;
      const auto a = standing(l.stations[k - 1]), b = standing(l.stations[k + 1]);
      if (!a || !b) continue;
      const Part like = now[now[*a].kind == "column" ? *a : *b];
      if (like.kind != "column" || !starts(like.key, "column/") || !like.id.size() || like.id[0] == '+') continue;
      const double half = like.half();
      if (std::any_of(after.begin(), after.end(), [&](const Hole& h) { return inside(h, z) && overlap(h.e0, h.e1, s - half - 1, s + half + 1, 0); })) continue;
      if (!standsAt(s, half, Hole{"", s, s, z - 1, z + 1}, {}).empty()) continue;
      const auto foot = under(s, z), head = over(s, z);
      if (!foot || !head) continue;
      // column/<i>/<j>/<storey>
      std::vector<std::string> p;
      std::string part;
      for (const char c : like.key + "/") {
        if (c == '/') p.push_back(part), part.clear();
        else part += c;
      }
      const int i = gridNumber(s), other = gridNumber(like.s());
      if (p.size() != 4 || i < 0 || other < 0) continue;
      const bool first = p[1] == std::to_string(other), second = p[2] == std::to_string(other);
      const bool x = l.gridAt.size() > 1 && alongGridX();
      if (x ? !first : !second) continue;
      p[x ? 1 : 2] = std::to_string(i);
      const std::string key = p[0] + "/" + p[1] + "/" + p[2] + "/" + p[3];
      if (l.suppressed.count(key)) continue;
      const std::string stem = p[3] == "1" ? p[0] + "/" + p[1] + "/" + p[2] : key;
      const auto fittings = fittingsNear(like);
      add(like, s, s, foot->z, head->z, key);
      for (const std::size_t f : fittings) {
        const bool low = std::abs(l.parts[f].a.Z() - like.z0) < std::abs(l.parts[f].a.Z() - like.z1);
        add(l.parts[f], s, s, low ? foot->z : head->z, 0, stem + (low ? "/foot" : "/head"));
      }
    }
  }
  bool inside(const Hole& h, double z) const {  // of the storey at that height
    const auto a = under(h.middle(), (h.z0 + h.z1) / 2), b = under(h.middle(), z);
    return (h.z0 < z && h.z1 > z) || (a && b && a->part == b->part);
  }
  bool alongGridX() const { return l.grid && std::abs(gp_Vec(gp::DX().Transformed(l.gridWorld)).Dot(gp_Vec(l.u))) > 0.9; }
};
}  // namespace

FollowPlan OpeningFollow::plan(const std::vector<OpeningInfo>& before, const std::vector<OpeningInfo>& after) const {
  if (!line_->ready) return {};
  Planner<Line> p(*line_);
  std::map<std::string, std::size_t> wasNumber;
  for (const auto& o : before) {
    if (std::abs(o.normal.Z()) > 1e-6) continue;
    const auto it = line_->made.find(o.index);
    p.before.push_back(Line::hole(*line_, o, it == line_->made.end() ? Line::Room{} : it->second));
    wasNumber[o.id] = o.index;
  }
  for (const auto& o : after) if (std::abs(o.normal.Z()) < 1e-6) p.after.push_back(Line::hole(*line_, o, Line::Room{}));
  // An opening of an old wall is told by its number until the wall is edited, then by an id of its own.
  const auto numbered = [](const std::string& id) { return !id.empty() && id.find_first_not_of("0123456789") == std::string::npos; };
  const auto known = [&](const std::string& id) { return std::any_of(p.after.begin(), p.after.end(), [&](const Hole& h) { return h.id == id; }); };
  std::set<std::string> met;
  for (Hole& b : p.before) if (known(b.id) && !numbered(b.id)) met.insert(b.id);
  for (Hole& b : p.before) {
    if (!numbered(b.id) || known(b.id)) continue;
    const auto same = [&](const Hole& a) {
      return std::abs(a.e0 - b.e0 - b.side) + std::abs(a.e1 - b.e1 + b.side) + std::abs(a.z0 - b.z0 - b.foot) + std::abs(a.z1 - b.z1 + b.head) < 0.1;
    };
    const Hole* own = nullptr;
    for (const Hole& a : p.after) if (!met.count(a.id) && same(a)) own = &a;
    if (!own && p.before.size() == p.after.size())
      for (const Hole& a : p.after) if (!met.count(a.id) && a.index == b.index) own = &a;
    if (own) wasNumber[own->id] = b.index, b.id = own->id, met.insert(own->id);
  }
  // The room of each as it is now: the rule's, or the one its parts had where the rule asks for the same as before.
  {
    std::size_t k = 0;
    for (const auto& o : after) {
      if (std::abs(o.normal.Z()) > 1e-6) continue;
      Line::Room now = line_->roomOf(o);
      if (const auto it = wasNumber.find(o.id); it != wasNumber.end())
        if (const auto rule = line_->asked.find(it->second); rule != line_->asked.end() && rule->second == now) now = line_->made.at(it->second);
      p.after[k++] = Line::hole(*line_, o, now);
    }
  }
  const auto find = [](const std::vector<Hole>& list, const std::string& id) -> const Hole* {
    for (const Hole& h : list) if (h.id == id) return &h;
    return nullptr;
  };
  const std::vector<Hole> b = p.before, a = p.after;
  for (const Hole& h : b) if (!find(a, h.id)) p.opening(&h, nullptr);
  for (const Hole& h : a) {
    const Hole* was = find(b, h.id);
    if (!was) p.opening(nullptr, &h);
    else if (std::max({std::abs(h.e0 - was->e0), std::abs(h.e1 - was->e1), std::abs(h.z0 - was->z0), std::abs(h.z1 - was->z1)}) > 1e-3 || h.raked != was->raked) p.opening(was, &h);
  }
  if (p.zones.empty()) return {};
  p.studs();
  auto& changes = p.out.changes;
  changes.erase(std::remove_if(changes.begin(), changes.end(), [](const FollowChange& c) { return c.what == FollowChange::What::Removed && c.id.empty(); }), changes.end());
  changes.erase(std::remove_if(changes.begin(), changes.end(), [](const FollowChange& c) {
    return c.what == FollowChange::What::Moved && c.atStart.Magnitude() < 1e-3 && c.atEnd.Magnitude() < 1e-3 && c.key == c.wasKey; }), changes.end());
  return std::move(p.out);
}

namespace {
// The numbers the generator gives the openings of its walls: by the walls in opening_hosts, then as each wall lists them.
std::vector<std::pair<ObjectId, std::string>> numbering(const Document& d, const json& hosts, const ObjectId& host, const std::vector<OpeningInfo>& own) {
  std::vector<std::pair<ObjectId, std::string>> out;
  for (const auto& h : hosts) {
    const std::string id = h.get<std::string>();
    if (id == host) {
      for (const auto& o : own) out.emplace_back(id, o.id);
    } else if (const auto list = Modeler::openingsIn(d, id)) {
      for (const auto& o : *list) out.emplace_back(id, o.id);
    }
  }
  return out;
}
using Moves = std::map<std::string, std::string>;
// "opening/3/head", "member:opening/3/head@..." with the opening's number, or the whole key, as it is now; "": the part is gone.
std::string keyNow(const std::string& said, const Moves& exact, const std::map<int, int>& numbers, bool& lost) {
  const std::string head = starts(said, "member:") ? "member:" : "";
  std::string whole = said.substr(head.size()), tail;
  if (const auto at = whole.rfind('@'); at != std::string::npos) tail = whole.substr(at), whole.resize(at);
  if (const auto it = exact.find(whole); it != exact.end()) {
    lost |= it->second.empty();
    return it->second.empty() ? std::string() : head + it->second + tail;
  }
  if (!starts(whole, "opening/")) return said;
  const auto end = whole.find('/', 8);
  const std::string number = whole.substr(8, end == std::string::npos ? end : end - 8);
  if (number.empty() || number.size() > 6 || number.find_first_not_of("0123456789") != std::string::npos) return said;
  const auto it = numbers.find(std::stoi(number));
  if (it == numbers.end()) return said;
  if (it->second < 0) {
    lost = true;
    return {};
  }
  return head + "opening/" + std::to_string(it->second) + (end == std::string::npos ? "" : whole.substr(end)) + tail;
}
json keysNow(const json& j, const Moves& exact, const std::map<int, int>& numbers) {
  bool lost = false;
  if (j.is_object()) {
    json out = json::object();
    for (const auto& [k, v] : j.items())
      if (const std::string now = keyNow(k, exact, numbers, lost); !now.empty()) out[now] = keysNow(v, exact, numbers);
    return out;
  }
  if (j.is_array()) {
    json out = json::array();
    for (const auto& v : j) {
      if (!v.is_string()) out.push_back(keysNow(v, exact, numbers));
      else if (const std::string now = keyNow(v.get<std::string>(), exact, numbers, lost); !now.empty() || v.get<std::string>().empty()) out.push_back(now);
    }
    return out;
  }
  return j;
}
}  // namespace

std::optional<Command> followCommand(const Document& d, const ObjectId& host, const FollowPlan& plan, const std::vector<OpeningInfo>& before,
                                     const std::vector<OpeningInfo>& after) {
  // The frame whose parts they are.
  const Object* root = nullptr;
  for (const auto& c : plan.changes)
    if (const Object* o = d.find(c.id); o && !root) root = frameOf(d, *o);
  std::set<std::string> ids;
  for (const auto& o : before) ids.insert(o.id);
  const bool renumbers = before.size() != after.size();
  if (!root && renumbers)
    for (const Object& o : d.objects())
      if (const auto* g = generatedFrame(o)) {
        const json record = json::parse(g->constructionFrame, nullptr, false);
        for (const auto& h : record.value("inputs", json::object()).value("opening_hosts", json::array())) if (h == json(host)) root = &o;
      }
  if (plan.changes.empty() && !root) return std::nullopt;

  std::map<ObjectId, Object> objects;  // as they will be
  std::vector<Object> added;
  std::set<ObjectId> removed, clean;
  json record;
  std::map<int, int> numbers;             // of the openings: before -> now (-1: gone)
  std::map<std::string, int> numberOf;    // by the opening's id
  if (root) {
    record = json::parse(generatedFrame(*root)->constructionFrame, nullptr, false);
    if (!record.is_object() || !record.contains("inputs") || !record.contains("objects")) record = json();
  }
  bool hostAdded = false;
  if (record.is_object()) {
    json& inputs = record["inputs"];
    json hosts = inputs.value("opening_hosts", json::array());
    const auto was = numbering(d, hosts, host, before);
    const bool keyed = std::any_of(plan.changes.begin(), plan.changes.end(), [](const FollowChange& c) { return starts(c.key, "opening/@"); });
    if (keyed && std::find(hosts.begin(), hosts.end(), json(host)) == hosts.end()) hosts.push_back(host), hostAdded = true;
    const auto is = numbering(d, hosts, host, after);
    if (hostAdded) inputs["opening_hosts"] = hosts;
    for (std::size_t i = 0; i < is.size(); ++i) if (is[i].first == host) numberOf.emplace(is[i].second, static_cast<int>(i));
    const auto numeric = [](const std::string& id) { return !id.empty() && id.find_first_not_of("0123456789") == std::string::npos; };
    for (std::size_t i = 0; i < was.size(); ++i) {
      int to = -1;
      for (std::size_t k = 0; k < is.size() && to < 0; ++k) if (is[k] == was[i]) to = static_cast<int>(k);
      if (to < 0 && was[i].first == host && numeric(was[i].second)) {  // numbered until now: the one of its place and size, else its number
        const auto b = std::find_if(before.begin(), before.end(), [&](const OpeningInfo& o) { return o.id == was[i].second; });
        for (const auto& o : after)
          if (b != before.end() && !ids.count(o.id) && ((o.center.Distance(b->center) < 0.1 && std::abs(o.width - b->width) < 0.1) || (!renumbers && o.index == b->index)) && numberOf.count(o.id)) to = numberOf.at(o.id);
      }
      if (to != static_cast<int>(i)) numbers[static_cast<int>(i)] = to;
    }
  }
  const auto resolved = [&](const std::string& key) {
    if (!starts(key, "opening/@")) return key;
    const auto end = key.find("@/", 9);
    const auto it = numberOf.find(key.substr(9, end - 9));
    return "opening/" + (it == numberOf.end() ? "-" + key.substr(9, 8) : std::to_string(it->second)) + key.substr(end + 1);
  };
  const auto stamped = [&](const Object& o) {
    return record.is_object() && record.at("objects").contains(o.id) && record.at("objects").at(o.id) == construction::frameFingerprint(o);
  };
  Moves exact;
  std::set<std::string> newKeys;
  for (const auto& c : plan.changes)
    if (c.what == FollowChange::What::Removed) {
      removed.insert(c.id);
      if (!c.wasKey.empty()) exact[c.wasKey] = "";
    }
  const std::string label = [&] { const Object* o = d.find(host); return o ? o->name : std::string(); }();
  for (const auto& c : plan.changes) {
    if (c.what == FollowChange::What::Removed) continue;
    const Object* source = d.find(c.id);
    if (!source) continue;
    Object o = *source;
    const std::string key = resolved(c.key);
    gp_Vec start = c.atStart, end = c.atEnd;
    if (c.what == FollowChange::What::Added) {
      o.id = generateObjectId();
      o.locked = false, o.follow.reset();
      for (const char* gone : {"opening_follow_from", "opening_post", "opening_post_of", "module_exception", "opening_jack", "opening_jack_of", "opening_side"}) o.attributes.erase(gone);
      if (!c.note.empty()) {
        o.attributes["opening_post"] = c.note;
        const auto it = std::find_if(after.begin(), after.end(), [&](const OpeningInfo& i) { return c.key.find("@" + i.id + "@") != std::string::npos; });
        if (it != after.end()) o.attributes["opening_post_of"] = label + " 開口" + std::to_string(it->index);
        o.attributes["module_exception"] = "開口の脇の" + c.note + "：面を開口の縁にそろえた柱。柱の位置を通り芯の交点に限る法の決まりは無く、開口の脇の柱は慣行";
      }
      if (columnKind(c.kind)) o.attributes["kind"] = "column";
      // Turned as the wall runs, then moved and made as long as it has to be.
      const gp_Trsf world = d.worldTransform(o);
      Object plain = *source;
      plain.attributes.erase("member_anchor_up"), plain.attributes.erase("member_anchor_side");
      const auto member = c.kind == "column_connection" ? std::nullopt : construction::frameMemberObject(d, plain);
      gp_Pnt a = gp_Pnt(0, 0, 0).Transformed(world), b = a;
      double turn = 0;
      if (member) {
        const auto& m = std::get<LinearMember>(member->recipe.base);
        const gp_Trsf place = d.parentTransform(*source) * member->transform;
        a = m.start.Transformed(place), b = m.end.Transformed(place);
        const auto angle = [](const gp_Vec& v) { return std::atan2(v.Y(), v.X()); };
        const Object* wall = d.find(host);
        const auto line = wall ? construction::wallReferenceLine(*wall, d) : std::nullopt;
        const gp_Vec along = c.kind == "lintel" || c.kind == "window_sill" ? gp_Vec(c.from, c.to) : line ? gp_Vec(line->Direction()) : gp_Vec(1, 0, 0);
        if (std::abs(gp_Dir(gp_Vec(a, b)).Z()) > 0.9) {
          const bool thin = m.section.width <= m.section.depth;
          turn = angle(along) - angle(gp_Vec(thin ? gp::DX() : gp::DY()).Transformed(place));
          turn = std::remainder(turn, M_PI);  // (a section turned half round is the same)
        } else {
          turn = angle(along) - angle(gp_Vec(a, b));
        }
      }
      gp_Trsf rotation;
      if (std::abs(std::remainder(turn, 2 * M_PI)) > 1e-9) rotation.SetRotation(gp_Ax1(a, gp::DZ()), turn);
      const gp_Trsf turned = rotation * world;
      o.transform = d.parentTransform(*source).Inverted() * turned;
      b.Transform(rotation);
      start = gp_Vec(a, c.from), end = member ? gp_Vec(b, c.to) : start;
      if (member && std::get_if<LinearMember>(&o.recipe.base)) {
        auto& m = std::get<LinearMember>(o.recipe.base);
        m.start.Translate(start.Transformed(turned.Inverted())), m.end.Translate(end.Transformed(turned.Inverted()));
        if (!rebuild(o, d.regenContext())) continue;
      } else if (!construction::moveFrameInstance(o, d, turned, start, end)) {
        continue;
      }
    } else if (auto* m = std::get_if<LinearMember>(&o.recipe.base)) {
      const gp_Trsf inverse = d.worldTransform(o).Inverted();
      m->start.Translate(start.Transformed(inverse)), m->end.Translate(end.Transformed(inverse));
      if (!rebuild(o, d.regenContext())) continue;
    } else if (!construction::moveFrameInstance(o, d, d.worldTransform(o), start, end)) {
      continue;
    }
    if (c.what == FollowChange::What::Moved && stamped(*source)) clean.insert(o.id);
    if (c.what == FollowChange::What::Added) clean.insert(o.id);
    if (!key.empty() && key != attr(o, "frame_key")) {
      const std::string was = attr(o, "frame_key");
      if (o.name == attr(o, "kind") + " " + was || c.what == FollowChange::What::Added) o.name = c.kind == "column_connection" ? o.name : attr(o, "kind") + " " + key;
      o.attributes["frame_key"] = key;
      newKeys.insert(key);
      if (c.what == FollowChange::What::Moved) exact[was] = key;
      if (c.what == FollowChange::What::Moved && columnKind(attr(o, "kind"))) {
        if (starts(was, "column/")) {  // it stands at the opening's edge now: it knows the way back
          const gp_Pnt home = c.from.Translated(-c.atStart);
          o.attributes["opening_follow_from"] = json{{"key", was}, {"x", std::round(home.X() * 1000) / 1000}, {"y", std::round(home.Y() * 1000) / 1000}}.dump();
          o.attributes["opening_post"] = "窓柱";
          o.attributes["module_exception"] = "開口の脇の柱：窓・戸に付いて動いた柱。柱の位置を通り芯の交点に限る法の決まりは無く、開口の脇の柱は慣行";
        } else if (starts(key, "column/")) {
          for (const char* gone : {"opening_follow_from", "opening_post", "opening_post_of", "module_exception"}) o.attributes.erase(gone);
        }
      }
    }
    if (c.what == FollowChange::What::Added) added.push_back(std::move(o));
    else objects[o.id] = std::move(o);
  }

  Command command;
  command.name = "Openings And Frame";
  if (record.is_object()) {
    // The other openings' parts by the numbers they have now.
    if (!numbers.empty())
      for (const auto& id : d.subtree(root->id)) {
        if (removed.count(id)) continue;
        const Object* source = d.find(id);
        if (!source) continue;
        const bool moved = objects.count(id) > 0;
        const Object& current = moved ? objects.at(id) : *source;
        const std::string key = attr(current, "frame_key");
        if (!starts(key, "opening/") || newKeys.count(key)) continue;
        bool lost = false;
        const std::string now = keyNow(key, {}, numbers, lost);
        if (now.empty() || now == key) continue;
        if (!moved && stamped(*source)) clean.insert(id);
        Object o = current;
        o.attributes["frame_key"] = now;
        if (o.name == attr(o, "kind") + " " + key) o.name = attr(o, "kind") + " " + now;
        for (const char* of : {"opening_post_of", "opening_jack_of"}) {  // 「壁 24 開口2」: by the wall's own number
          const std::string words = attr(o, of);
          if (!starts(words, label + " 開口")) continue;
          const auto it = std::find_if(numberOf.begin(), numberOf.end(), [&](const auto& n) { return starts(now, "opening/" + std::to_string(n.second) + "/"); });
          for (const auto& i : after) if (it != numberOf.end() && i.id == it->first) o.attributes[of] = label + " 開口" + std::to_string(i.index);
        }
        exact[key] = now;
        objects[id] = std::move(o);
      }
    const auto again = [&](json& j) { j = keysNow(j, exact, numbers); };
    if (record["inputs"].contains("member_sections") && record["inputs"]["member_sections"].is_object()) again(record["inputs"]["member_sections"]);
    if (record.contains("part_places")) again(record["part_places"]);
    if (record.contains("suppressed_keys")) again(record["suppressed_keys"]);
    for (const auto& id : removed) record["objects"].erase(id), record["keys"].erase(id);
    // The grid's columns gone into an opening: they stand again when it leaves.
    json out = json::array();
    for (const auto& o : record.value("opening_follow_out", json::array()))
      if (std::none_of(plan.changes.begin(), plan.changes.end(), [&](const FollowChange& c) { return c.what != FollowChange::What::Removed && c.key == o.value("key", std::string()); })) out.push_back(o);
    for (const auto& c : plan.changes) {
      if (c.what != FollowChange::What::Removed || !columnKind(c.kind)) continue;
      const Object* gone = d.find(c.id);
      const json from = gone ? json::parse(attr(*gone, "opening_follow_from"), nullptr, false) : json();  // moved before: by its place in the grid
      const std::string key = from.is_object() ? from.value("key", std::string()) : c.wasKey;
      if (!starts(key, "column/")) continue;
      out.push_back({{"key", key}, {"x", from.is_object() ? from.value("x", 0.0) : c.from.X()}, {"y", from.is_object() ? from.value("y", 0.0) : c.from.Y()},
                     {"z0", std::min(c.from.Z(), c.to.Z())}, {"z1", std::max(c.from.Z(), c.to.Z())}});
    }
    if (out.empty()) record.erase("opening_follow_out");
    else record["opening_follow_out"] = out;
    const auto stamp = [&](const Object& o) {
      if (clean.count(o.id)) {
        record["objects"][o.id] = construction::frameFingerprint(o);
        if (const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base))
          if (const auto* definition = d.findDefinition(ref->definitionId); definition && !record["definitions"].contains(definition->id))
            record["definitions"][definition->id] = construction::frameDefinitionFingerprint(*definition);
      }
      const std::string key = attr(o, "frame_key");
      if (!key.empty()) record["keys"][o.id] = key;
    };
    for (const auto& [id, o] : objects) if (frameOf(d, *d.find(id)) == root) stamp(o);
    for (const auto& o : added) stamp(o);
    Object frame = *root;
    std::get<GroupNode>(frame.recipe.base).constructionFrame = record.dump();
    if (frame.recipe.base.index() == root->recipe.base.index() && generatedFrame(*root)->constructionFrame != generatedFrame(frame)->constructionFrame) objects[frame.id] = std::move(frame);
    // What the model keeps by a part's key (one frame only: with two the key names no one part).
    if (!exact.empty() || !numbers.empty())
      if (std::count_if(d.objects().begin(), d.objects().end(), [](const Object& o) { return generatedFrame(o) != nullptr; }) == 1) {
        const auto settings = PersistentSettings::of(d.settings());
        auto now = settings;
        const auto kept = [&](std::string& text, const char* within) {
          json all = json::parse(text, nullptr, false);
          if (!all.is_object() || (within && !all.contains(within))) return;
          json& part = within ? all[within] : all;
          const json next = keysNow(part, exact, numbers);
          if (next == part) return;
          part = next, text = all.dump();
        };
        kept(now.frameJoints, "members");
        kept(now.memberCheck, nullptr);
        if (now != settings) command.settings = SettingsDelta{settings, now};
      }
  }
  if (objects.empty() && added.empty() && removed.empty()) return std::nullopt;
  std::vector<ObjectId> order(removed.begin(), removed.end());
  std::sort(order.begin(), order.end(), [&](const ObjectId& a, const ObjectId& b) { return d.indexOf(a) > d.indexOf(b); });
  for (const auto& id : order) if (const Object* o = d.find(id)) command.deltas.push_back({id, *o, std::nullopt, d.indexOf(id)});
  for (auto& [id, o] : objects) if (const Object* was = d.find(id)) command.deltas.push_back({id, *was, std::move(o), d.indexOf(id)});
  for (auto& o : added) command.deltas.push_back({o.id, std::nullopt, o, std::nullopt});
  return command;
}

std::string followJson(const FollowPlan& plan) {
  json moved = json::array(), added = json::array(), removed = json::array(), stays = json::array();
  int fittings = 0;
  for (const auto& c : plan.changes) {
    if (c.kind == "column_connection") {
      ++fittings;
      continue;
    }
    json row = {{"what", c.label}, {"kind", c.kind}, {"key", starts(c.key, "opening/@") ? c.key.substr(c.key.find("@/") + 2) : c.key}};
    if (c.what != FollowChange::What::Added) row["id"] = c.id;
    if (c.what == FollowChange::What::Moved) {
      row["along_mm"] = std::round(c.along * 10) / 10;
      if (c.byHand) row["set_by_hand"] = "kept";
    }
    (c.what == FollowChange::What::Moved ? moved : c.what == FollowChange::What::Added ? added : removed).push_back(row);
  }
  for (const auto& s : plan.stays) {
    json row = {{"what", s.label}, {"at", s.place}, {"why", s.reasons}, {"in_the_opening", s.inTheWay}};
    if (!s.id.empty()) row["id"] = s.id;
    if (!s.done.empty()) row["done"] = s.done;
    stays.push_back(row);
  }
  json out = {{"moved", moved}, {"added", added}, {"removed", removed}, {"stays", stays}, {"fittings", fittings}, {"notes", plan.notes}, {"proposals", plan.proposals}};
  if (plan.moveBy) out["move_along_mm"] = *plan.moveBy;
  if (plan.widthTo) out["width_mm"] = *plan.widthTo;
  return out.dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string followWords(const FollowPlan& plan) {
  std::map<std::string, int> moved, added, removed;
  for (const auto& c : plan.changes) {
    if (c.kind == "column_connection") continue;
    const std::string label = columnKind(c.kind) ? "柱" : c.label;
    ++(c.what == FollowChange::What::Moved ? moved : c.what == FollowChange::What::Added ? added : removed)[label];
  }
  const auto list = [](const std::map<std::string, int>& of) {
    std::string s;
    for (const char* label : {"柱", "まぐさ", "窓台", "まぐさ・窓台の受け", "間柱"})
      if (const auto it = of.find(label); it != of.end()) s += (s.empty() ? "" : "・") + it->first + " " + std::to_string(it->second);
    return s;
  };
  std::string words;
  const auto say = [&](const std::string& s) { words += (words.empty() ? "" : "。") + s; };
  if (const auto s = list(moved); !s.empty()) say(s + " が付いて動きました");
  if (const auto s = list(added); !s.empty()) say(s + " を足しました");
  if (const auto s = list(removed); !s.empty()) say(s + " を外しました");
  for (const auto& s : plan.stays) {
    std::string why;
    for (const auto& r : s.reasons) why += (why.empty() ? "" : "、") + r;
    say((s.inTheWay ? "要確認：" : "") + s.label + (s.place.empty() ? "" : "（" + s.place + "）") + "は動かしていません。訳：" + why +
        (s.inTheWay ? "。いま窓・戸の中に入っています" : "") + (s.done.empty() ? "" : "。" + s.done));
  }
  for (const auto& n : plan.notes) say(n);
  for (const auto& p : plan.proposals) say("案：" + p);
  return words;
}

}  // namespace sbr::doc
