#include "JointPlaces.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

#include <BRepClass3d_SolidClassifier.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>

#include "PrecutTables.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
std::string TimberSize::words() const {
  char text[64];
  std::snprintf(text, sizeof text, "%g×%g", std::round(w * 10) / 10, std::round(d * 10) / 10);
  return text;
}

namespace {
using json = nlohmann::json;

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
  double cz() const { return (z0 + z1) / 2; }
  bool alongX() const { return x1 - x0 >= y1 - y0; }
  bool over(double x, double y, double more) const { return x > x0 - more && x < x1 + more && y > y0 - more && y < y1 + more; }
};
struct Part {
  const Object* object = nullptr;
  std::string kind;
  Box box;
  TimberSize size;
};
std::string attributeOf(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool level(const std::string& kind) {
  static const std::set<std::string> kinds{"rim_beam", "eave_beam", "floor_beam", "roof_beam", "ridge", "purlin"};
  return kinds.count(kind) > 0;
}
double depthOf(const Part& p) { return p.size.known() ? p.size.d : p.box.z1 - p.box.z0; }

// A sloping timber's middle line.
struct Axis {
  double x = 0, y = 0, z = 0;    // its middle
  double ux = 0, uy = 0;         // its run's direction, upwards
  double slope = 0, reach = 0;   // rise / run; half the run
};
std::optional<Axis> axisOf(const TopoDS_Shape& shape, const Box& box) {
  gp_Vec longest(0, 0, 0);
  for (TopExp_Explorer e(shape, TopAbs_EDGE); e.More(); e.Next()) {
    TopoDS_Vertex a, b;
    TopExp::Vertices(TopoDS::Edge(e.Current()), a, b);
    if (a.IsNull() || b.IsNull()) continue;
    const gp_Vec v(BRep_Tool::Pnt(a), BRep_Tool::Pnt(b));
    if (v.Magnitude() > longest.Magnitude()) longest = v;
  }
  if (longest.Z() < 0) longest.Reverse();
  const double run = std::hypot(longest.X(), longest.Y());
  if (run < 1) return std::nullopt;
  Axis a;
  a.x = box.cx(), a.y = box.cy(), a.z = box.cz();
  a.ux = longest.X() / run, a.uy = longest.Y() / run;
  a.slope = longest.Z() / run;
  a.reach = run / 2;
  return a;
}
// Where the sloping one's middle line crosses the level one's in plan, along the first from its middle.
std::optional<double> crossing(const Axis& a, const Box& b, double more) {
  const double vx = b.alongX() ? 1 : 0, vy = b.alongX() ? 0 : 1, det = a.ux * vy - a.uy * vx;
  if (std::abs(det) < 0.2) return std::nullopt;
  const double dx = b.cx() - a.x, dy = b.cy() - a.y;
  const double t = (dx * vy - dy * vx) / det;
  const double px = a.x + a.ux * t, py = a.y + a.uy * t;
  if (std::abs(t) > a.reach + more || !b.over(px, py, 30)) return std::nullopt;
  return t;
}

struct Reader {
  const Document& document;
  std::vector<Part> parts;  // the timbers
  std::multimap<std::string, std::size_t> keys;
  std::vector<std::array<double, 3>> bolts;
  struct Stem {
    int foundation = 0;
    Box box;
    std::vector<TopoDS_Shape> solids;
  };
  std::vector<Stem> stems;
  JointPlaces out;

  explicit Reader(const Document& d) : document(d) {}

  std::optional<Box> boxOf(const Object& o) const {
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) return std::nullopt;
    Box x;
    b.Get(x.x0, x.y0, x.z0, x.x1, x.y1, x.z1);
    const double gap = b.GetGap();
    x.x0 += gap, x.y0 += gap, x.z0 += gap, x.x1 -= gap, x.y1 -= gap, x.z1 -= gap;
    return x;
  }

  void read() {
    std::map<std::string, TimberSize> sizes;
    if (const auto made = construction::takeOff(document)) {
      const json report = json::parse(*made, nullptr, false);
      if (report.is_object() && report.contains("parts"))
        for (const auto& p : report.at("parts"))
          if (p.contains("width_mm") && p.at("width_mm").is_number() && p.contains("depth_mm") && p.at("depth_mm").is_number())
            sizes[p.value("id", std::string())] = {p.at("width_mm").get<double>(), p.at("depth_mm").get<double>()};
    }
    static const std::set<std::string> kinds{"column", "through_column", "sill", "brace", "horizontal_brace", "rafter", "sloped_beam", "rafter_hanger", "roof_post"};
    std::vector<const Object*> roots;
    for (const Object& o : document.objects()) {
      const std::string kind = attributeOf(o, "kind");
      if (const std::string stored = attributeOf(o, "foundation_plan"); !stored.empty()) {
        const json manifest = json::parse(stored, nullptr, false);
        if (manifest.is_object() && manifest.contains("inputs") && manifest.at("inputs").is_object() && manifest.at("inputs").value("type", std::string("strip")) != "pads")
          roots.push_back(&o), out.foundations.push_back({o.name, manifest.at("inputs")});
      }
      if (o.shape.IsNull() || kind.empty()) continue;
      if (kind == "anchor_bolt") {
        if (const auto b = boxOf(o)) bolts.push_back({b->cx(), b->cy(), b->z0});
        continue;
      }
      if (!kinds.count(kind) && !level(kind)) continue;
      const auto b = boxOf(o);
      if (!b) continue;
      Part p{&o, kind, *b, {}};
      if (const auto s = sizes.find(o.id); s != sizes.end()) p.size = s->second;
      if (!p.size.known() && (kind == "column" || kind == "through_column")) p.size = {b->x1 - b->x0, b->y1 - b->y0};
      if (!p.size.known() && (kind == "sill" || level(kind))) p.size = {std::min(b->x1 - b->x0, b->y1 - b->y0), b->z1 - b->z0};
      p.size.w = std::round(p.size.w * 10) / 10, p.size.d = std::round(p.size.d * 10) / 10;
      if (const std::string key = attributeOf(o, "frame_key"); !key.empty()) keys.insert({key, parts.size()});
      parts.push_back(std::move(p));
    }
    for (const Object& o : document.objects()) {
      if (attributeOf(o, "kind") != "foundation_stem" || o.shape.IsNull()) continue;
      const auto root = std::find_if(roots.begin(), roots.end(), [&](const Object* r) { return document.isAncestor(r->id, o.id) || attributeOf(o, "foundation_owner") == r->id; });
      const auto b = boxOf(o);
      if (root == roots.end() || !b) continue;
      Stem s;
      s.foundation = static_cast<int>(root - roots.begin()), s.box = *b;
      for (TopExp_Explorer e(document.worldShape(o), TopAbs_SOLID); e.More(); e.Next()) s.solids.push_back(e.Current());
      stems.push_back(std::move(s));
    }
  }

  // The column of a storey at a place: the lowest at the first, a through one or the highest at the others.
  const Part* columnAt(double x, double y, int storey) const {
    std::vector<const Part*> here;
    for (const Part& p : parts)
      if ((p.kind == "column" || p.kind == "through_column") && std::hypot(p.box.cx() - x, p.box.cy() - y) < 60) here.push_back(&p);
    if (here.empty()) return nullptr;
    std::sort(here.begin(), here.end(), [](const Part* a, const Part* b) { return a->box.z0 < b->box.z0; });
    if (storey > 1)
      for (const Part* p : here)
        if (p->kind == "through_column") return p;
    return storey > 1 ? here.back() : here.front();
  }
  // The level member a column's end is at: `z` its end; under: the member is over it.
  const Part* memberAt(double x, double y, double z, bool under, bool sill) const {
    const Part* best = nullptr;
    const auto off = [&](const Part& p) { return std::round(std::abs((under ? p.box.z0 : p.box.z1) - z) / 5); };
    for (const double more : {10.0, 70.0}) {
      for (const Part& p : parts) {
        if (sill ? p.kind != "sill" : !level(p.kind) && (under || p.kind != "sill")) continue;
        if (off(p) > 8 || !p.box.over(x, y, more)) continue;
        if (!best || off(p) < off(*best) || (off(p) == off(*best) && depthOf(p) > depthOf(*best))) best = &p;
      }
      if (best) break;
    }
    return best;
  }
  void foundationAt(ColumnEndPlace& e, double sillBottom) {
    constexpr double kAway = 250, kDown = 90;
    for (const Stem& s : stems) {
      if (!s.box.over(e.x, e.y, 5) || s.box.z0 > sillBottom) continue;
      const double z = std::min(sillBottom - kDown, s.box.z1 - 30);
      const auto inside = [&](double x, double y) {
        if (!s.box.over(x, y, 0)) return false;
        for (const TopoDS_Shape& solid : s.solids)
          if (BRepClass3d_SolidClassifier c(solid, gp_Pnt(x, y, z), 0.1); c.State() == TopAbs_IN || c.State() == TopAbs_ON) return true;
        return false;
      };
      if (!inside(e.x, e.y)) continue;
      e.foundation = s.foundation;
      for (int k = 0; k < 4; ++k) {
        const double dx = k == 0 ? 1 : k == 2 ? -1 : 0, dy = k == 1 ? 1 : k == 3 ? -1 : 0;
        e.stem[static_cast<std::size_t>(k)] = inside(e.x + dx * kAway, e.y + dy * kAway);
        double nearest = 0;
        for (const auto& b : bolts) {
          const double along = (b[0] - e.x) * dx + (b[1] - e.y) * dy, off = std::abs((b[0] - e.x) * dy) + std::abs((b[1] - e.y) * dx);
          if (off < 40 && along > 1 && along < 600 && (nearest == 0 || along < nearest)) nearest = along;
        }
        e.bolt[static_cast<std::size_t>(k)] = nearest;
      }
      return;
    }
  }
  void columnEnd(const Part& column, ColumnEndPlace::At at, ColumnEndPlace e) {
    e.at = at, e.column = column.size, e.through = column.kind == "through_column";
    e.x = column.box.cx(), e.y = column.box.cy();
    const bool sill = at == ColumnEndPlace::At::Sill, under = at == ColumnEndPlace::At::Under;
    const Part* member = memberAt(e.x, e.y, under ? column.box.z1 : column.box.z0, under, sill);
    if (member) e.member = member->size;
    if (sill) foundationAt(e, member ? member->box.z0 : column.box.z0);
    out.columnEnds.push_back(std::move(e));
  }
  void columns() {
    const auto made = construction::columnNValues(document);
    const json n = made ? json::parse(*made, nullptr, false) : json();
    std::map<std::string, int> storeys;  // a floor's id: its storey
    const auto end = [&](const json& c, const std::string& mark, bool head, int storey) {
      if (mark.size() <= 2 || mark.front() != '(') return;  // (a through column's middle)
      const json place = c.value("at", json::array());
      ColumnEndPlace e;
      e.mark = mark;
      e.where = c.value("floor", std::string());
      if (place.size() == 2) e.x = place[0].get<double>(), e.y = place[1].get<double>(), e.where += " " + gridPlace(document, e.x, e.y);
      const auto at = head ? ColumnEndPlace::At::Under : storey > 1 ? ColumnEndPlace::At::Over : ColumnEndPlace::At::Sill;
      const Part* column = place.size() == 2 ? columnAt(e.x, e.y, storey) : nullptr;
      if (column) columnEnd(*column, at, std::move(e));
      else e.at = at, out.columnEnds.push_back(std::move(e));  // (a wall's inputs with no frame's column there)
    };
    if (n.is_object()) {
      for (const auto& c : n.value("columns", json::array())) {
        const int storey = c.value("storey", 1);
        if (c.value("status", std::string()) != "evaluated") {
          ++out.openColumns;
          continue;
        }
        for (const bool head : {true, false}) end(c, c.value(head ? "head" : "foot", std::string()), head, storey);
      }
      // The marks put at the columns with no bearing wall (set_column_joints): the same figures.
      for (json c : n.value("others", json::array())) {
        const json put = c.value("installed", json::object());
        const int storey = c.value("storey", 1);
        for (const char* key : {"head", "foot"})
          if (put.contains(key) && put.at(key).is_string()) {
            const std::size_t before = out.columnEnds.size();
            end(c, put.at(key).get<std::string>(), std::string(key) == "head", storey);
            if (out.columnEnds.size() > before) out.columnEnds.back().where = kOtherColumn;
          }
      }
    }
    if (!out.columnEnds.empty()) return;
    // No N value: every column's ends.
    double lowest = 1e300;
    for (const Part& p : parts)
      if (p.kind == "column" || p.kind == "through_column") lowest = std::min(lowest, p.box.z0);
    for (std::size_t k = 0; k < parts.size(); ++k) {
      const Part& p = parts[k];
      if (p.kind != "column" && p.kind != "through_column") continue;
      columnEnd(p, p.box.z0 < lowest + 500 ? ColumnEndPlace::At::Sill : ColumnEndPlace::At::Over, {});
      columnEnd(p, ColumnEndPlace::At::Under, {});
    }
  }
  void beams() {
    for (const Object& o : document.objects()) {
      if (attributeOf(o, "kind") != "beam_end_plate" || o.shape.IsNull()) continue;
      const auto b = boxOf(o);
      if (!b) continue;
      const double x = b->cx(), y = b->cy(), z = b->cz();
      BeamEndPlace e;
      std::string key = attributeOf(o, "frame_key");
      if (const auto at = key.rfind("/fitting/"); at != std::string::npos) key.resize(at);
      const Part* beam = nullptr;
      for (auto [it, last] = keys.equal_range(key); it != last; ++it)
        if (parts[it->second].box.over(x, y, 250)) beam = &parts[it->second];
      if (!beam)  // (cut into pieces under other names: the one that ends here)
        for (const Part& p : parts) {
          if (!level(p.kind) || !p.box.over(x, y, 60) || p.box.z0 > z + 100 || p.box.z1 < z - 100) continue;
          const double end = p.box.alongX() ? std::min(std::abs(p.box.x0 - x), std::abs(p.box.x1 - x)) : std::min(std::abs(p.box.y0 - y), std::abs(p.box.y1 - y));
          if (end < 120) beam = &p;
        }
      if (beam) {
        e.beam = beam->size, e.cornerBrace = beam->kind == "horizontal_brace";
        e.roofBrace = e.cornerBrace && beam->object->layer.find("床組") == std::string::npos;
      }
      const Part* carrier = nullptr;
      for (const Part& p : parts)  // at its side, under its top (there the eaves' beam lies on it)
        if (p.kind == "through_column" && p.box.over(x, y, 150) && z < p.box.z1 - 300) carrier = &p, e.onThrough = true;
      if (!carrier && beam)
        for (const Part& p : parts) {
          if (&p == beam || (!level(p.kind) && p.kind != "sill") || !p.box.over(x, y, 30)) continue;
          if (std::min(p.box.z1, beam->box.z1) - std::max(p.box.z0, beam->box.z0) < 20) continue;
          if (!e.cornerBrace && p.box.alongX() == beam->box.alongX()) continue;  // (the beam's own next length)
          if (!carrier || depthOf(p) > depthOf(*carrier)) carrier = &p;
        }
      if (carrier) e.carrier = carrier->size;
      out.beamEnds.push_back(e);
    }
  }
  void braces() {
    for (const Part& p : parts) {
      if (p.kind != "brace") continue;
      // Its lowest corners' middle.
      double x = 0, y = 0;
      int n = 0;
      for (TopExp_Explorer v(document.worldShape(*p.object), TopAbs_VERTEX); v.More(); v.Next()) {
        const gp_Pnt q = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
        if (q.Z() < p.box.z0 + 20) x += q.X(), y += q.Y(), ++n;
      }
      if (n == 0) continue;
      x /= n, y /= n;
      BraceFootPlace e;
      e.brace = {std::min(p.size.w, p.size.d), std::max(p.size.w, p.size.d)};
      const Part *column = nullptr, *member = memberAt(x, y, p.box.z0, false, false);
      double nearest = 1e300;
      for (const Part& c : parts) {
        if ((c.kind != "column" && c.kind != "through_column") || c.box.z0 > p.box.z0 + 60 || c.box.z1 < p.box.z0 + 60) continue;
        const double away = std::hypot(c.box.cx() - x, c.box.cy() - y);
        if (away < 300 && away < nearest) nearest = away, column = &c;
      }
      if (column) e.column = column->size;
      if (member) e.member = member->size, e.onSill = member->kind == "sill";
      out.braceFeet.push_back(e);
    }
  }
  void sills() {
    for (const Object& o : document.objects()) {
      if (attributeOf(o, "kind") != "joint" || o.shape.IsNull() || attributeOf(o, "frame_key").rfind("sill/", 0) != 0) continue;
      const auto b = boxOf(o);
      if (!b) continue;
      SillJointPlace e;
      e.joint = o.id;
      const Part *sill = nullptr, *column = nullptr;
      for (const Part& p : parts)
        if (p.kind == "sill" && p.box.over(b->cx(), b->cy(), 10) && std::abs(p.box.z1 - b->cz()) < 200) sill = &p;
      double nearest = 500;
      for (const Part& c : parts) {
        if ((c.kind != "column" && c.kind != "through_column") || !sill || std::abs(c.box.z0 - sill->box.z1) > 40) continue;
        const double away = std::hypot(c.box.cx() - b->cx(), c.box.cy() - b->cy());
        if (away < nearest) nearest = away, column = &c;
      }
      if (sill) e.sill = sill->size;
      if (column) {
        e.column = column->size;
        ColumnEndPlace at;
        at.x = b->cx(), at.y = b->cy();
        foundationAt(at, sill->box.z0);
        e.foundation = at.foundation;
      }
      out.sillJoints.push_back(e);
    }
  }
  void roof() {
    for (const Part& p : parts) {
      if (p.kind != "roof_post") continue;
      RoofPostPlace e;
      e.post = p.size;
      if (const Part* m = memberAt(p.box.cx(), p.box.cy(), p.box.z0, false, false)) e.under = m->size;
      if (const Part* m = memberAt(p.box.cx(), p.box.cy(), p.box.z1, true, false)) e.over = m->size, e.ridge = m->kind == "ridge";
      out.roofPosts.push_back(e);
    }
    struct Seat {
      std::size_t place;
      const Part* bearer;
      double ux, uy;
    };
    std::vector<Seat> seats;
    for (const Part& p : parts) {
      if (p.kind != "rafter" && p.kind != "sloped_beam") continue;
      const auto axis = axisOf(document.worldShape(*p.object), p.box);
      if (!axis || !p.size.known()) continue;
      const double plumb = p.size.d * std::sqrt(1 + axis->slope * axis->slope);
      const bool nobori = p.kind == "sloped_beam";
      const std::string low = nobori ? attributeOf(*p.object, "low_end") : std::string(), high = nobori ? attributeOf(*p.object, "high_end") : std::string();
      for (const Part& b : parts) {
        const bool plate = b.kind == "eave_beam" || b.kind == "rim_beam", ridge = b.kind == "ridge";
        if (!plate && !ridge && b.kind != "purlin" && b.kind != "rafter_hanger") continue;
        const auto t = crossing(*axis, b.box, b.size.w + 60);
        if (!t) continue;
        SlopePlace e;
        e.over = p.kind, e.under = b.kind, e.top = p.size, e.bearer = b.size, e.slope = axis->slope;
        e.sink = b.box.z1 - (axis->z + axis->slope * *t - plumb / 2);
        if (nobori) {
          // Its ends by what it says it is made to; let into the bearer, or stopped at its face.
          const bool lower = *t < 0;  // (its run goes upwards)
          if (e.sink < -40 || e.sink > plumb + b.size.d) continue;
          if (lower && low == "eave" && plate) e.under = "eave_beam", e.joint = attributeOf(*p.object, "eave_joint"), e.hardware = attributeOf(*p.object, "eave_hardware");
          else if (!lower && high == "ridge" && ridge) e.joint = attributeOf(*p.object, "ridge_joint"), e.hardware = attributeOf(*p.object, "ridge_hardware");
          else continue;
        } else if (std::abs(e.sink) > 60) {
          continue;
        }
        seats.push_back({out.slopes.size(), &b, axis->ux, axis->uy});
        out.slopes.push_back(std::move(e));
      }
    }
    for (const Seat& a : seats)
      for (const Seat& b : seats)
        if (a.bearer == b.bearer && a.ux * b.ux + a.uy * b.uy < -0.5) out.slopes[a.place].pair = true;
  }
};
}  // namespace

JointPlaces jointPlaces(const Document& document) {
  return document.kept<JointPlaces>("joint_places", [&] {
    Reader r(document);
    r.read();
    r.columns(), r.beams(), r.braces(), r.sills(), r.roof();
    return std::move(r.out);
  });
}
}  // namespace sbr::doc
