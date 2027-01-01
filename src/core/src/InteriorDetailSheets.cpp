// The construction set's 展開図 (InteriorDetailSheets.h).
#include "sbr/doc/InteriorDetailSheets.h"
#include "MaterialMark.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>

#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <Bnd_Box.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Cylinder.hxx>

#include "InteriorRooms.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using interior::Room;

const std::string kOpen = "未入力";
constexpr double kScale = 50.0;       // 建築工事設計図書作成基準 4.2: 展開図 1/30 又は 1/50 (docs/lanes/kanabakari.md)
constexpr double kBeside = 150.0;     // how much of the walls, the floor and the ceiling round the room is drawn (mm)
constexpr double kClose = 200.0;      // devices nearer than this along the wall share a distance (mm)
constexpr double kLook[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
const char* const kLetters[4] = {"a", "b", "c", "d"};
// mm on paper
constexpr double kMark = 2.5, kCaption = 3.5, kTier = 5.0;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (std::llround(v) < 0 ? "-" : "") + d;
}
double wordsWidth(const std::string& text, double height) {  // mm on paper
  double w = 0;
  for (const unsigned char c : text) w += c >= 0xE0 ? 1.0 : c < 0x80 ? 0.6 : 0.0;
  return w * height;
}

struct Rect {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(double x, double y) { x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y); }
  bool hits(const Rect& o, double gap) const { return x0 < o.x1 + gap && x1 > o.x0 - gap && y0 < o.y1 + gap && y1 > o.y0 - gap; }
  bool holds(const gp_Pnt2d& p) const { return p.X() > x0 && p.X() < x1 && p.Y() > y0 && p.Y() < y1; }
};
Rect around(double x, double y, double w, double h) { return {x - w / 2, y - h / 2, x + w / 2, y + h / 2}; }

Item segment(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b, double width = 0) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  i.width = width;
  return i;
}
Item words(const gp_Pnt2d& at, const std::string& text, double height, int hAlign = 1, int vAlign = 1) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.points = {at};
  i.text = text;
  i.height = height;
  i.hAlign = hAlign;
  i.vAlign = vAlign;
  return i;
}
// Round the words: a ring for a part's symbol, a long one for an opening's mark (as on the 建具キープラン).
Item ring(const Rect& box) {
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = Pen::Text;
  i.closed = true;
  const double r = (box.y1 - box.y0) / 2, cy = (box.y0 + box.y1) / 2, pi = std::acos(-1.0);
  for (int k = 0; k <= 12; ++k) i.points.push_back(gp_Pnt2d(box.x1 - r + r * std::cos(-pi / 2 + pi * k / 12), cy + r * std::sin(-pi / 2 + pi * k / 12)));
  for (int k = 0; k <= 12; ++k) i.points.push_back(gp_Pnt2d(box.x0 + r + r * std::cos(pi / 2 + pi * k / 12), cy + r * std::sin(pi / 2 + pi * k / 12)));
  return i;
}

// ---- the room's looks

struct Edge {
  gp_Pnt2d a, b;       // across the look, along the look (from the marker)
  bool faces = false;  // its room side is towards the viewer
  double at(double u) const { return a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X()); }
  bool over(double u) const { return (a.X() > u) != (b.X() > u); }
};
std::vector<Edge> edgesSeen(const std::vector<gp_Pnt>& outline, const gp_Pnt& marker, int side) {
  std::vector<gp_Pnt2d> points;
  const double lx = kLook[side][0], ly = kLook[side][1];
  for (const gp_Pnt& p : outline) {
    const double x = p.X() - marker.X(), y = p.Y() - marker.Y();
    points.push_back(gp_Pnt2d(x * ly - y * lx, x * lx + y * ly));  // right of the look, along it
  }
  double area = 0;
  for (std::size_t i = 0; i < points.size(); ++i) {
    const gp_Pnt2d &p = points[i], &q = points[(i + 1) % points.size()];
    area += p.X() * q.Y() - q.X() * p.Y();
  }
  std::vector<Edge> out;
  for (std::size_t i = 0; i < points.size(); ++i) {
    Edge e{points[i], points[(i + 1) % points.size()]};
    const double length = e.a.Distance(e.b);
    if (length < 1e-6) continue;
    // Anticlockwise: the outside is to the right of the way along it, (dy, -dx).
    e.faces = -(e.b.X() - e.a.X()) / length * (area > 0 ? 1 : -1) > 0.3;
    out.push_back(e);
  }
  return out;
}
// The nearest edge met from (u, d) along the look.
const Edge* metFrom(const std::vector<Edge>& edges, double u, double d) {
  const Edge* best = nullptr;
  for (const Edge& e : edges)
    if (e.over(u) && e.at(u) > d + 1e-6 && (!best || e.at(u) < best->at(u))) best = &e;
  return best;
}
// The part of the line at depth d that is in the room, round u.
std::optional<std::pair<double, double>> partAt(const std::vector<Edge>& edges, double u, double d) {
  std::vector<double> hits;
  for (const Edge& e : edges)
    if ((e.a.Y() > d) != (e.b.Y() > d)) hits.push_back(e.a.X() + (e.b.X() - e.a.X()) * (d - e.a.Y()) / (e.b.Y() - e.a.Y()));
  std::sort(hits.begin(), hits.end());
  for (std::size_t k = 0; k + 1 < hits.size(); k += 2)
    if (u > hits[k] && u < hits[k + 1]) return std::make_pair(hits[k], hits[k + 1]);
  return std::nullopt;
}

// ---- what a room is

struct RoomPlan {
  Room room;
  std::vector<InteriorLook> looks;
};

struct Solid {  // the furniture the model has: a body (or a group) that is no part of the building
  std::string name;
  double x0, y0, z0, x1, y1, z1;
};
std::vector<Solid> furnitureOf(const Document& document) {
  std::vector<Solid> out;
  std::map<ObjectId, std::size_t> groups;
  for (const Object& o : document.objects()) {
    if (o.isContainer() || o.shape.IsNull() || !document.isVisible(o.id) || !attr(o, "kind").empty()) continue;
    if (!TopExp_Explorer(o.shape, TopAbs_SOLID).More()) continue;
    // Its outermost group, when the whole of it is no part of the building either.
    const Object* top = &o;
    bool building = false;
    for (const Object* p = &o; p && !p->parent.empty();) {
      p = document.find(p->parent);
      if (!p) break;
      building = building || !attr(*p, "kind").empty() || !attr(*p, "frame_key").empty();
      top = p;
    }
    if (building) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    Solid s{top->name, 0, 0, 0, 0, 0, 0};
    box.Get(s.x0, s.y0, s.z0, s.x1, s.y1, s.z1);
    if (top != &o) {
      const auto [it, fresh] = groups.emplace(top->id, out.size());
      if (!fresh) {
        Solid& g = out[it->second];
        g.x0 = std::min(g.x0, s.x0), g.y0 = std::min(g.y0, s.y0), g.z0 = std::min(g.z0, s.z0);
        g.x1 = std::max(g.x1, s.x1), g.y1 = std::max(g.y1, s.y1), g.z1 = std::max(g.z1, s.z1);
        continue;
      }
    }
    out.push_back(s);
  }
  return out;
}

// Lane furniture1: the stairs' own handrails (their bars' axes, from the stairs' bodies).
struct Rail {
  gp_Pnt a, b;
};
std::vector<Rail> railsOf(const Document& document) {
  std::vector<Rail> out;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const auto stair = stairInWorld(document, o);
    if (!stair || stair->handrail == "none") continue;
    for (TopExp_Explorer e(document.worldShape(o), TopAbs_FACE); e.More(); e.Next()) {
      const BRepAdaptor_Surface face(TopoDS::Face(e.Current()));
      if (face.GetType() != GeomAbs_Cylinder) continue;
      const gp_Cylinder bar = face.Cylinder();
      if (bar.Radius() > 40.0 || std::abs(bar.Axis().Direction().Z()) > 0.99) continue;  // (a spiral stair's post)
      const gp_Vec along(bar.Axis().Direction());
      out.push_back({bar.Location().Translated(along * face.FirstVParameter()), bar.Location().Translated(along * face.LastVParameter())});
    }
  }
  return out;
}

// Lane refcompare3: the grid lines, so that a wall's face can be found on the plan.
struct Axis {
  std::string name;
  gp_Pnt on;
  gp_Dir along;
};
std::vector<Axis> axesOf(const Document& document) {
  std::vector<Axis> out;
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id)) continue;
    const gp_Trsf w = document.worldTransform(o);
    for (const GridAxis& a : node->grid->x) out.push_back({a.name, gp_Pnt(a.offset, 0, 0).Transformed(w), gp::DY().Transformed(w)});
    for (const GridAxis& a : node->grid->y) out.push_back({a.name, gp_Pnt(0, a.offset, 0).Transformed(w), gp::DX().Transformed(w)});
  }
  return out;
}
bool isAirKind(const std::string& kind) { return kind == "supply_vent" || kind == "exhaust_fan" || kind == "range_hood"; }

struct House {  // read once for all the rooms
  const Document& document;
  BuildUps codes;
  std::vector<OpeningRow> openings;
  std::vector<LightDevice> devices;
  LightModel light;
  std::vector<FixtureInfo> fixtures;
  std::vector<Solid> furniture;
  std::vector<FurnishingInfo> furnishings;  // lane furniture1
  std::vector<Rail> rails;
  std::vector<Axis> axes;                          // lane refcompare3
  std::vector<EarthFloorShape> earth;              // lane refcompare3: the parts of rooms that are earth floors
  std::vector<Modeler::DeviceInfo> air;            // lane refcompare3: the vents, the fans and the hoods
  std::vector<gp_Pnt> voids;                       // lane workset3: a point in each 吹抜け of a storey above
  // The earth floor that is a part of the room, under its floor; none when the whole room is one.
  const EarthFloorShape* earthIn(const Room& r) const {
    for (const EarthFloorShape& e : earth)
      if (e.room == r.info.id && !e.whole && e.outline.size() >= 3 && e.top() < r.floor - 1.0) return &e;
    return nullptr;
  }
  explicit House(const Document& d)
      : document(d), codes(buildUps(d)), openings(openingSchedule(d).rows), devices(lightDevicesIn(d)), light(lightModel(d)),
        fixtures(fixturesIn(d)), furniture(furnitureOf(d)),
        furnishings(furnishingsIn(d)), rails(railsOf(d)), axes(axesOf(d)), earth(earthFloorsIn(d)) {
    for (Modeler::DeviceInfo& a : Modeler::devicesIn(d))
      if (isAirKind(a.kind) && a.airflow) air.push_back(std::move(a));
    for (const RoomInfo& i : Modeler::roomsIn(d))
      if (const Object* o = i.closed ? d.find(i.id) : nullptr; o && isVoidRoom(i.name, roomFinishOf(*o).use)) voids.push_back(i.at);
  }
  // Whether the room is open to the storey above in a part of it.
  bool openAbove(const Room& r) const {
    return std::any_of(voids.begin(), voids.end(), [&](const gp_Pnt& p) {
      if (p.Z() < r.floor + 1000.0 || p.Z() > r.floor + 4500.0) return false;
      bool in = false;
      for (std::size_t i = 0, n = r.outline.size(); i < n; ++i) {
        const gp_Pnt &a = r.outline[i], &b = r.outline[(i + 1) % n];
        if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < a.X() + (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y())) in = !in;
      }
      return in;
    });
  }
};

// ---- one look, drawn

struct Drawn {
  draw::View view;       // moved so that its box's lower left is at 0, 0
  double width = 0, height = 0;  // mm of the model
  double floorAt = 0;            // its floor over the box's bottom
  std::set<std::string> walls;   // the walls' symbols met
  bool bareWall = false;         // a wall met without a build-up
  bool close = false;            // devices so near one another that one distance is given for them
  int guides = 0;                // devices whose height is still the usual one (目安)
  int proposed = 0;              // lane refcompare4: devices still 案
  bool fixtures = false, hood = false;
  bool offWall = false;          // lane drawsmall3: a fan or a hood standing off the wall its air goes to
  bool air = false;              // lane refcompare3: vents, fans or hoods marked
  bool furnishings = false, backing = false, backingOpen = false;  // lane furniture1: 造作, 下地の補強, its material 未入力
  std::vector<std::string> unplaced;  // marks that found no clear place
};

bool holds(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
// Lane refcompare3: the parts of the look whose wall stands on the earth floor.
std::vector<std::pair<double, double>> earthAlong(const EarthFloorShape& earth, const Room& r, const InteriorLook& look) {
  const std::vector<Edge> edges = edgesSeen(r.outline, r.info.at, look.side);
  const gp_Vec way(kLook[look.side][0], kLook[look.side][1], 0), right(way.Y(), -way.X(), 0);
  std::vector<std::pair<double, double>> out;
  constexpr double kStep = 5.0;
  bool open = false;
  for (double u = look.u0 + kStep / 2; u < look.u1; u += kStep) {
    const Edge* e = metFrom(edges, u, look.depth);
    const gp_Pnt foot = e ? gp_Pnt(r.info.at.X(), r.info.at.Y(), 0).Translated(right * u + way * (e->at(u) - 20.0)) : gp_Pnt();
    const bool in = e && holds(earth.outline, foot.X(), foot.Y());
    if (in && !open) out.push_back({u - kStep / 2, u});
    if (in) out.back().second = std::min(u + kStep / 2, look.u1);
    open = in;
  }
  return out;
}

draw::ViewSpec specOf(const Room& r, const InteriorLook& look, double lowest = 1e300) {
  const gp_Vec way(kLook[look.side][0], kLook[look.side][1], 0);
  const gp_Pnt at = gp_Pnt(r.info.at.X(), r.info.at.Y(), 0).Translated(way * look.depth);
  draw::ViewSpec spec = draw::sectionView(at, gp_Dir(-way));
  spec.paperScale = spec.hatchScale = kScale;
  spec.annotations = spec.grid = spec.levels = false;
  spec.withoutSite = true;
  spec.sectionDepth = look.far - look.depth + 40.0;  // to just past the farthest face: its openings' edges are seen
  // Over a ceiling that is only a height, nothing: what is above it is not the room's.
  const double over = r.ceiling && !r.board && !r.sloped ? 0.0 : kBeside;
  spec.window = std::array<double, 4>{look.u0 - (look.open0() ? 0.0 : kBeside), std::min(r.floor - kBeside, lowest), look.u1 + (look.open1() ? 0.0 : kBeside), r.top + over};
  return spec;
}

// What one look can see of the model, as a model of its own: a view cuts and hides every body it is given, seen or not
// (例題H: minutes for its 75 looks at the whole house).
Document partSeen(const House& house, const Room& r, const InteriorLook& look, const draw::ViewSpec& spec) {
  const Document& document = house.document;
  const gp_Vec way(kLook[look.side][0], kLook[look.side][1], 0), right(way.Y(), -way.X(), 0);
  const auto& w = *spec.window;
  Bnd_Box near;
  for (const double u : {w[0], w[2]})
    for (const double d : {look.depth, look.depth + spec.sectionDepth})
      for (const double z : {w[1], w[3]}) near.Add(gp_Pnt(r.info.at.X(), r.info.at.Y(), z).Translated(right * u + way * d));
  near.Enlarge(5.0);
  std::set<ObjectId> taken;
  for (const Object& o : document.objects()) {
    if (o.isContainer() || !document.isVisible(o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.IsOut(near)) continue;
    for (const Object* at = &o; at && taken.insert(at->id).second;) at = at->parent.empty() ? nullptr : document.find(at->parent);
  }
  Document out;  // not a copy: the document's listeners are the window's
  out.settings() = document.settings();
  for (const Material& m : document.materials()) out.putMaterial(m);
  for (const ComponentDefinition& d : document.definitions()) out.putDefinition(d);
  std::vector<std::pair<Object, std::optional<std::size_t>>> objects;
  for (const Object& o : document.objects())
    if (taken.count(o.id)) objects.push_back({o, std::nullopt});
  // Lane furniture1: the room's own 造作 as plain bodies (no drawing shows a 造作: Drawing.cpp, selected()).
  for (auto& [o, at] : objects)
    if (std::any_of(house.furnishings.begin(), house.furnishings.end(), [&](const FurnishingInfo& f) { return f.id == o.id && f.room == r.info.id; }))
      o.attributes.erase("kind"), o.attributes.erase(kFurnishing);
  out.insertMany(std::move(objects));
  return out;
}

class Sheeted {  // the places taken on one look
 public:
  explicit Sheeted(draw::View& v) : view(v) {}
  void take(const Rect& r) { taken.push_back(r); }
  void lineOver(const gp_Pnt2d& a, const gp_Pnt2d& b) {
    const int n = 1 + static_cast<int>(a.Distance(b) / (0.5 * kScale));
    for (int k = 0; k <= n; ++k) points.push_back(a.Translated(gp_Vec2d(a, b) * (static_cast<double>(k) / n)));
  }
  void linesOfView() {
    for (const Item& i : view.items)
      if (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline)
        for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k) lineOver(i.points[k], i.points[(k + 1) % i.points.size()]);
  }
  void shun(const Rect& r) { shunned.push_back(r); }  // better not over these (an opening, for the wall's mark)
  // The middle of a box w x h within `in`, nearest `want`, off everything taken, over as few lines as can be.
  std::optional<gp_Pnt2d> place(double w, double h, const Rect& in, const gp_Pnt2d& want) const {
    std::optional<gp_Pnt2d> best;
    double least = 1e300;
    const double step = 0.5 * kScale;
    const double x0 = in.x0 + w / 2, x1 = in.x1 - w / 2, y0 = in.y0 + h / 2, y1 = in.y1 - h / 2;
    if (x1 < x0 || y1 < y0) return best;
    const int nx = static_cast<int>((x1 - x0) / step), ny = static_cast<int>((y1 - y0) / step);
    for (int i = -1; i <= nx; ++i)
      for (int j = -1; j <= ny; ++j) {
        const gp_Pnt2d p(i < 0 ? std::clamp(want.X(), x0, x1) : x0 + i * step, j < 0 ? std::clamp(want.Y(), y0, y1) : y0 + j * step);
        double cost = p.Distance(want) / kScale;
        if (cost >= least) continue;
        const Rect box = around(p.X(), p.Y(), w, h);
        if (std::any_of(taken.begin(), taken.end(), [&](const Rect& t) { return box.hits(t, 0.7 * kScale); })) continue;
        for (const gp_Pnt2d& q : points)
          if (box.holds(q)) cost += 1.5;
        for (const Rect& t : shunned)
          if (box.hits(t, 0)) cost += 40.0;
        if (cost < least) least = cost, best = p;
      }
    return best;
  }
  void write(const gp_Pnt2d& at, const std::string& text, double height) {
    const Rect box = around(at.X(), at.Y(), wordsWidth(text, height) * kScale, height * kScale);
    take(box);
    view.blanks.push_back({gp_Pnt2d(box.x0, box.y0), gp_Pnt2d(box.x1, box.y1)});
    view.items.push_back(words(at, text, height));
  }
  void mark(const gp_Pnt2d& at, const std::string& text, double w, double h) {
    const Rect box = around(at.X(), at.Y(), w, h);
    take(box);
    view.blanks.push_back({gp_Pnt2d(box.x0 + h * 0.18, box.y0 + h * 0.16), gp_Pnt2d(box.x1 - h * 0.18, box.y1 - h * 0.16)});
    view.items.push_back(ring(box));
    view.items.push_back(words(at, text, kMark));
  }
  draw::View& view;
  std::vector<Rect> taken, shunned;
  std::vector<gp_Pnt2d> points;
};
double ringSize(const std::string& code) { return std::max(5.0, wordsWidth(code, kMark) + 1.8) * kScale; }

// The parts of [a, b] outside `holes`.
std::vector<std::pair<double, double>> without(double a, double b, std::vector<std::pair<double, double>> holes) {
  std::vector<std::pair<double, double>> out;
  std::sort(holes.begin(), holes.end());
  double from = a;
  for (const auto& [h0, h1] : holes) {
    if (h1 <= from) continue;
    if (h0 >= b) break;
    if (h0 > from + 1.0) out.push_back({from, h0});
    from = std::max(from, h1);
  }
  if (b > from + 1.0) out.push_back({from, b});
  return out;
}

// Lane workset3: the largest upright rectangle of `whole` that none of `before` covers, and the share of the whole that is seen.
std::pair<Rect, double> seenOf(const Rect& whole, const std::vector<Rect>& before) {
  if (before.empty()) return {whole, 1.0};
  std::vector<double> xs{whole.x0, whole.x1}, ys{whole.y0, whole.y1};
  for (const Rect& b : before) {
    for (const double x : {b.x0, b.x1}) xs.push_back(std::clamp(x, whole.x0, whole.x1));
    for (const double y : {b.y0, b.y1}) ys.push_back(std::clamp(y, whole.y0, whole.y1));
  }
  std::sort(xs.begin(), xs.end()), std::sort(ys.begin(), ys.end());
  const auto free = [&](const Rect& r) { return r.x1 - r.x0 > 0.1 && r.y1 - r.y0 > 0.1 && std::none_of(before.begin(), before.end(), [&](const Rect& b) { return r.hits(b, -0.05); }); };
  const auto area = [](const Rect& r) { return (r.x1 - r.x0) * (r.y1 - r.y0); };
  Rect best{whole.x0, whole.y0, whole.x0, whole.y0};
  double seen = 0.0;
  for (std::size_t i = 0; i + 1 < xs.size(); ++i)
    for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
      if (const Rect cell{xs[i], ys[j], xs[i + 1], ys[j + 1]}; free(cell)) seen += area(cell);
      for (std::size_t p = i + 1; p < xs.size(); ++p)
        for (std::size_t q = j + 1; q < ys.size(); ++q)
          if (const Rect r{xs[i], ys[j], xs[p], ys[q]}; area(r) > area(best) && free(r)) best = r;
    }
  return {best, area(whole) > 0.0 ? seen / area(whole) : 0.0};
}

// The view of one look: how it is looked at (`earth`, `sunk`: the 土間 along it).
draw::ViewSpec lookSpec(const House& house, const Room& r, const InteriorLook& look) {
  const EarthFloorShape* earth = house.earthIn(r);
  return specOf(r, look, earth && !earthAlong(*earth, r, look).empty() ? earth->top() - 60.0 : 1e300);
}
// `made`: its view (lookSpec of partSeen), made with the others' (lane perf7).
Result<Drawn> drawLook(const House& house, const Room& r, const InteriorLook& look, bool ceilingMark, Result<draw::View> made) {
  using R = Result<Drawn>;
  const Document& document = house.document;
  const EarthFloorShape* earth = house.earthIn(r);
  const auto sunk = earth ? earthAlong(*earth, r, look) : std::vector<std::pair<double, double>>();
  const draw::ViewSpec spec = lookSpec(house, r, look);
  if (!made) return R::failure(made.error());
  Drawn out;
  out.view = std::move(*made);
  draw::View& v = out.view;
  v.notes.clear();
  const double sp = kScale, floor = r.floor, top = r.top;
  const gp_Vec way(kLook[look.side][0], kLook[look.side][1], 0), right(way.Y(), -way.X(), 0);
  const auto across = [&](const gp_Pnt& p) { return (p.X() - r.info.at.X()) * right.X() + (p.Y() - r.info.at.Y()) * right.Y(); };
  const auto along = [&](const gp_Pnt& p) { return (p.X() - r.info.at.X()) * way.X() + (p.Y() - r.info.at.Y()) * way.Y(); };
  const std::vector<Edge> edges = edgesSeen(r.outline, r.info.at, look.side);
  const auto wallAt = [&](double u) {  // how far the wall seen at u is
    const Edge* e = metFrom(edges, u, look.depth);
    return e ? e->at(u) : -1e300;
  };
  const auto onWall = [&](double u, double d) { return u > look.u0 - 1.0 && u < look.u1 + 1.0 && std::abs(wallAt(std::clamp(u, look.u0 + 1.0, look.u1 - 1.0)) - d) < 260.0; };

  // The floor and the ceiling the model gives as heights alone, as lines (a floor with a body is drawn by it: none over the
  // hole of a stair).
  const bool floorBody = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) {
    if (attr(o, "kind") != "slab" || o.shape.IsNull() || !document.isVisible(o.id)) return false;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) return false;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    return std::abs(z1 - floor) < 60.0 && r.info.at.X() > x0 && r.info.at.X() < x1 && r.info.at.Y() > y0 && r.info.at.Y() < y1;
  });
  if (!floorBody)
    for (const auto& [a, b] : without(look.u0, look.u1, sunk)) v.items.push_back(segment(Pen::Visible, gp_Pnt2d(a, floor), gp_Pnt2d(b, floor), 0.25));
  // Lane refcompare3: the wall goes down to the earth floor where it stands on one, with the step up to the room's floor.
  for (const auto& [a, b] : sunk) {
    v.items.push_back(segment(Pen::Visible, gp_Pnt2d(a, earth->top()), gp_Pnt2d(b, earth->top()), 0.25));
    for (const double u : {a, b})
      if (u > look.u0 + 10.0 && u < look.u1 - 10.0) v.items.push_back(segment(Pen::Visible, gp_Pnt2d(u, earth->top()), gp_Pnt2d(u, floor), 0.25));
  }
  if (r.ceiling && !r.board && !r.sloped) v.items.push_back(segment(Pen::Visible, gp_Pnt2d(look.u0, top), gp_Pnt2d(look.u1, top), 0.25));
  // Where the wall steps (an L-shaped room), its corner is one of the model's own lines.
  // Lane workset4: where it goes on, drawn on another look: broken off.
  for (const auto& [open, u] : {std::pair{look.open0(), look.u0}, std::pair{look.open1(), look.u1}}) {
    if (!open) continue;
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Text;
    i.width = draw::kMarkWidth;
    i.points = draw::breakLineOf(gp_Pnt2d(u, floor - kBeside), gp_Pnt2d(u, top + 60.0), sp);
    v.items.push_back(std::move(i));
  }

  // What stands before the walls: the fixtures, the furniture.
  struct Body {
    double u0, u1, z0, z1, d0, d1;
    std::string words, size;
    bool built = false;  // a 造作 (lane furniture1)
  };
  std::vector<Body> bodies;
  const auto inRoom = [&](double x, double y) {
    bool in = false;
    for (std::size_t i = 0, j = r.outline.size() - 1; i < r.outline.size(); j = i++) {
      const gp_Pnt &a = r.outline[i], &b = r.outline[j];
      if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
    }
    return in;
  };
  const auto seen = [&](const Body& b) {  // beyond the cut, before the wall there
    const double u = std::clamp((b.u0 + b.u1) / 2, look.u0 + 1.0, look.u1 - 1.0);
    return b.u1 > look.u0 + 1.0 && b.u0 < look.u1 - 1.0 && b.d1 > look.depth + 1.0 && b.d0 < wallAt(u) + 1.0;
  };
  static const std::map<std::string, std::string> shortNames = {
      {"kitchen", "キッチン"}, {"washbasin", "洗面化粧台"}, {"toilet", "便器"}, {"laundry_pan", "洗濯機パン"}, {"unit_bath", "ユニットバス"}};
  for (const FixtureInfo& f : house.fixtures) {
    if (!f.product || f.product->height <= 0 || !inRoom(f.position.X(), f.position.Y()) || std::abs(f.position.Z() - floor) > 700.0) continue;
    Body b{1e300, -1e300, f.position.Z(), f.position.Z() + f.product->height, 1e300, -1e300, {}, {}};
    for (const gp_Pnt& p : f.outline()) {
      b.u0 = std::min(b.u0, across(p)), b.u1 = std::max(b.u1, across(p));
      b.d0 = std::min(b.d0, along(p)), b.d1 = std::max(b.d1, along(p));
    }
    if (!seen(b)) continue;
    const auto name = shortNames.find(f.kind);
    b.words = name == shortNames.end() ? fixtureKindLabel(f.kind) : name->second;
    if (gp_Vec(f.front).Dot(way) < -0.7) b.size = "W" + mm(f.product->width) + " H" + mm(f.product->height);
    b.u0 = std::max(b.u0, look.u0), b.u1 = std::min(b.u1, look.u1);
    bodies.push_back(b);
  }
  const std::size_t fixtures = bodies.size();
  out.fixtures = fixtures > 0;
  for (std::size_t k = 0; k < fixtures; ++k) {  // drawn here (the model has them as points): the nearer whole, the farther where it shows
    const Body& b = bodies[k];
    std::vector<const Body*> nearer;
    for (std::size_t q = 0; q < fixtures; ++q)
      if (q != k && (bodies[q].d0 < b.d0 - 1.0 || (std::abs(bodies[q].d0 - b.d0) <= 1.0 && q < k))) nearer.push_back(&bodies[q]);
    const auto side = [&](bool upright, double at, double from, double to) {
      std::vector<std::pair<double, double>> hidden;
      for (const Body* n : nearer) {
        const double lo = upright ? n->u0 : n->z0, hi = upright ? n->u1 : n->z1;
        if (at > lo - 1.0 && at < hi + 1.0) hidden.push_back(upright ? std::make_pair(n->z0, n->z1) : std::make_pair(n->u0, n->u1));
      }
      for (const auto& [a, c] : without(from, to, hidden))
        v.items.push_back(upright ? segment(Pen::Visible, gp_Pnt2d(at, a), gp_Pnt2d(at, c)) : segment(Pen::Visible, gp_Pnt2d(a, at), gp_Pnt2d(c, at)));
    };
    side(true, b.u0, b.z0, b.z1), side(true, b.u1, b.z0, b.z1), side(false, b.z1, b.u0, b.u1);
  }
  for (const Solid& s : house.furniture) {
    if (!inRoom((s.x0 + s.x1) / 2, (s.y0 + s.y1) / 2) || s.z0 < floor - 300.0 || s.z0 > top || s.z1 - s.z0 < 30.0) continue;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt& p : r.outline) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    if (s.x0 < x0 - 200.0 || s.y0 < y0 - 200.0 || s.x1 > x1 + 200.0 || s.y1 > y1 + 200.0) continue;  // not of this room alone
    Body b{1e300, -1e300, s.z0, s.z1, 1e300, -1e300, s.name, {}};
    for (const double x : {s.x0, s.x1})
      for (const double y : {s.y0, s.y1}) {
        const gp_Pnt p(x, y, 0);
        b.u0 = std::min(b.u0, across(p)), b.u1 = std::max(b.u1, across(p)), b.d0 = std::min(b.d0, along(p)), b.d1 = std::max(b.d1, along(p));
      }
    if (!seen(b)) continue;
    b.size = "W" + mm(b.u1 - b.u0) + " H" + mm(s.z1 - s.z0);
    b.u0 = std::max(b.u0, look.u0), b.u1 = std::min(b.u1, look.u1);
    bodies.push_back(b);
  }

  // Lane furniture1: the 造作 (drawn by the view), each by its mark; where its wall needs 下地の補強.
  struct Backed {
    std::vector<gp_Pnt2d> outline;
    std::string material;
    bool given = false;  // lane fitout1: its extent is a person's
  };
  std::vector<Backed> backed;
  const auto backedBox = [&](double u0, double u1, double z0, double z1, const std::string& material) {
    const double least = 3.0 * sp;  // a mark to be read, not the reinforcement's size
    if (z1 - z0 < least) z0 = (z0 + z1 - least) / 2, z1 = z0 + least;
    u0 = std::max(u0, look.u0), u1 = std::min(u1, look.u1), z0 = std::max(z0, floor), z1 = std::min(z1, top);
    if (u1 - u0 < 10.0 || z1 - z0 < 10.0) return;
    backed.push_back({{gp_Pnt2d(u0, z0), gp_Pnt2d(u1, z0), gp_Pnt2d(u1, z1), gp_Pnt2d(u0, z1)}, material});
  };
  for (const FurnishingInfo& f : house.furnishings) {
    if (f.room != r.info.id) continue;
    const double z = f.place.TranslationPart().Z();
    Body b{1e300, -1e300, z + furnishingBottom(f.spec), z + furnishingTop(f.spec), 1e300, -1e300, f.spec.mark + " " + f.label, {}};
    for (const gp_Pnt& p : f.outline()) {
      b.u0 = std::min(b.u0, across(p)), b.u1 = std::max(b.u1, across(p));
      b.d0 = std::min(b.d0, along(p)), b.d1 = std::max(b.d1, along(p));
    }
    if (!seen(b)) continue;
    out.furnishings = true;
    const bool faced = gp_Vec(f.front()).Dot(way) < -0.7;
    if (faced) b.size = "W" + mm(f.spec.width) + (f.spec.kind == "closet" ? "" : f.spec.mount > 0 ? " 上端 " + mm(furnishingTop(f.spec)) : " H" + mm(furnishingTop(f.spec)));
    b.built = true;
    if (faced && f.needsBacking() && onWall((b.u0 + b.u1) / 2, along(f.at(0, 0, 0)))) {
      const FurnishingSpec& s = f.spec;
      if (s.backingGiven()) {  // lane fitout1: as it was given
        const double mid = across(f.at(0, 0, 0)), u0 = std::max(mid - s.backingWidth / 2, look.u0), u1 = std::min(mid + s.backingWidth / 2, look.u1);
        const double z0 = std::max(z + s.backingBottom, floor), z1 = std::min(z + s.backingTop, top);
        if (u1 - u0 > 1.0 && z1 - z0 > 1.0) backed.push_back({{gp_Pnt2d(u0, z0), gp_Pnt2d(u1, z0), gp_Pnt2d(u1, z1), gp_Pnt2d(u0, z1)}, s.backing, true});
      } else if (s.kind == "closet") {
        if (s.middle > 0) backedBox(b.u0, b.u1, z + s.middle - s.board, z + s.middle, s.backing);
        if (s.upperDepth > 0) backedBox(b.u0, b.u1, z + s.height - s.board, z + s.height, s.backing);
      } else {
        backedBox(b.u0, b.u1, b.z0, b.z1, s.backing);
      }
    }
    b.u0 = std::max(b.u0, look.u0), b.u1 = std::min(b.u1, look.u1);
    bodies.push_back(b);
  }
  for (const LightDevice& d : house.devices) {
    if (d.kind != "ac_indoor" || !d.front || gp_Vec(*d.front).Dot(way) > -0.7) continue;
    const LightRoom* in = house.light.roomOf(d);
    const double u = across(d.position);
    if (in && in->id == r.info.id && onWall(u, along(d.position)) && d.position.Z() > floor) backedBox(u - 420.0, u + 420.0, d.position.Z() - 150.0, d.position.Z() + 150.0, {});
  }
  // A stair's handrail by the wall it is seen on: one band along the bars that go on from one another.
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> bars;
  for (const Rail& rail : house.rails) {
    const gp_Pnt middle((rail.a.XYZ() + rail.b.XYZ()) / 2);
    gp_Pnt2d a(across(rail.a), rail.a.Z()), b(across(rail.b), rail.b.Z());
    if (a.X() > b.X()) std::swap(a, b);
    if (b.X() - a.X() < 50.0 || !inRoom(middle.X(), middle.Y()) || !onWall(across(middle), along(middle))) continue;
    const double u0 = std::max(a.X(), look.u0), u1 = std::min(b.X(), look.u1);
    if (u1 - u0 < 10.0) continue;
    const auto at = [&](double u) { return gp_Pnt2d(u, a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X())); };
    if (at((u0 + u1) / 2).Y() < floor + 1.5 * sp || at((u0 + u1) / 2).Y() > top - 1.5 * sp) continue;
    bars.push_back({at(u0), at(u1)});
  }
  std::sort(bars.begin(), bars.end(), [](const auto& a, const auto& b) { return a.first.X() < b.first.X(); });
  for (std::size_t k = 0; k < bars.size();) {
    std::vector<gp_Pnt2d> line{bars[k].first, bars[k].second};
    for (++k; k < bars.size() && bars[k].first.Distance(line.back()) < 60.0; ++k) line.push_back(bars[k].second);
    Backed band;
    const auto edge = [&](const gp_Pnt2d& p, double up) { band.outline.push_back(gp_Pnt2d(p.X(), std::clamp(p.Y() + up * 1.5 * sp, floor, top))); };
    for (const gp_Pnt2d& p : line) edge(p, -1);
    for (auto p = line.rbegin(); p != line.rend(); ++p) edge(*p, 1);
    backed.push_back(std::move(band));
  }

  // The openings of the walls seen.
  struct Seen {
    double u0, u1, z0, z1;
    std::string mark;
    double left = 0.0, right = 0.0;  // lane slopewin1: the top edge's height (z) at u0 and u1, where it is not level (else 0)
  };
  std::vector<Seen> openings;
  for (const OpeningRow& o : house.openings) {
    if (std::find(r.info.walls.begin(), r.info.walls.end(), o.host) == r.info.walls.end()) continue;
    if (std::abs(gp_Vec(o.normal).Dot(way)) < 0.7) continue;
    const gp_Pnt middle = o.center.Translated(gp_Vec(o.normal) * (-o.depth / 2));
    const double u = across(middle);
    if (u + o.width / 2 < look.u0 + 1.0 || u - o.width / 2 > look.u1 - 1.0 || !onWall(u, along(middle))) continue;
    if (o.bottom + o.height < floor + 1.0 || o.bottom > top) continue;
    openings.push_back({u - o.width / 2, u + o.width / 2, o.bottom, o.bottom + o.height, o.mark});
    if (o.shape().raked()) {
      const bool same = across(middle.Translated(gp_Vec(gp::DZ().Crossed(o.normal)))) > u;  // its left end is at u0
      const double l = o.bottom + o.shape().leftHeight(), r2 = o.bottom + o.shape().rightHeight();
      openings.back().left = same ? l : r2, openings.back().right = same ? r2 : l;
    }
  }
  std::sort(openings.begin(), openings.end(), [](const Seen& a, const Seen& b) { return a.u0 < b.u0; });

  // 巾木 and 廻り縁: a line at the height the words give, off the openings and what stands before them.
  const auto trim = [&](double z, const std::string& legend) {
    std::vector<std::pair<double, double>> holes;
    for (const Seen& o : openings)
      if (o.z0 < z && o.z1 > z) holes.push_back({o.u0, o.u1});
    for (const Body& b : bodies)
      if (b.z0 < z && b.z1 > z) holes.push_back({b.u0, b.u1});
    for (const auto& [a, b] : without(look.u0, look.u1, holes)) {
      Item i = segment(Pen::Visible, gp_Pnt2d(a, z), gp_Pnt2d(b, z), 0.18);
      i.legend = legend;
      v.items.push_back(std::move(i));
    }
  };
  if (const auto h = trimHeight(r.finish.skirting); h && floor + *h < top) trim(floor + *h, "巾木（高さは仕上げの言葉から）");
  if (const auto h = trimHeight(r.finish.cornice); h && r.ceiling && !r.sloped && !r.finish.noCeiling && *r.ceiling - *h > floor)
    trim(*r.ceiling - *h, "廻り縁（高さは仕上げの言葉から）");

  // Lane refcompare3: the grid lines over the wall, theirs and the walls' beside it.
  struct Named {
    double u;
    std::string name;
  };
  std::vector<Named> axes;
  for (const Axis& a : house.axes) {
    if (std::abs(gp_Vec(a.along).Dot(way)) < 0.9999) continue;
    const double u = across(a.on);
    if (u < look.u0 - kBeside || u > look.u1 + kBeside) continue;
    if (std::none_of(axes.begin(), axes.end(), [&](const Named& o) { return std::abs(o.u - u) < 1.0; })) axes.push_back({u, a.name});
  }
  std::sort(axes.begin(), axes.end(), [](const Named& a, const Named& b) { return a.u < b.u; });

  Sheeted board(v);
  board.linesOfView();
  for (const Named& a : axes) board.lineOver(gp_Pnt2d(a.u, floor), gp_Pnt2d(a.u, top));

  // The outlets, the switches and the rest on the walls: their symbols where they are, their heights beside them.
  std::vector<double> stops;
  struct Device {
    gp_Pnt2d at;
    double height;
    bool guide;
    Rect box;
  };
  std::vector<Device> devices;
  const auto textBox = [&](const Item& i) {
    const double w = wordsWidth(i.text, i.height) * sp, h = i.height * sp / 2, x = i.points[0].X() - (i.hAlign == 1 ? w / 2 : i.hAlign == 2 ? w : 0);
    return Rect{x, i.points[0].Y() - h, x + w, i.points[0].Y() + h};
  };
  for (const LightDevice& d : house.devices) {
    const LightDeviceKind* kind = lightDeviceKind(d.kind);
    if (!kind || kind->place != "wall" || !d.front || gp_Vec(*d.front).Dot(way) > -0.7) continue;
    const LightRoom* room = house.light.roomOf(d);
    if (!room || room->id != r.info.id) continue;
    const double u = across(d.position);
    if (!onWall(u, along(d.position)) || d.position.Z() < floor || d.position.Z() > top + 1.0) continue;
    const auto [symbol, said] = lightLegend(d);
    const gp_Pnt2d at(u, d.position.Z());
    // Where it is; over the one it would sit on (a row of outlets closer than their symbols), with a line down to its place.
    std::vector<Item> drawn;
    Rect box;
    for (int up = 0; up < 5; ++up) {
      drawn = draw::lightSample(symbol, at.Translated(gp_Vec2d(0, up * 4.0 * sp)), sp);
      box = Rect();
      for (const Item& i : drawn) {
        if (i.kind == Item::Kind::Arc) {
          box.add(i.centre.X() - i.radius, i.centre.Y() - i.radius), box.add(i.centre.X() + i.radius, i.centre.Y() + i.radius);
        } else if (i.kind == Item::Kind::Text) {
          const Rect said = textBox(i);
          box.add(said.x0, said.y0), box.add(said.x1, said.y1);
        } else {
          for (const gp_Pnt2d& p : i.points) box.add(p.X(), p.Y());
        }
      }
      if (std::none_of(devices.begin(), devices.end(), [&](const Device& o) { return box.hits(o.box, 0.2 * sp); })) {
        if (up) drawn.push_back(segment(Pen::Text, at, gp_Pnt2d(u, box.y0)));
        break;
      }
    }
    for (Item& i : drawn) {
      if (i.kind == Item::Kind::Text) {
        const Rect said = textBox(i);
        v.blanks.push_back({gp_Pnt2d(said.x0, said.y0), gp_Pnt2d(said.x1, said.y1)});
      }
      v.items.push_back(std::move(i));
    }
    board.take(box);
    v.symbols.insert(symbol + "|" + said);
    devices.push_back({at, d.position.Z() - floor, d.guide, box});
    stops.push_back(u);
    out.guides += d.guide;
    out.proposed += d.proposed;
  }
  // Lane refcompare3: the vents', the fans' and the hoods' places: a crossed ring where the air goes through the wall.
  struct Air {
    gp_Pnt2d at;
    std::string text;
  };
  std::vector<Air> airs;
  std::set<ObjectId> atWall;
  constexpr double kBack[] = {100.0, 180.0, 259.0};  // lane codereview4: from the wall's outer face too, as far as onWall looks
  for (const Modeler::DeviceInfo& d : house.air) {
    const double flow = gp_Vec(*d.airflow).Dot(way) * (d.kind == "supply_vent" ? -1.0 : 1.0);
    const double z = d.position.Z();
    if (flow < 0.7 || z < floor || z > top + 1.0 || std::none_of(std::begin(kBack), std::end(kBack), [&](double back) { return holds(r.outline, d.position.X() - back * way.X(), d.position.Y() - back * way.Y()); }))
      continue;
    const double u = across(d.position);
    if (!onWall(u, along(d.position))) continue;
    atWall.insert(d.id);
    const gp_Pnt2d at(u, z);
    const double ring = 1.3 * sp, side = ring * std::sqrt(0.5);
    Item circle;
    circle.kind = Item::Kind::Arc;
    circle.pen = Pen::Text;
    circle.centre = at;
    circle.radius = ring;
    circle.start = 0.0;
    circle.sweep = 2 * std::acos(-1.0);
    v.items.push_back(std::move(circle));
    v.items.push_back(segment(Pen::Text, at.Translated(gp_Vec2d(-side, -side)), at.Translated(gp_Vec2d(side, side))));
    v.items.push_back(segment(Pen::Text, at.Translated(gp_Vec2d(-side, side)), at.Translated(gp_Vec2d(side, -side))));
    board.take(around(at.X(), at.Y(), 2 * ring, 2 * ring));
    airs.push_back({at, std::string(d.kind == "supply_vent" ? "給気口" : d.kind == "range_hood" ? "レンジフード" : "換気扇") + " H" + mm(z - floor)});
    stops.push_back(u);
    out.air = true;
  }
  for (const Air& a : airs) {
    const double w = wordsWidth(a.text, kMark) * sp, h = kMark * sp;
    if (const auto at = board.place(w, h, {std::max(look.u0, a.at.X() - w - 3 * sp), a.at.Y() - 4 * h, std::min(look.u1, a.at.X() + w + 3 * sp), std::min(top, a.at.Y() + 4 * h)},
                                    gp_Pnt2d(a.at.X(), a.at.Y() - 1.8 * sp - h / 2)))
      board.write(*at, a.text, kMark);
    else
      out.unplaced.push_back(a.text);
  }
  for (const Device& d : devices) {
    const std::string text = "H" + mm(d.height);
    const double w = wordsWidth(text, kMark) * sp, h = kMark * sp;
    const Rect near{d.box.x0 - w - 3 * sp, d.box.y0 - 3 * h, d.box.x1 + w + 3 * sp, d.box.y1 + 3 * h};
    if (const auto at = board.place(w, h, near, gp_Pnt2d((d.box.x0 + d.box.x1) / 2, d.box.y1 + 0.8 * sp + h / 2))) board.write(*at, text, kMark);
    else out.unplaced.push_back(text);
  }

  // The dimensions. Over the drawing: the openings along the wall. On them: the sill and the height. Under it: the devices
  // along the wall, then the room's width. At the right: the ceiling's height.
  const double low = v.spec.window ? (*v.spec.window)[1] : floor - kBeside, high = v.spec.window ? (*v.spec.window)[3] : top + kBeside;
  const auto chain = [&](std::vector<double> at, double y, double offset) {
    at.push_back(look.u0), at.push_back(look.u1);
    std::sort(at.begin(), at.end());
    double from = at.front();
    for (const double u : at) {
      if (u - from < 5.0 || u > look.u1 + 1.0) continue;
      v.dimensions.push_back({gp_Pnt2d(from, y), gp_Pnt2d(u, y), gp_Vec2d(0, offset), mm(u - from)});
      from = u;
    }
  };
  double over = high, under = low;
  if (!openings.empty()) {
    std::vector<double> at;
    for (const Seen& o : openings) at.push_back(std::max(o.u0, look.u0)), at.push_back(std::min(o.u1, look.u1));
    chain(at, high, kTier * sp);
    over += (kTier + 4.0) * sp;
  }
  // Closer than their values can be written: to the first of them.
  std::sort(stops.begin(), stops.end());
  std::vector<double> apart;
  for (const double u : stops) {
    if (apart.empty() || u - apart.back() > kClose) apart.push_back(u);
    else out.close = out.close || u - apart.back() > 5.0;
  }
  stops = apart;
  if (!stops.empty()) chain(stops, low, -kTier * sp), under -= kTier * sp;
  v.dimensions.push_back({gp_Pnt2d(look.u0, low), gp_Pnt2d(look.u1, low), gp_Vec2d(0, under - low - kTier * sp), mm(look.u1 - look.u0)});
  under -= kTier * sp;
  // The grid lines stop at the values under the drawing.
  for (const draw::DimensionMark& d : v.dimensions) {
    if (std::abs(d.a.Y() - low) > 0.5 || d.offset.Y() >= 0) continue;
    const double half = (wordsWidth(d.text, v.dimensionTextHeight) / 2 + 0.4) * sp, middle = (d.a.X() + d.b.X()) / 2, line = low + d.offset.Y();
    v.blanks.push_back({gp_Pnt2d(middle - half, line + 0.3 * sp), gp_Pnt2d(middle + half, line + (v.dimensionTextHeight + 1.2) * sp)});
  }
  // Lane refcompare3: under them the grid lines' spans, and the lines from over the wall down to their bubbles.
  if (!axes.empty()) {
    if (axes.size() > 1) {
      for (std::size_t k = 0; k + 1 < axes.size(); ++k)
        v.dimensions.push_back({gp_Pnt2d(axes[k].u, under), gp_Pnt2d(axes[k + 1].u, under), gp_Vec2d(0, -kTier * sp), mm(axes[k + 1].u - axes[k].u)});
      under -= kTier * sp;
    }
    double kBubble = 2.3;  // mm on paper; lane drawpolish4: larger only when the longest name (Y10.5) does not go in it at 1.8 mm
    for (const Named& a : axes) kBubble = std::max(kBubble, wordsWidth(a.name, draw::kSmallestTextMm) / 1.7);
    double lastRow[2] = {-1e300, -1e300};
    bool second = false;
    for (const Named& a : axes) {
      const double wide = std::max(2 * kBubble, wordsWidth(a.name, kMark)) + 0.4;
      const int row = a.u - lastRow[0] >= wide * sp ? 0 : a.u - lastRow[1] >= wide * sp ? 1 : 0;
      lastRow[row] = a.u;
      second = second || row == 1;
      const gp_Pnt2d c(a.u, under - (1.0 + kBubble + row * 2 * (kBubble + 0.3)) * sp);
      v.items.push_back(segment(Pen::Grid, gp_Pnt2d(a.u, high + 1.0 * sp), gp_Pnt2d(a.u, c.Y() + kBubble * sp)));
      Item circle;
      circle.kind = Item::Kind::Arc;
      circle.pen = Pen::GridLabel;
      circle.centre = c;
      circle.radius = kBubble * sp;
      circle.start = 0.0;
      circle.sweep = 2 * std::acos(-1.0);
      v.items.push_back(std::move(circle));
      Item name = words(c, a.name, std::clamp(kMark * 1.7 * kBubble / wordsWidth(a.name, kMark), draw::kSmallestTextMm, kMark));  // lane drawpolish4: 「X10」 was 1.5 mm
      name.pen = Pen::GridLabel;
      v.items.push_back(std::move(name));
    }
    under -= (1.0 + 2 * kBubble + (second ? 2 * (kBubble + 0.3) : 0.0)) * sp;
  }
  double side = look.u1 + kBeside;
  if (r.ceiling && *r.ceiling > floor + 1.0) {
    // Lane workset2 (例題N: the line of 「平均CH」 ended in the air, and the wall's two heights were on no sheet): under a sloped
    // ceiling the height at each end of the wall; the average is in the room's words.
    const auto heightAt = [&](double u) {
      const double d = wallAt(u) - 0.5;
      const gp_Pnt p = gp_Pnt(r.info.at.X(), r.info.at.Y(), 0).Translated(right * u + way * d);
      auto z = slopedCeilingZ(*r.sloped, p.X(), p.Y());
      // (the measured point is 0.5 inside: the corner itself, as the heading says it)
      for (const double edge : {r.sloped->lowest, r.sloped->highest})
        if (z && std::abs(*z - floor - edge) < 1.0) z = floor + edge;
      return z;
    };
    const auto left = r.sloped ? heightAt(look.u0 + 0.5) : std::nullopt, end = r.sloped ? heightAt(look.u1 - 0.5) : std::nullopt;
    if (left && end) {
      v.dimensions.push_back({gp_Pnt2d(side, floor), gp_Pnt2d(side, *end), gp_Vec2d(4.0 * sp, 0), "CH=" + mm(*end - floor)});
      if (std::abs(*left - *end) > 20.0) v.dimensions.push_back({gp_Pnt2d(look.u0, floor), gp_Pnt2d(look.u0, *left), gp_Vec2d(1.8 * sp, 0), "CH=" + mm(*left - floor)});
    } else {
      v.dimensions.push_back({gp_Pnt2d(side, floor), gp_Pnt2d(side, *r.ceiling), gp_Vec2d(4.0 * sp, 0), (r.sloped ? "平均CH=" : "CH=") + mm(*r.ceiling - floor)});
    }
    side += 6.0 * sp;
  }
  // Lane workset3: what a dimension's value would be moved off by the sheet (DrawingSheet.cpp, docs/369).
  std::vector<Item> solid;
  for (const Item& i : v.items)
    if (i.kind == Item::Kind::Text || (i.pen != Pen::Grid && i.pen != Pen::Level && i.pen != Pen::Hidden && i.pen != Pen::Text)) solid.push_back(i);
  const auto markIn = [&](const Seen& o, double w, double h) {
    return board.place(w, h, {std::max(o.u0, look.u0), o.z0, std::min(o.u1, look.u1), std::min(o.z1, top)}, gp_Pnt2d((o.u0 + o.u1) / 2, (o.z0 + o.z1) / 2));
  };
  std::set<const Seen*> marked;  // whose mark is written before its dimension
  const auto markSize = [&](const Seen& o) { return std::make_pair((wordsWidth(o.mark, kMark) + 3.0) * sp, 4.2 * sp); };
  const auto heights = [&](const Seen& o) {
    double u = std::max(o.u0, look.u0);
    const auto upright = [&](double a, double b, const char* from = "") {
      // Lane workset3 (例題H・K: the value of a door's height, over its handle or its folds, was led out across the marks and the
      // lines beside it): the dimension stands where its value is clear beside its middle, as near the opening's edge as that is.
      const std::string said = from + mm(b - a);
      const double half = wordsWidth(said, v.dimensionTextHeight) * sp / 2, tall = v.dimensionTextHeight, room = std::min(o.u1, look.u1) - u;
      const auto clear = [&](double off, double slide) {
        const double y = (a + b) / 2 + slide * sp, x = u + (off + 1.0 + tall + 0.6) * sp;
        Item value = words(gp_Pnt2d(x, y), said, tall, 1, 0);
        value.angle = std::acos(-1.0) / 2;
        const Rect box{x - tall * sp, y - half, x, y + half}, itself{u + (off - 0.3) * sp, a, u + (off + 0.3) * sp, b};
        return draw::textIsClear(value, solid, sp, 0.3) &&
               std::none_of(board.taken.begin(), board.taken.end(), [&](const Rect& t) { return box.hits(t, 0.3 * sp) || itself.hits(t, 0); });
      };
      const auto line = [&](double off) { return Rect{u + (off - 1.6) * sp, a, u + (off + 0.6) * sp, b}; };
      const auto value = [&](double off, double slide) {
        return Rect{u + (off + 0.6) * sp, (a + b) / 2 + slide * sp - half, u + (off + 1.6 + tall) * sp, (a + b) / 2 + slide * sp + half};
      };
      // (例題K 洗面 b, a narrow folding door; 例題H トイレ d, a small window: and its mark has a place in the opening left, where one is.)
      const auto leavesMark = [&](double off, double slide) {
        if (o.mark.empty()) return true;
        board.take(line(off)), board.take(value(off, slide));
        const auto size = markSize(o);
        const bool left = markIn(o, size.first, size.second).has_value();
        board.taken.pop_back(), board.taken.pop_back();
        return left;
      };
      const auto stand = [&](bool both) -> std::optional<std::pair<double, double>> {
        for (double slide = 0.0; slide == 0.0 || slide * sp + half + 1.5 * sp < (b - a) / 2; slide += 2.5)
          for (const double way : {1.0, -1.0})
            for (double off = 1.8; off == 1.8 || (off + 1.6 + tall + 0.5) * sp < room; off += 0.5)
              if (clear(off, way * slide) && (!both || leavesMark(off, way * slide))) return std::make_pair(off, way * slide);
        return std::nullopt;
      };
      auto best = stand(true);
      if (!best) {  // (no room for both: the mark first, and the value where it can)
        if (const auto size = markSize(o); !o.mark.empty() && !marked.count(&o))
          if (const auto at = markIn(o, size.first, size.second)) board.mark(*at, o.mark, size.first, size.second), marked.insert(&o);
        best = stand(false);
      }
      if (const auto [off, slide] = best.value_or(std::make_pair(1.8, 0.0)); off > 1.8 || slide != 0.0) {
        v.dimensions.push_back({gp_Pnt2d(u, a), gp_Pnt2d(u, b), gp_Vec2d(off * sp, 0), said});
        board.take(line(off)), board.take(value(off, slide));
        return;
      }
      v.dimensions.push_back({gp_Pnt2d(u, a), gp_Pnt2d(u, b), gp_Vec2d(1.8 * sp, 0), said});
      board.take({u + 0.2 * sp, a, u + 2.4 * sp, b});
      // (its value is written beside its middle)
      board.take({u + 2.4 * sp, (a + b) / 2 - half, u + 5.6 * sp, (a + b) / 2 + half});
    };
    if (o.z0 > floor + 50.0) upright(floor, o.z0);
    if (o.left > 0.0) {  // lane slopewin1: the height at each end that is seen (none at a triangle's point)
      const double from = o.z0 < low ? floor : o.z0;
      const char* const over = o.z0 < low ? "FL+" : "";
      if (o.u0 >= look.u0 - 1.0 && o.left > from + 1.0) upright(from, o.left, over);
      if (o.u1 <= look.u1 + 1.0 && o.right > from + 1.0) {
        u = o.u1 - 6.0 * sp;  // inside its right end
        upright(from, o.right, over);
        v.dimensions.back().a.SetX(o.u1), v.dimensions.back().b.SetX(o.u1), v.dimensions.back().offset = gp_Vec2d(-1.8 * sp, 0);
      }
      return;
    }
    // A door down to a lower floor (a 玄関's 土間), past what is drawn: over this floor, and said so.
    // Lane workset3 (例題H: a stair's opening on up through the ceiling had its line drawn over the storey above): to the ceiling.
    if (r.ceiling && !r.sloped && o.z1 > top + 1.0) upright(std::max(o.z0, floor), top);
    else if (o.z0 < low) upright(floor, o.z1, "FL+");
    else upright(o.z0, o.z1);
  };
  for (const Seen& o : openings) heights(o);

  // Lane housefix2: a range hood whose way of the air is not given (else marked above): its middle and its height.
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    // Lane drawsmall3 (例題H: the hood 390 mm and the 2階 toilet's fan 455 mm off their walls were on none of the four): one
    // whose air goes to this wall, standing off it: marked so on it.
    const bool off = d.airflow && (d.kind == "range_hood" || d.kind == "exhaust_fan") && !atWall.count(d.id) && gp_Vec(*d.airflow).Dot(way) > 0.7 && d.mount != "ceiling";
    if (!(off || (d.kind == "range_hood" && !d.airflow)) || d.position.Z() < floor || d.position.Z() > top || !document.isVisible(d.id)) continue;
    const double u = across(d.position), z = d.position.Z(), arm = 2.0 * sp;
    if (u < look.u0 || u > look.u1 || along(d.position) < look.depth || !holds(r.outline, d.position.X(), d.position.Y())) continue;
    if (!off && interior::nearestSide(r.outline, d.position.X(), d.position.Y()) != look.side) continue;
    v.items.push_back(segment(Pen::Visible, gp_Pnt2d(u - arm, z), gp_Pnt2d(u + arm, z)));
    v.items.push_back(segment(Pen::Visible, gp_Pnt2d(u, z - arm), gp_Pnt2d(u, z + arm)));
    board.take({u - arm, z - arm, u + arm, z + arm});
    (off ? out.offWall : out.hood) = true;
    const std::string text = std::string(d.kind == "range_hood" ? "レンジフード H" : "換気扇 H") + mm(z - floor);
    const double w = wordsWidth(text, kMark) * sp, h = kMark * sp;
    if (const auto at = board.place(w, h, {look.u0, std::max(floor, z - 12 * h), look.u1, std::min(top, z + 6 * h)}, gp_Pnt2d(u, z + arm + h))) board.write(*at, text, kMark);
    else out.unplaced.push_back(text);
  }

  // Lane refcompare3: how far the earth floor is under the room's, just over it.
  for (const auto& [a, b] : sunk) {
    const std::string text = "土間 FL-" + mm(floor - earth->top());
    const double w = wordsWidth(text, kMark) * sp, h = kMark * sp;
    if (const auto at = board.place(w, h, {std::max(look.u0, a - w), floor, std::min(look.u1, b + w), std::min(top, floor + 8 * h)}, gp_Pnt2d((a + b) / 2, floor + h)))
      board.write(*at, text, kMark);
    else
      out.unplaced.push_back(text);
  }
  // The openings' marks, in their openings; else beside them.
  for (const Seen& o : openings) {
    if (o.mark.empty() || marked.count(&o)) continue;
    const double w = markSize(o).first, h = markSize(o).second;
    const gp_Pnt2d want((o.u0 + o.u1) / 2, (o.z0 + o.z1) / 2);
    auto at = markIn(o, w, h);
    if (!at) at = board.place(w, h, {std::max(look.u0, o.u0 - 1.5 * w), std::max(floor, o.z0 - 2 * h), std::min(look.u1, o.u1 + 1.5 * w), std::min(o.z1 + 2 * h, top)}, want);
    if (at) board.mark(*at, o.mark, w, h);
    else out.unplaced.push_back(o.mark);
  }

  // The bodies' names (and their sizes where they fit).
  std::set<std::string> named;
  for (const Body& b : bodies) {
    if (b.words.empty()) continue;
    // Lane workset3 (例題E 洗面・浴室: the washbasin and the laundry pan behind the unit bath were named on its face): the name on
    // what is seen of it; none for a thing of which next to nothing is.
    const Rect whole{b.u0, b.z0, b.u1, b.z1};
    std::vector<Rect> before;
    if (!b.built)
      for (const Body& n : bodies)
        if (&n != &b && !n.built && (n.d0 < b.d0 - 1.0 || (std::abs(n.d0 - b.d0) <= 1.0 && &n < &b)) && whole.hits({n.u0, n.z0, n.u1, n.z1}, 0)) before.push_back({n.u0, n.z0, n.u1, n.z1});
    const auto [shown, share] = seenOf(whole, before);
    if (share < 0.1) continue;
    const double w = wordsWidth(b.words, kMark) * sp, h = kMark * sp;
    const Rect self = shown, wide{std::max(look.u0, b.u0 - w), std::max(floor, b.z0 - 2 * h), std::min(look.u1, b.u1 + w), std::min(top, b.z1 + 3 * h)};
    const gp_Pnt2d want((self.x0 + self.x1) / 2, (self.y0 + self.y1) / 2 + (b.size.empty() ? 0.0 : h * 0.7));
    // Lane workset3 (例題K LDK b2: the kitchen's size over the line of the floor): the two lines together where they fit, clear of its edges.
    const auto both = b.size.empty() ? std::optional<gp_Pnt2d>()
                                     : board.place(std::max(w, wordsWidth(b.size, kMark) * sp), 2.5 * h, {self.x0, self.y0 + sp, self.x1, self.y1}, gp_Pnt2d(want.X(), (self.y0 + self.y1) / 2));
    auto at = both ? std::optional<gp_Pnt2d>(gp_Pnt2d(both->X(), both->Y() + 0.75 * h)) : board.place(w, h, self, want);
    if (!at) {
      const std::size_t kept = board.shunned.size();
      if (b.built) board.shunned.push_back({b.u0, b.z0 - 1.8 * sp, b.u1, b.z1 + 1.8 * sp});  // a pipe, a board on its edge: beside it
      at = board.place(w, h, wide, want);
      board.shunned.resize(kept);
    }
    if (!at) {
      out.unplaced.push_back(b.words);
      continue;
    }
    board.write(*at, b.words, kMark);
    if (b.size.empty()) continue;
    if (const double sw = wordsWidth(b.size, kMark) * sp; both) {
      board.write(gp_Pnt2d(both->X(), both->Y() - 0.75 * h), b.size, kMark);
      continue;
    } else
    if (const auto below = board.place(sw, h, self, gp_Pnt2d(at->X(), at->Y() - 1.5 * h))) board.write(*below, b.size, kMark);
  }

  // Lane furniture1: where the wall needs 下地の補強: a dashed outline and 「下地」 (its material when it is given).
  for (const Backed& b : backed) {
    Item line;
    line.kind = Item::Kind::Polyline;
    line.pen = Pen::Hidden;
    line.dash = 3;
    line.width = 0.18;
    line.closed = true;
    line.points = b.outline;
    line.legend = b.given ? "壁の下地（合板・受け材）の範囲（入力）" : "壁の下地の補強が要る所（印。大きさは寸法ではない）";
    Rect box;
    for (std::size_t k = 0; k < b.outline.size(); ++k) {
      box.add(b.outline[k].X(), b.outline[k].Y());
      board.lineOver(b.outline[k], b.outline[(k + 1) % b.outline.size()]);
    }
    v.items.push_back(std::move(line));
    out.backing = true;
    out.backingOpen = out.backingOpen || b.material.empty();
    const double h = kMark * sp;
    const std::string full = "下地" + (b.material.empty() ? std::string() : " " + b.material);
    std::optional<gp_Pnt2d> at;
    std::string said;
    for (const std::string& text : {full, std::string("下地")}) {
      const double w = wordsWidth(text, kMark) * sp;
      at = board.place(w, h, {std::max(look.u0, box.x0 - w - sp), std::max(floor, box.y0 - 2.5 * h), std::min(look.u1, box.x1 + w + sp), std::min(top, box.y1 + 2.5 * h)},
                       gp_Pnt2d(box.x1 - w / 2 - 0.5 * sp, (box.y0 + box.y1) / 2));
      if ((said = text, at)) break;
    }
    if (at) board.write(*at, said, kMark);
    else out.unplaced.push_back("下地");
  }

  // The parts' symbols: the ceiling's and the floor's on a short leader, every wall's on its face.
  const auto pointed = [&](const std::string& code, double z, double up, double u0, double u1) {
    const double size = ringSize(code), h = 5.0 * sp;
    const Rect in{u0 + 0.5 * sp, std::min(z, z + up * (h + 4.0 * sp)), u1 - 0.5 * sp, std::max(z, z + up * (h + 4.0 * sp))};
    const auto at = board.place(size, h, in, gp_Pnt2d(u0 + (u1 - u0) * 0.3, z + up * (h / 2 + 2.0 * sp)));
    if (!at) {
      out.unplaced.push_back(code);
      return;
    }
    v.items.push_back(segment(Pen::Text, gp_Pnt2d(at->X(), z), gp_Pnt2d(at->X(), at->Y() - up * h / 2)));
    Item dot;
    dot.kind = Item::Kind::Fill;
    dot.pen = Pen::Text;
    for (int k = 0; k < 12; ++k) dot.points.push_back(gp_Pnt2d(at->X() + 0.4 * sp * std::cos(k * std::acos(-1.0) / 6), z + 0.4 * sp * std::sin(k * std::acos(-1.0) / 6)));
    v.items.push_back(std::move(dot));
    board.mark(*at, code, size, h);
  };
  // Lane workset3: where the drawing has a level line at z (`cut`: the floor's boards cut, their fill or their line under it), as intervals of [look.u0, look.u1].
  const auto drawnAt = [&](double z, double within, bool cut) {
    std::vector<std::pair<double, double>> drawn;
    for (const Item& i : v.items)
      if (cut ? i.kind == Item::Kind::Fill || i.pen == Pen::Cut : i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline)
        for (std::size_t k = 0; k + 1 < i.points.size() + (i.closed || i.kind == Item::Kind::Fill ? 1 : 0); ++k)
          if (const gp_Pnt2d &a = i.points[k], &b = i.points[(k + 1) % i.points.size()]; std::abs(a.Y() - z) < within && std::abs(b.Y() - z) < within && std::abs(a.X() - b.X()) > 1.0 &&
              (!cut || i.kind == Item::Kind::Fill || std::max(a.Y(), b.Y()) < z - 3.0))  // (a line at the floor is over the hole too)
            drawn.push_back({std::min(a.X(), b.X()), std::max(a.X(), b.X())});
    return drawn.empty() ? drawn : without(look.u0, look.u1, without(look.u0, look.u1, drawn));
  };
  const auto wider = [](const std::pair<double, double>& a, const std::pair<double, double>& b) { return a.second - a.first < b.second - b.first; };
  if (const auto c = house.codes.ceilingOf.find(r.info.id); ceilingMark && c != house.codes.ceilingOf.end() && r.ceiling && !r.sloped) {
    // Lane workset3 (例題K LDK a: C3 pointed at the 吹抜け, where no ceiling is): at the ceiling as drawn, and the open part said.
    double u0 = look.u0, u1 = look.u1;
    // (例題K 玄関・ホール a2: and at the open stair.)
    {
      const auto drawn = drawnAt(*r.ceiling, 30.0, false), open = without(look.u0, look.u1, drawn);
      if (const auto gap = std::max_element(open.begin(), open.end(), wider); !drawn.empty() && gap != open.end() && gap->second - gap->first > 600.0) {
        const auto most = std::max_element(drawn.begin(), drawn.end(), wider);
        u0 = most->first, u1 = most->second;
        for (const auto& [a, b] : house.openAbove(r) ? open : std::vector<std::pair<double, double>>{})
          if (const double w = wordsWidth("吹抜け", kMark) * sp, h = kMark * sp; b - a > 600.0)
            if (const auto at = board.place(w, h, {a, top - 8.0 * sp, b, top}, gp_Pnt2d((a + b) / 2, top - 2.0 * sp))) board.write(*at, "吹抜け", kMark);
      }
    }
    pointed(c->second, *r.ceiling, -1, u0, u1);
  }
  if (const auto c = house.codes.floorOf.find(r.info.id); c != house.codes.floorOf.end()) {
    // (例題H 2FL ホール a・c: FF4 pointed at the stair's hole.) At the boards cut, where a wide part of the look has none (a floor line is over the hole too).
    double u0 = look.u0, u1 = look.u1;
    if (const auto drawn = drawnAt(floor, 30.0, true), open = without(look.u0, look.u1, drawn); !drawn.empty() && !open.empty()) {
      const auto most = std::max_element(drawn.begin(), drawn.end(), wider), gap = std::max_element(open.begin(), open.end(), wider);
      if (gap->second - gap->first > 600.0 && most->second - most->first > 600.0) u0 = most->first, u1 = most->second;
    }
    pointed(c->second, floor, 1, u0, u1);
  }
  struct Run {
    std::string code;
    double u0, u1;
  };
  std::vector<Run> runs;
  {
    std::vector<const Object*> walls;
    for (const ObjectId& id : r.info.walls)
      if (const Object* w = document.find(id); w && !w->shape.IsNull()) walls.push_back(w);
    const int n = std::max(3, static_cast<int>((look.u1 - look.u0) / 300.0));
    for (int k = 0; k < n; ++k) {
      const double u = look.u0 + (look.u1 - look.u0) * (k + 0.5) / n, d = wallAt(u);
      if (d < -1e299) continue;
      const gp_Pnt at = gp_Pnt(r.info.at.X(), r.info.at.Y(), std::max(floor + 100.0, top - 60.0)).Translated(right * u + way * (d + 5.0));
      const Object* nearest = nullptr;
      double least = 80.0;
      for (const Object* w : walls) {
        Bnd_Box box = document.worldBounds(*w);
        box.Enlarge(80.0);
        // At any height of the wall: one under a sloping roof is lower than the room's highest.
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        if (at.X() < x0 || at.X() > x1 || at.Y() < y0 || at.Y() > y1) continue;
        try {
          const gp_Pnt p(at.X(), at.Y(), std::clamp(at.Z(), z0 + 90.0, std::max(z0 + 90.0, z1 - 90.0)));
          BRepExtrema_DistShapeShape apart(BRepBuilderAPI_MakeVertex(p).Vertex(), document.worldShape(*w));
          if (apart.IsDone() && apart.Value() < least) least = apart.Value(), nearest = w;
        } catch (const Standard_Failure&) {
        }
      }
      if (!nearest) continue;
      const auto code = house.codes.ofObject.find(nearest->id);
      if (code == house.codes.ofObject.end()) {
        out.bareWall = true;
        if (!runs.empty() && !runs.back().code.empty()) runs.push_back({"", u, u});
        continue;
      }
      out.walls.insert(code->second);
      const double half = (look.u1 - look.u0) / n / 2;
      if (runs.empty() || runs.back().code != code->second) runs.push_back({code->second, u - half, u + half});
      runs.back().u1 = u + half;
    }
  }
  for (const Seen& o : openings) board.shun({o.u0, o.z0, o.u1, o.z1});
  for (const Run& run : runs) {
    if (run.code.empty()) continue;
    const double size = ringSize(run.code), h = 5.0 * sp;
    if (const auto at = board.place(size, h, {std::max(look.u0, run.u0 - h), floor, std::min(look.u1, run.u1 + h), top}, gp_Pnt2d((run.u0 + run.u1) / 2, floor + (top - floor) * 0.6)))
      board.mark(*at, run.code, size, h);
    else
      out.unplaced.push_back(run.code);
  }

  // Lane detailrest2: the walls' finish, once on each face (what the wall is made of is its own ring; the room's head has both).
  if (const auto c = house.codes.wallOf.find(r.info.id); c != house.codes.wallOf.end()) {
    const double size = ringSize(c->second), h = 5.0 * sp;
    if (const auto at = board.place(size, h, {look.u0, floor, look.u1, top}, gp_Pnt2d((look.u0 + look.u1) / 2, floor + (top - floor) * 0.4))) board.mark(*at, c->second, size, h);
  }

  // Its name under it, and its box.
  const std::string letter = std::string(kLetters[look.side]) + (look.number > 1 ? std::to_string(look.number) : "");
  const std::string caption = r.info.name + "　" + letter;
  under -= (kCaption + 1.5) * sp;
  v.items.push_back(words(gp_Pnt2d((look.u0 + look.u1) / 2, under + kCaption * sp / 2), caption, kCaption));
  const double half = wordsWidth(caption, kCaption) * sp / 2, middle = (look.u0 + look.u1) / 2;
  const double x0 = std::min(look.u0 - kBeside, middle - half), x1 = std::max(side, middle + half);
  out.width = x1 - x0, out.height = over - under, out.floorAt = floor - under;
  const auto shift = [&](gp_Pnt2d& p) { p.SetCoord(p.X() - x0, p.Y() - under); };
  for (Item& i : v.items) {
    for (gp_Pnt2d& p : i.points) shift(p);
    for (auto& hole : i.holes)
      for (gp_Pnt2d& p : hole) shift(p);
    shift(i.centre), shift(i.labelAnchor);
  }
  for (auto& d : v.dimensions) shift(d.a), shift(d.b);
  for (auto& b : v.blanks) shift(b.first), shift(b.second);
  v.members.clear();
  v.bracingMarks.clear();
  return out;
}

// ---- the rooms' words, the sheets

std::vector<std::string> headOf(const House& house, const Room& r, const std::set<std::string>& walls, bool bareWall) {
  const auto given = [](const std::string& w) { return w.empty() ? kOpen : w; };
  std::vector<std::string> out;
  out.push_back(r.info.name + (r.level.empty() ? "" : "（" + r.level + "）"));
  out.push_back(r.sloped ? "勾配天井 平均CH=" + mm(*r.ceiling - r.floor) + "（" + mm(r.sloped->lowest) + "〜" + mm(r.sloped->highest) + "）"
                : r.finish.noCeiling ? std::string("天井なし")
                : r.ceiling ? "CH=" + mm(*r.ceiling - r.floor)
                            : "CH " + kOpen + "（壁の上端まで描く）");
  const auto code = [&](const std::map<ObjectId, std::string>& of) {
    const auto it = of.find(r.info.id);
    return it == of.end() ? kOpen : it->second;
  };
  const bool noFloor = isVoidRoom(r.info.name, r.finish.use);  // lane drawreview7: as the 仕上げ表 (―（床なし）)
  out.push_back(noFloor ? "床 なし（下の階の天井から 2 階の床までの縁の仕上げは " + kOpen + "。この図に描いていない）" : "床 " + code(house.codes.floorOf));
  std::string made;
  for (const std::string& w : walls) made += (made.empty() ? "" : "・") + w;
  if (bareWall || walls.empty()) made += (made.empty() ? "" : "・") + std::string("構成 ") + kOpen;
  out.push_back("壁 " + made + " 仕上 " + code(house.codes.wallOf));  // lane detailrest2: by its symbol, as the floor and the ceiling
  if (!r.finish.noCeiling) out.push_back("天井 " + code(house.codes.ceilingOf));
  if (!noFloor || !r.finish.skirting.empty()) out.push_back("巾木 " + given(r.finish.skirting));
  if (!r.finish.noCeiling) out.push_back("廻り縁 " + given(r.finish.cornice));
  return out;
}
std::vector<std::string> wrapped(const std::vector<std::string>& parts, double width) {
  std::vector<std::string> lines;
  for (const std::string& p : parts) {
    if (!lines.empty() && wordsWidth(lines.back() + "　" + p, kMark) <= width) {
      lines.back() += "　" + p;
      continue;
    }
    lines.push_back("");
    for (std::size_t at = 0; at < p.size();) {  // one longer than the room is wide: broken where it has to be
      std::size_t next = at + 1;
      while (next < p.size() && (static_cast<unsigned char>(p[next]) & 0xC0) == 0x80) ++next;
      if (!lines.back().empty() && wordsWidth(lines.back() + p.substr(at, next - at), kMark) > width) lines.push_back("");
      lines.back() += p.substr(at, next - at);
      at = next;
    }
  }
  return lines;
}

struct Block {  // a row of one room's looks with the room's words over them
  ObjectId room;
  std::vector<Drawn> looks;
  std::vector<std::string> words;
  double width = 0, height = 0, looksHeight = 0, floorAt = 0;
};
constexpr double kBetween = 5.0, kLine = 4.0;  // mm on paper: between two looks, a line of the room's words

void put(draw::View& onto, Drawn& d, double u, double v) {
  const auto shift = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + u, p.Y() + v); };
  for (Item& i : d.view.items) {
    for (gp_Pnt2d& p : i.points) shift(p);
    for (auto& hole : i.holes)
      for (gp_Pnt2d& p : hole) shift(p);
    shift(i.centre), shift(i.labelAnchor);
  }
  for (auto& m : d.view.dimensions) shift(m.a), shift(m.b);
  for (auto& b : d.view.blanks) shift(b.first), shift(b.second);
  onto.items.insert(onto.items.end(), d.view.items.begin(), d.view.items.end());
  onto.dimensions.insert(onto.dimensions.end(), d.view.dimensions.begin(), d.view.dimensions.end());
  onto.blanks.insert(onto.blanks.end(), d.view.blanks.begin(), d.view.blanks.end());
  onto.hatchPatterns.insert(d.view.hatchPatterns.begin(), d.view.hatchPatterns.end());
  onto.symbols.insert(d.view.symbols.begin(), d.view.symbols.end());
  onto.objects += d.view.objects;
}

struct PaperSize {
  const char* name;
  double width, height;  // mm for the drawing inside the frame (DrawingSheet.cpp), less the caption
};
// Less the notes over the drawing (up to 5 lines) and the drawing's caption; laid out below to see that it does fit.
const PaperSize kPapers[] = {{"A4", 251, 98}, {"A3", 374, 193}, {"A2", 548, 316}, {"A1", 795, 490}};
}  // namespace

std::optional<double> trimHeight(const std::string& given) {
  // Full-width figures and letters to ASCII.
  std::string s;
  for (std::size_t i = 0; i < given.size();) {
    const auto byte = [&](std::size_t k) { return static_cast<unsigned char>(k < given.size() ? given[k] : 0); };
    if (byte(i) == 0xEF && (byte(i + 1) == 0xBC || byte(i + 1) == 0xBD)) {
      s += static_cast<char>((byte(i + 1) == 0xBC ? 0x20 : 0x60) + byte(i + 2) - 0x80);
      i += 3;
    } else {
      s += given[i++];
    }
  }
  const auto figureAt = [&](std::size_t at) -> std::optional<double> {
    while (at < s.size() && (s[at] == ' ' || s[at] == '=' || s[at] == ':')) ++at;
    if (at >= s.size() || s[at] < '0' || s[at] > '9') return std::nullopt;
    const double v = std::strtod(s.c_str() + at, nullptr);
    if (v < 5.0 || v > 600.0) return std::nullopt;
    return v;
  };
  for (const std::string word : {"高さ", "高"})
    if (const auto at = s.find(word); at != std::string::npos)
      if (const auto v = figureAt(at + word.size())) return v;
  for (std::size_t i = 0; i < s.size(); ++i)
    if ((s[i] == 'H' || s[i] == 'h') && (i == 0 || !std::isalpha(static_cast<unsigned char>(s[i - 1]))))
      if (const auto v = figureAt(i + 1)) return v;
  return std::nullopt;
}

std::vector<InteriorLook> interiorLooks(const std::vector<gp_Pnt>& outline, const gp_Pnt& marker) {
  std::vector<InteriorLook> out;
  if (outline.size() < 3) return out;
  constexpr double kStep = 50.0, kLeast = 300.0;
  for (int side = 0; side < 4; ++side) {
    const std::vector<Edge> edges = edgesSeen(outline, marker, side);
    std::vector<InteriorLook> looks;
    const auto add = [&](double u, double d) {
      const auto part = partAt(edges, u, d);
      if (!part) return false;
      InteriorLook look;
      look.side = side;
      look.number = static_cast<int>(looks.size()) + 1;
      look.depth = d;
      look.u0 = look.whole0 = part->first, look.u1 = look.whole1 = part->second;
      if (!looks.empty()) {
        // Lane workset4 (例題F の洗面・浴室: one door on a, a2 and a3): of the room's width there, the walls that no look before has.
        constexpr double kFine = 10.0;
        const auto fresh = [&](double at) {
          const Edge* e = metFrom(edges, at, d);
          return e && std::none_of(looks.begin(), looks.end(), [&](const InteriorLook& l) { return at > l.u0 && at < l.u1 && metFrom(edges, at, l.depth) == e; });
        };
        double lo = u, hi = u;
        while (lo - kFine > look.u0 && fresh(lo - kFine)) lo -= kFine;
        while (hi + kFine < look.u1 && fresh(hi + kFine)) hi += kFine;
        // (to the corner, or to where the look before ends, it came to)
        const auto snapped = [&](double at) {
          double best = at, away = 1.5 * kFine;
          const auto near_ = [&](double to) {
            if (std::abs(to - at) < away) best = to, away = std::abs(to - at);
          };
          for (const Edge& e : edges) near_(e.a.X()), near_(e.b.X());
          for (const InteriorLook& l : looks) near_(l.u0), near_(l.u1);
          return best;
        };
        if (lo - look.u0 > 3 * kFine) look.u0 = snapped(lo);
        if (look.u1 - hi > 3 * kFine) look.u1 = snapped(hi);
      }
      look.far = d;
      for (double at = look.u0 + 0.5; at < look.u1; at += std::min(kStep, std::max(1.0, (look.u1 - look.u0) / 4)))
        if (const Edge* e = metFrom(edges, at, d)) look.far = std::max(look.far, e->at(at));
      looks.push_back(look);
      return true;
    };
    add(0.0, 0.0);
    for (int more = 0; more < 8; ++more) {
      // The widest part of a wall that no look so far meets.
      double best = kLeast, bestU = 0, bestD = 0;
      for (const Edge& e : edges) {
        if (!e.faces) continue;
        const double lo = std::min(e.a.X(), e.b.X()), hi = std::max(e.a.X(), e.b.X());
        double from = lo;
        bool open = false;
        const auto close = [&](double to) {
          if (open && to - from > best) best = to - from, bestU = (from + to) / 2, bestD = e.at(bestU);
          open = false;
        };
        for (double u = lo + 0.5; u < hi; u += kStep) {
          const bool met = std::any_of(looks.begin(), looks.end(), [&](const InteriorLook& l) { return u > l.u0 && u < l.u1 && metFrom(edges, u, l.depth) == &e; });
          if (met) close(u);
          else if (!open) open = true, from = u;
        }
        close(hi);
      }
      if (best <= kLeast) break;
      double back = -1e300;  // the wall behind the viewer there
      for (const Edge& e : edges)
        if (e.over(bestU) && e.at(bestU) < bestD - 1.0) back = std::max(back, e.at(bestU));
      if (back < -1e299 || !add(bestU, (bestD + back) / 2)) break;
    }
    out.insert(out.end(), looks.begin(), looks.end());
  }
  return out;
}

static std::vector<InteriorDetailSheet> sheetsMade(const Document& document, const std::string& paper);
std::vector<InteriorDetailSheet> interiorDetailSheets(const Document& document, const std::string& paper) {
  // Made of the model alone: kept while it stays (the set made again after a word is moved by hand).
  return document.kept<std::vector<InteriorDetailSheet>>("interiorDetailSheets/" + paper, [&] { return sheetsMade(document, paper); });
}
// `unitBaths`: the storey -> the rooms left out.
static std::vector<RoomPlan> roomsOfSheets(const Document& document, std::map<std::string, std::vector<std::string>>& unitBaths) {
  std::vector<RoomPlan> rooms;
  const std::vector<RoomInfo> all = Modeler::roomsIn(document);
  const std::vector<ObjectId> asked = detailDrawingsOf(document).elevationRooms;
  const std::vector<FixtureInfo> fixtures = fixturesIn(document);
  std::vector<OpeningRow> openings;
  const auto take = [&](const RoomInfo& info, bool named) {
    if (info.id.empty() || !info.closed || !document.isVisible(info.id)) return;
    auto r = interior::roomOf(document, info);
    if (!r || r->outline.size() < 3) return;
    // Lane refcompare3: a wall ending in the room leaves its inner area open, not where its walls' faces are: as on the plan.
    if (!r->inner && r->info.faces.size() >= 3) r->outline = r->info.faces, r->inner = true;
    if (!named) {
      for (const FixtureInfo& f : fixtures) {
        if (f.kind != "unit_bath" || std::abs(f.position.Z() - r->floor) > 700.0) continue;
        bool in = false;
        for (std::size_t i = 0, j = r->outline.size() - 1; i < r->outline.size(); j = i++) {
          const gp_Pnt &a = r->outline[i], &b = r->outline[j];
          if ((a.Y() > f.position.Y()) != (b.Y() > f.position.Y()) && f.position.X() < (b.X() - a.X()) * (f.position.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
        }
        if (in) {
          // Lane workset2 (例題F・N: the 洗面 and the bath in one room): a room with as much again beside the unit is drawn.
          double area = 0, own = 0;
          const auto bath = f.outline();
          for (std::size_t i = 0, j = r->outline.size() - 1; i < r->outline.size(); j = i++) area += (r->outline[j].X() * r->outline[i].Y() - r->outline[i].X() * r->outline[j].Y()) / 2;
          for (std::size_t i = 0, j = bath.size() - 1; i < bath.size(); j = i++) own += (bath[j].X() * bath[i].Y() - bath[i].X() * bath[j].Y()) / 2;
          if (bath.size() >= 3 && std::abs(area) > 1.8 * std::abs(own)) continue;
          unitBaths[r->level].push_back(r->info.name);
          return;
        }
      }
    }
    RoomPlan p{std::move(*r), {}};
    p.looks = interiorLooks(p.room.outline, p.room.info.at);
    // Lane workset4: a look broken off in an opening goes on to its end (no half window with half its width).
    for (InteriorLook& l : p.looks) {
      if (!l.open0() && !l.open1()) continue;
      const gp_Vec way(kLook[l.side][0], kLook[l.side][1], 0), right(way.Y(), -way.X(), 0);
      if (openings.empty()) openings = openingSchedule(document).rows;
      for (const OpeningRow& o : openings) {
        if (std::find(p.room.info.walls.begin(), p.room.info.walls.end(), o.host) == p.room.info.walls.end() || std::abs(gp_Vec(o.normal).Dot(way)) < 0.7) continue;
        if (o.bottom + o.height < p.room.floor + 1.0 || o.bottom > p.room.top) continue;
        const gp_Vec to(gp_Pnt(p.room.info.at.X(), p.room.info.at.Y(), o.center.Z()), o.center);
        const double u = to.Dot(right), d = to.Dot(way), half = o.width / 2 + 60.0;
        if (d < l.depth || d > l.far + 300.0) continue;
        if (l.open0() && u - half < l.u0 && u + half > l.u0 + 60.0) l.u0 = std::max(l.whole0, u - half);
        if (l.open1() && u + half > l.u1 && u - half < l.u1 - 60.0) l.u1 = std::min(l.whole1, u + half);
      }
    }
    if (!p.looks.empty()) rooms.push_back(std::move(p));
  };
  if (asked.empty()) {
    for (const RoomInfo& info : all) take(info, false);
  } else {
    for (const ObjectId& id : asked)
      for (const RoomInfo& info : all)
        if (info.id == id) take(info, true);
  }
  std::stable_sort(rooms.begin(), rooms.end(), [](const RoomPlan& a, const RoomPlan& b) { return std::llround(a.room.info.at.Z() / 1000.0) < std::llround(b.room.info.at.Z() / 1000.0); });

  return rooms;
}
std::vector<ObjectId> interiorDetailRooms(const Document& document) {
  std::map<std::string, std::vector<std::string>> unitBaths;
  std::vector<ObjectId> out;
  for (const RoomPlan& p : roomsOfSheets(document, unitBaths)) out.push_back(p.room.info.id);
  return out;
}
static std::vector<InteriorDetailSheet> sheetsMade(const Document& document, const std::string& paper) {
  std::vector<InteriorDetailSheet> out;
  std::map<std::string, std::vector<std::string>> unitBaths;
  const std::vector<RoomPlan> rooms = roomsOfSheets(document, unitBaths);
  if (rooms.empty()) return out;
  const House house(document);
  std::vector<std::string> levels;
  for (const RoomPlan& p : rooms)
    if (std::find(levels.begin(), levels.end(), p.room.level) == levels.end()) levels.push_back(p.room.level);

  const std::string base = paper == "auto" ? "A3" : paper;
  for (const std::string& level : levels) {
    struct Kept {
      const RoomPlan* plan;
      std::vector<Drawn> looks;
      std::set<std::string> walls;
      bool bare = false;
    };
    std::vector<Kept> kept;
    std::vector<std::string> problems, trimWords, unplaced;
    int guides = 0, proposed = 0;
    bool more = false;  // an a2 …
    bool air = false;
    double widest = 0, tallest = 0;
    for (const RoomPlan& p : rooms) {
      if (p.room.level != level) continue;
      Kept k{&p, {}, {}, false};
      std::vector<std::string> missed;
      // Lane perf7: the room's looks at once (their hidden lines in the workers), each of the part of the model it sees.
      std::vector<std::pair<Document, draw::ViewSpec>> seen;
      for (const InteriorLook& l : p.looks) {
        draw::ViewSpec at = lookSpec(house, p.room, l);
        Document part = partSeen(house, p.room, l, at);
        seen.emplace_back(std::move(part), std::move(at));
      }
      std::vector<std::pair<const Document*, draw::ViewSpec>> asked;
      for (const auto& [part, at] : seen) asked.emplace_back(&part, at);
      std::vector<Result<draw::View>> views = draw::makeViews(asked);
      for (std::size_t n = 0; n < p.looks.size(); ++n) {
        const InteriorLook& l = p.looks[n];
        auto d = drawLook(house, p.room, l, true, std::move(views[n]));
        if (!d) {
          problems.push_back(p.room.info.name + " " + kLetters[l.side] + "：" + d.error());
          continue;
        }
        more = more || l.number > 1;
        guides += d->guides;
        proposed += d->proposed;
        air = air || d->air;
        k.walls.insert(d->walls.begin(), d->walls.end());
        k.bare = k.bare || d->bareWall;
        for (const std::string& u : d->unplaced) missed.push_back(std::string(kLetters[l.side]) + (l.number > 1 ? std::to_string(l.number) : "") + " の " + u);
        widest = std::max(widest, d->width), tallest = std::max(tallest, d->height);
        k.looks.push_back(std::move(*d));
      }
      if (!missed.empty()) {
        std::string list;
        for (const std::string& m : missed) list += (list.empty() ? "" : "・") + m;
        unplaced.push_back(p.room.info.name + "（" + list + "）");
      }
      const auto wants = [&](const std::string& w, const char* what) {
        if (!w.empty() && w != "なし" && !trimHeight(w)) trimWords.push_back(p.room.info.name + "の" + what);
      };
      wants(p.room.finish.skirting, "巾木");
      if (!p.room.sloped && !p.room.finish.noCeiling) wants(p.room.finish.cornice, "廻り縁");
      if (!k.looks.empty()) kept.push_back(std::move(k));
    }
    if (kept.empty()) continue;
    // The paper: the set's, else the smallest larger one the widest wall and the tallest go on.
    const PaperSize* size = nullptr;
    for (const PaperSize& p : kPapers) {
      if (!size && base != p.name) continue;
      size = &p;
      if (widest / kScale <= p.width && tallest / kScale + 3 * kLine <= p.height) break;
    }
    if (!size) size = &kPapers[1];

    double room = size->height;  // of the paper, made less when what was put on it did not fit
    std::vector<InteriorDetailSheet> sheets;
    // Lane drawpolish3 (例題J 1FL 展開図 5 at 1:75, its words over each other, and every other sheet with one row): the words
    // of the dimensions stand a little out of the looks at the ends of a row: a row a little shorter is tried at each
    // height before the height is made less.
    double across = size->width;
    for (int tries = 0; tries < 12; ++tries, room *= tries % 2 == 0 ? 0.88 : 1.0) {
      across = size->width * (tries % 2 == 0 ? 1.0 : 0.94);
      sheets.clear();
      // Every room's looks in rows no wider than the paper, under the room's words.
      std::vector<Block> blocks;
      for (const Kept& k : kept) {
        std::vector<Block> of;
        for (const Drawn& d : k.looks) {
          if (of.empty() || of.back().width + kBetween * kScale + d.width > across * kScale) of.emplace_back();
          Block& b = of.back();
          b.width += (b.looks.empty() ? 0 : kBetween * kScale) + d.width;
          // Their floors on one line.
          const double above = std::max(b.looksHeight - b.floorAt, d.height - d.floorAt);
          b.floorAt = std::max(b.floorAt, d.floorAt), b.looksHeight = above + b.floorAt;
          b.looks.push_back(d);
        }
        const auto head = headOf(house, k.plan->room, k.walls, k.bare);
        for (std::size_t i = 0; i < of.size(); ++i) {
          Block& b = of[i];
          b.room = k.plan->room.info.id;
          b.width = std::max(b.width, std::min(100.0, size->width) * kScale);
          b.words = i == 0 ? wrapped(head, b.width / kScale) : std::vector<std::string>{head.front() + "（続き）"};
          b.height = b.looksHeight + (static_cast<double>(b.words.size()) * kLine + 1.0) * kScale;
          blocks.push_back(std::move(b));
        }
      }
      // The rows of the sheets: blocks side by side while they fit.
      double x = 0, y = 0, row = 0;  // y: down from the sheet's top
      InteriorDetailSheet* sheet = nullptr;
      // Lane drawpolish4 (例題G 「「下地」の破線は…」 on the last sheet of the storey, which had none): what each sheet's own looks have.
      struct Has {
        bool products = false, furnishings = false, backing = false, backingOpen = false, close = false, hood = false, offWall = false;
      };
      std::vector<Has> has;
      for (Block& b : blocks) {
        if (sheet && x + b.width > across * kScale) x = 0, y += row + kBetween * kScale, row = 0;
        if (!sheet || (y > 0 || x > 0 ? y + b.height > room * kScale : false)) {
          sheets.emplace_back();
          has.emplace_back();
          sheet = &sheets.back();
          x = y = row = 0;
        }
        if (std::find(sheet->rooms.begin(), sheet->rooms.end(), b.room) == sheet->rooms.end()) sheet->rooms.push_back(b.room);
        for (std::size_t i = 0; i < b.words.size(); ++i)
          sheet->view.items.push_back(words(gp_Pnt2d(x, -y - (i + 0.5) * kLine * kScale), b.words[i], kMark, 0, 1));
        sheet->view.items.push_back(segment(Pen::Text, gp_Pnt2d(x, -y - (b.words.size() * kLine + 0.3) * kScale), gp_Pnt2d(x + b.width, -y - (b.words.size() * kLine + 0.3) * kScale)));
        double at = x;
        for (Drawn& d : b.looks) {
          Has& h = has.back();
          h.products = h.products || d.fixtures, h.furnishings = h.furnishings || d.furnishings, h.close = h.close || d.close, h.hood = h.hood || d.hood, h.offWall = h.offWall || d.offWall;
          h.backing = h.backing || d.backing, h.backingOpen = h.backingOpen || d.backingOpen;
          put(sheet->view, d, at, -y - b.height + b.floorAt - d.floorAt);
          at += d.width + kBetween * kScale;
        }
        x += b.width + 2 * kBetween * kScale;
        row = std::max(row, b.height);
      }
      bool fits = true;
      for (std::size_t k = 0; k < sheets.size(); ++k) {
        InteriorDetailSheet& s = sheets[k];
        s.level = level;
        s.name = (level.empty() ? "" : levelLabel(document, level) + " ") + "展開図" + (sheets.size() > 1 ? " " + std::to_string(k + 1) : "");
        s.scale = kScale;
        if (paper != "auto" && size->name != base) s.paper = size->name;
        draw::View& v = s.view;
        v.spec = specOf(kept.front().plan->room, kept.front().plan->looks.front());
        v.spec.window.reset();
        v.spec.title = s.name;
        Rect box;
        for (const Item& i : v.items)
          for (const gp_Pnt2d& p : i.points) box.add(p.X(), p.Y());
        v.minU = box.x0, v.minV = box.y0, v.maxU = box.x1, v.maxV = box.y1;
        v.calculationNotes.push_back(std::string("a・b・c・d は室の中から見る向き（a：平面図の上、b：右、c：下、d：左）。") +
                                     (more ? "a2・b2 などは、同じ向きの奥や手前にある別の壁（ほかの図に描いた所は破断線で止める）。" : ""));
        v.calculationNotes.push_back("○の W（壁の構成）・WF（壁の仕上げ）・FF・C の中身は「部位の構成表」、開口の符号は「建具表」を見ます。");
        // Lane refcompare3, drawpolish4: a sign's note is on the sheets the sign is on; the rest is on the storey's last.
        const auto drawn = [&](std::initializer_list<const char*> starts) {
          return std::any_of(v.items.begin(), v.items.end(), [&](const Item& i) {
            return i.kind == Item::Kind::Text && std::any_of(starts.begin(), starts.end(), [&](const char* s) { return i.text.rfind(s, 0) == 0; });
          });
        };
        if (air && drawn({"給気口 H", "換気扇 H", "レンジフード H"}))
          v.calculationNotes.push_back("○に×は、給気口・換気扇・レンジフードの空気が壁を通る所の印（H は床からの高さ。口と器具の大きさは製品の図による）。");
        if (has[k].products) v.calculationNotes.push_back("キッチン・洗面化粧台・便器などは、製品の幅と高さの四角で描いています（形は製品の図による）。");
        if (has[k].offWall) v.calculationNotes.push_back("レンジフード・換気扇の＋は、壁から離れて置いた物の中心と床からの高さです（排気が向かう壁の図に書く。壁を通る所ではない）。");
        if (has[k].hood) v.calculationNotes.push_back("レンジフードの＋は中心と床からの高さです。大きさは未入力（製品で決める）。");
        if (has[k].furnishings) v.calculationNotes.push_back("造…は造作の符号です。寸法・材料・仕上・金物は「造作の図」と「造作表」を見ます。");
        if (has[k].backing)
          v.calculationNotes.push_back(std::string("「下地」の破線は、物を壁だけで支える所（手すり・棚・エアコンなど）の印です。石こうボードだけでは支えられないので、合板などの下地を入れます。") +
                                       (has[k].backingOpen ? "材料が書いてない所は 下地の材料 " + kOpen + "。" : ""));
        if (has[k].close) v.calculationNotes.push_back("壁に沿って " + mm(kClose) + " mm 以内に並ぶ器具は、位置の寸法を端の 1 つにだけ書いています。");
        if (k + 1 != sheets.size()) continue;
        const auto listed = [](const std::vector<std::string>& of) {
          std::string w;
          for (const std::string& o : of) w += (w.empty() ? "" : "・") + o;
          return w;
        };
        if (proposed) v.calculationNotes.push_back(proposedDevicesNote(proposed));
        // Lane drawreview5: the storey's devices each once (one is on two looks: a and a2), in the 電灯・コンセント図's own words, so
        // 「着工前に確かめる事」 has them in one row.
        if (guides)
          for (const LightRoom& r : house.light.rooms)
            if (r.id == kept.front().plan->room.info.id) {
              if (std::string note = guideDevicesNote(guideDevicesOn(document, house.light, r.storey)); !note.empty())
                v.calculationNotes.push_back(std::move(note));
              break;
            }
        if (!trimWords.empty()) v.calculationNotes.push_back("高さが読めず、線を描いていない物：" + listed(trimWords) + "。「H60」のように高さを入れると描きます。");
        if (const auto ub = unitBaths.find(level); ub != unitBaths.end()) v.calculationNotes.push_back("ユニットバスの室は描いていません：" + listed(ub->second) + "。");
        if (!unplaced.empty()) v.calculationNotes.push_back("狭くて図に書けなかった記号：" + listed(unplaced) + "。");
        for (const std::string& p : problems) v.calculationNotes.push_back("描けなかった面：" + p);
      }
      if (paper == "auto") break;
      for (const InteriorDetailSheet& s : sheets) {
        draw::SheetSpec spec;
        spec.scale = kScale;
        spec.paper = size->name;
        spec.title.drawing = s.name;
        const auto laid = draw::layoutSheetWithTables(s.view, {}, spec);
        fits = fits && laid && !laid->overflows;
      }
      if (fits) break;
    }
    for (InteriorDetailSheet& s : sheets) out.push_back(std::move(s));
  }
  return out;
}
}  // namespace sbr::doc
