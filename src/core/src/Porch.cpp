// Lane porch (docs/428 §4 の 6 と 8 の外の段, docs/lanes/porch.md): a porch (ポーチ) and the steps on the ground outside
// a door (外の段). See sbr/doc/Porch.h.
#include "sbr/doc/Porch.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr const char* kKind = "porch";
constexpr double kMaxRise = 180.0;  // the default steps' rise at most (for drawing: no law's value)
// The sources (read in this lane, 2026-12-06).
constexpr const char* kKanagawa = "神奈川県 建築基準法取扱基準（令和7年4月1日版・同年12月1日一部改訂。横浜市の取扱基準集が案内）";
constexpr const char* kGroundText =
    "屋根・柱・壁の無い地面の上の物は建築物の部分として数えない（法2条1号の読み。資料に個別の項目なし）";

std::string attributeOf(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  const long long r = std::llround(v);
  std::string s = std::to_string(std::llabs(r));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (r < 0 ? "−" : "") + s;
}
std::string m2(double mm2) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", mm2 / 1e6);
  return std::string(buf) + " m²";
}
std::string typeLabel(const std::string& type) {
  return type == "recessed" ? "寄り付き型" : type == "ground" ? "地面の段（屋根なし）" : "ひさし型";
}

TopoDS_Shape prism(std::vector<gp_Pnt> polygon, double z0, double z1) {
  double area2 = 0.0;
  for (std::size_t i = 0; i < polygon.size(); ++i) {
    const gp_Pnt& p = polygon[i];
    const gp_Pnt& n = polygon[(i + 1) % polygon.size()];
    area2 += p.X() * n.Y() - n.X() * p.Y();
  }
  if (std::abs(area2) < 1e-6 || z1 - z0 < 1e-6) return {};
  if (area2 < 0) std::reverse(polygon.begin(), polygon.end());
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : polygon) wire.Add(gp_Pnt(p.X(), p.Y(), z0));
  wire.Close();
  if (!wire.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism made(face.Face(), gp_Vec(0, 0, z1 - z0));
  if (!made.IsDone()) return {};
  return made.Shape();
}

// The porch's frame on the plan: its middle on the wall's face, out from the wall, to the right seen from outside.
struct Frame {
  gp_Pnt face;
  gp_Vec out, along;
  gp_Pnt at(double u, double n) const { return gp_Pnt(face.X() + along.X() * u + out.X() * n, face.Y() + along.Y() * u + out.Y() * n, 0.0); }
  std::vector<gp_Pnt> rect(double u0, double n0, double u1, double n1) const { return {at(u0, n0), at(u1, n0), at(u1, n1), at(u0, n1)}; }
};

struct Door {
  Modeler::OpeningInfo info;
  double floorLevel = 0.0;  // the storey's FL behind it
};
Result<Door> doorOf(const Document& document, const ObjectId& host, const std::string& opening) {
  using R = Result<Door>;
  const Object* wall = document.find(host);
  if (!wall) return R::failure("The wall is not found");
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return R::failure(list.status().message());
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) {
    return o.id == opening || std::to_string(o.index) == opening;
  });
  if (it == list->end()) return R::failure("No opening '" + opening + "' in this wall");
  if (std::abs(it->normal.Z()) > 1e-6) return R::failure("A porch goes in front of a door in a wall");
  Door d;
  d.info = *it;
  d.floorLevel = it->bottom;
  double best = -1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (!isGroundLevelName(l.name) && l.elevation <= it->bottom + 1.0 && l.elevation > best) best = l.elevation;
  if (best > -1e299) d.floorLevel = best;
  return d;
}
double groundOf(const Document& document) {
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name)) return l.elevation;
  return 0.0;
}
// The canopy over the door (made by make_canopy over the same opening), or the one named.
const Object* canopyFor(const Document& document, const ObjectId& host, const std::string& openingId, const std::string& named) {
  if (!named.empty()) {
    const Object* c = document.find(named);
    return c && attributeOf(*c, "kind") == "canopy" ? c : nullptr;
  }
  for (const Object& o : document.objects())
    if (attributeOf(o, "kind") == "canopy" && attributeOf(o, "host") == host && attributeOf(o, "opening") == openingId) return &o;
  return nullptr;
}
// The earth floor (土間) just behind the door, if any.
std::optional<double> earthFloorTopBehind(const Document& document, const Door& door) {
  const gp_Vec n(door.info.normal.X(), door.info.normal.Y(), 0);
  const gp_Pnt in(door.info.center.X() - n.X() * (door.info.depth + 150.0), door.info.center.Y() - n.Y() * (door.info.depth + 150.0), 0);
  for (const EarthFloorShape& s : earthFloorsIn(document)) {
    bool inside = false;
    const auto& p = s.outline;
    for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
      if ((p[i].Y() > in.Y()) != (p[j].Y() > in.Y()) &&
          in.X() < (p[j].X() - p[i].X()) * (in.Y() - p[i].Y()) / (p[j].Y() - p[i].Y()) + p[i].X())
        inside = !inside;
    if (inside) return s.top();
  }
  return std::nullopt;
}

json specJson(const PorchSpec& s) {
  json posts = json::array();
  for (const PorchPost& p : s.posts) posts.push_back({{"along", p.along}, {"out", p.out}, {"wall", p.wall}});
  json j{{"type", s.type}, {"opening", s.opening}, {"width", s.width}, {"depth", s.depth}, {"shift", s.shift},
         {"steps", s.steps}, {"tread", s.tread}, {"posts", posts}, {"post_size", s.postSize}, {"wall_thickness", s.wallThickness},
         {"enclosed", s.enclosed}, {"recess", {s.recessWidth, s.recessDepth}}, {"canopy", s.canopy}, {"finish", s.finish}};
  if (s.top) j["top"] = *s.top;
  if (s.ground) j["ground"] = *s.ground;
  return j;
}

// The rise of each step and the number of treads in front, for a porch from `ground` up to `top`.
std::pair<double, int> stepsOf(double top, double ground, int asked) {
  const double h = top - ground;
  if (h <= 1.0) return {0.0, 0};
  const int risers = asked >= 0 ? asked + 1 : std::max(1, static_cast<int>(std::ceil(h / kMaxRise - 1e-9)));
  return {h / risers, risers - 1};
}
}  // namespace

std::string porchLevelText(double z, double datum, const char* name) {
  const long long d = std::llround(z - datum);
  return std::string(name) + (d == 0 ? "±0" : (d > 0 ? "+" : "−") + std::to_string(std::llabs(d)));
}

std::vector<PlanRect> eavesCountedCells(const PlanRect& c, const std::vector<std::pair<double, double>>& lines, bool leftFree,
                                        bool rightFree) {
  std::vector<PlanRect> out;
  if (c.x1 - c.x0 < 1.0 || c.y1 < 1.0) return out;
  // The lines between posts standing at one depth (the front line of 図2-9's upper drawings).
  struct Front { double xa, xb, y; };
  std::vector<std::pair<double, double>> sorted = lines;
  std::sort(sorted.begin(), sorted.end());
  std::vector<Front> fronts;
  for (std::size_t i = 0; i + 1 < sorted.size(); ++i)
    if (std::abs(sorted[i].second - sorted[i + 1].second) < 1.0 && sorted[i + 1].first - sorted[i].first > 1.0)
      fronts.push_back({sorted[i].first, sorted[i + 1].first, sorted[i].second});
  std::vector<double> xs{c.x0, c.x1, c.x0 + 1000.0, c.x1 - 1000.0}, ys{0.0, c.y1, c.y1 - 1000.0};
  for (const auto& [x, y] : lines) {
    xs.push_back(x);
    ys.push_back(y);
  }
  const auto tidy = [](std::vector<double>& v, double lo, double hi) {
    for (double& x : v) x = std::clamp(x, lo, hi);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end(), [](double a, double b) { return std::abs(a - b) < 0.5; }), v.end());
  };
  tidy(xs, c.x0, c.x1);
  tidy(ys, 0.0, c.y1);
  const auto counted = [&](double x, double y) {
    for (const Front& f : fronts)  // enclosed by the posts' centre lines and the wall's
      if (x > f.xa && x < f.xb && y < f.y) return true;
    // The front: a front line between the point and the edge, its overhang under 1 m: cut there; else 1 m back.
    {
      double nearest = -1e300;
      for (const Front& f : fronts)
        if (x > f.xa && x < f.xb && f.y > y && f.y < c.y1) nearest = std::max(nearest, f.y);
      const double bound = nearest > -1e299 && c.y1 - nearest < 1000.0 ? nearest : c.y1 - 1000.0;
      if (y >= bound) return false;
    }
    if (leftFree) {
      double nearest = 1e300;
      for (const auto& [lx, ly] : lines)
        if (y < ly && lx > c.x0 && lx < x) nearest = std::min(nearest, lx);
      const double bound = nearest < 1e299 && nearest - c.x0 < 1000.0 ? nearest : c.x0 + 1000.0;
      if (x <= bound) return false;
    }
    if (rightFree) {
      double nearest = -1e300;
      for (const auto& [lx, ly] : lines)
        if (y < ly && lx < c.x1 && lx > x) nearest = std::max(nearest, lx);
      const double bound = nearest > -1e299 && c.x1 - nearest < 1000.0 ? nearest : c.x1 - 1000.0;
      if (x >= bound) return false;
    }
    return true;
  };
  for (std::size_t i = 0; i + 1 < xs.size(); ++i)
    for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
      if (xs[i + 1] - xs[i] < 0.5 || ys[j + 1] - ys[j] < 0.5) continue;
      if (counted((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2)) out.push_back({xs[i], ys[j], xs[i + 1], ys[j + 1]});
    }
  return out;
}

std::optional<PorchInfo> porchOf(const Document& document, const Object& o) {
  if (attributeOf(o, "kind") != kKind) return std::nullopt;
  const json j = json::parse(attributeOf(o, kKind), nullptr, false);
  if (!j.is_object() || !j.contains("face") || !j.contains("out")) return std::nullopt;
  PorchInfo p;
  p.id = o.id;
  p.name = o.name;
  const auto made = porchSpecFromJson(j.value("spec", json::object()).dump());
  if (!made) return std::nullopt;
  p.spec = *made;
  p.spec.host = attributeOf(o, "host");
  p.face = gp_Pnt(j.at("face")[0].get<double>(), j.at("face")[1].get<double>(), 0);
  p.out = gp_Dir(j.at("out")[0].get<double>(), j.at("out")[1].get<double>(), 0);
  p.along = gp_Dir(gp_Vec(0, 0, 1).Crossed(gp_Vec(p.out)));
  p.behind = j.value("behind", 0.0);
  p.rise = j.value("rise", 0.0);
  p.groundZ = j.value("ground_z", 0.0);
  p.topZ = j.value("top_z", 0.0);
  p.floorLevel = j.value("fl", p.topZ);
  p.spec.top = p.topZ;
  p.spec.ground = p.groundZ;
  p.spec.steps = j.value("treads", 0);
  const std::string openingId = j.value("opening_id", std::string());
  if (!document.find(p.spec.host)) {
    p.problems.push_back("扉の壁がありません（消された）。");
  } else if (const auto door = doorOf(document, p.spec.host, openingId); !door) {
    p.problems.push_back("扉（開口）がありません（消された・壁を作り直した）。ポーチを作り直します。");
  } else {
    const gp_Vec n(door->info.normal.X(), door->info.normal.Y(), 0);
    const gp_Pnt c(door->info.center.X(), door->info.center.Y(), 0);
    const gp_Vec a = gp_Vec(0, 0, 1).Crossed(n);
    const gp_Pnt expected(c.X() + a.X() * p.spec.shift, c.Y() + a.Y() * p.spec.shift, 0);
    if (expected.Distance(p.face) > 1.0 || gp_Vec(p.out).Angle(n) > 1e-3)
      p.problems.push_back("扉か壁が動いた・変わった（ポーチは前の位置のまま）。「ポーチを直す」で作り直します。");
  }
  if (const Object* c = canopyFor(document, p.spec.host, openingId, p.spec.canopy)) p.canopy = c->id;
  else if (!p.spec.canopy.empty()) p.problems.push_back("指定した庇がありません。");
  if (j.contains("min") && j.contains("max") && !o.shape.IsNull()) {
    const Bnd_Box box = document.worldBounds(o);
    const gp_Pnt lo(j.at("min")[0].get<double>(), j.at("min")[1].get<double>(), j.at("min")[2].get<double>());
    const gp_Pnt hi(j.at("max")[0].get<double>(), j.at("max")[1].get<double>(), j.at("max")[2].get<double>());
    if (!box.IsVoid() && (box.CornerMin().Distance(lo) > 1.0 || box.CornerMax().Distance(hi) > 1.0))
      p.problems.push_back("ポーチを手で動かした・形を変えた（面積は作った時の寸法で数えています）。");
  }
  return p;
}

std::vector<PorchInfo> porchesIn(const Document& document) {
  std::vector<PorchInfo> out;
  for (const Object& o : document.objects())
    if (auto p = porchOf(document, o)) out.push_back(std::move(*p));
  return out;
}

Result<PorchSpec> porchSpecFromJson(const std::string& argsJson, PorchSpec s) {
  using R = Result<PorchSpec>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object()) return R::failure("The porch's values are not a JSON object");
  try {
    if (a.contains("host")) s.host = a.at("host").get<std::string>();
    if (a.contains("opening")) s.opening = a.at("opening").is_number() ? std::to_string(a.at("opening").get<int>()) : a.at("opening").get<std::string>();
    if (a.contains("type")) s.type = a.at("type").get<std::string>();
    if (a.contains("width")) s.width = a.at("width").get<double>();
    if (a.contains("depth")) s.depth = a.at("depth").get<double>();
    if (a.contains("shift")) s.shift = a.at("shift").get<double>();
    if (a.contains("top")) {
      if (a.at("top").is_null()) s.top.reset();
      else s.top = a.at("top").get<double>();
    }
    if (a.contains("ground")) {
      if (a.at("ground").is_null()) s.ground.reset();
      else s.ground = a.at("ground").get<double>();
    }
    if (a.contains("steps")) s.steps = a.at("steps").get<int>();
    if (a.contains("tread")) s.tread = a.at("tread").get<double>();
    if (a.contains("post_size")) s.postSize = a.at("post_size").get<double>();
    if (a.contains("wall_thickness")) s.wallThickness = a.at("wall_thickness").get<double>();
    if (a.contains("enclosed")) s.enclosed = a.at("enclosed").get<bool>();
    if (a.contains("recess")) {
      const json& r = a.at("recess");
      if (r.is_array() && r.size() == 2) {
        s.recessWidth = r[0].get<double>();
        s.recessDepth = r[1].get<double>();
      } else if (r.is_object()) {
        s.recessWidth = r.value("width", 0.0);
        s.recessDepth = r.value("depth", 0.0);
      } else {
        return R::failure("'recess': {width, depth}");
      }
    }
    if (a.contains("canopy") && a.at("canopy").is_string()) s.canopy = a.at("canopy").get<std::string>();
    if (a.contains("finish")) s.finish = a.at("finish").get<std::string>();
    if (a.contains("name")) s.name = a.at("name").get<std::string>();
    if (a.contains("posts")) {
      const json& p = a.at("posts");
      s.posts.erase(std::remove_if(s.posts.begin(), s.posts.end(), [](const PorchPost& q) { return !q.wall; }), s.posts.end());
      const bool walls = p.is_array() && std::any_of(p.begin(), p.end(), [](const json& q) {
        return (q.is_array() && q.size() > 2 && q[2].get<bool>()) || (q.is_object() && q.value("wall", false));
      });
      if (walls) s.posts.clear();
      if (p.is_string()) {
        if (p.get<std::string>() == "front_corners") s.posts.push_back({1e300, 0, false});  // filled in when made
        else if (p.get<std::string>() != "none") return R::failure("'posts': front_corners, none or a list");
      } else if (p.is_array()) {
        for (const json& q : p) {
          if (q.is_array() && q.size() >= 2) s.posts.push_back({q[0].get<double>(), q[1].get<double>(), q.size() > 2 && q[2].get<bool>()});
          else if (q.is_object()) s.posts.push_back({q.value("along", 0.0), q.value("out", 0.0), q.value("wall", false)});
          else return R::failure("'posts': [[along, out], ...]");
        }
      } else {
        return R::failure("'posts': front_corners, none or a list");
      }
    }
    if (a.contains("wing_walls")) {
      const std::string w = a.at("wing_walls").get<std::string>();
      s.posts.erase(std::remove_if(s.posts.begin(), s.posts.end(), [](const PorchPost& q) { return q.wall; }), s.posts.end());
      if (w == "left" || w == "both") s.posts.push_back({-1e300, 0, true});
      if (w == "right" || w == "both") s.posts.push_back({1e300, 0, true});
      if (w != "left" && w != "right" && w != "both" && w != "none") return R::failure("'wing_walls': left, right, both or none");
    }
  } catch (const std::exception& e) {
    return R::failure(std::string("The porch's values cannot be read: ") + e.what());
  }
  return s;
}

namespace {
struct Built {
  PorchSpec spec;
  Door door;
  Frame frame;
  double behind = 0, top = 0, ground = 0, rise = 0;
  int treads = 0;
  const Object* canopy = nullptr;
  TopoDS_Shape solid;
};

Result<Built> build(const Document& document, PorchSpec s) {
  using R = Result<Built>;
  if (s.type != "canopy" && s.type != "recessed" && s.type != "ground") return R::failure("'type': canopy, recessed or ground");
  const auto door = doorOf(document, s.host, s.opening);
  if (!door) return R::failure(door.error());
  Built b;
  b.door = *door;
  s.opening = door->info.id;
  const bool onGround = s.type == "ground";
  if (s.width <= 0.0) s.width = door->info.width + (onGround ? 200.0 : 600.0);
  if (s.depth <= 0.0) s.depth = onGround ? 600.0 : 910.0;
  if (!(s.width >= 300.0 && s.width <= 10000.0)) return R::failure("A porch is 300 to 10000 wide");
  if (!(s.depth >= 200.0 && s.depth <= 5000.0)) return R::failure("A porch is 200 to 5000 deep");
  if (!(s.tread >= 150.0 && s.tread <= 1000.0)) return R::failure("A step's tread is 150 to 1000");
  if (s.steps > 12) return R::failure("Twelve steps at most");
  if (!(s.postSize >= 60.0 && s.postSize <= 400.0) || !(s.wallThickness >= 60.0 && s.wallThickness <= 300.0))
    return R::failure("Posts are 60 to 400, wing walls 60 to 300 thick");
  if (s.recessWidth < 0.0 || s.recessDepth < 0.0) return R::failure("The recess's sizes are 0 or more");
  if (onGround && (!s.posts.empty() || s.enclosed)) return R::failure("Steps on the ground have no posts, walls or enclosure");
  b.ground = s.ground ? *s.ground : groundOf(document);
  const double doorFoot = door->info.bottom;
  if (s.top) {
    b.top = *s.top;
  } else if (onGround) {
    const double h = doorFoot - b.ground;
    const int risers = std::max(2, static_cast<int>(std::ceil(h / kMaxRise - 1e-9)));
    b.top = doorFoot - h / risers;
  } else if (const auto doma = earthFloorTopBehind(document, *door)) {
    b.top = *doma;
  } else {
    b.top = doorFoot - 180.0;
  }
  if (b.top < b.ground - 1e-6) return R::failure("The porch's top is under the ground");
  if (b.top > doorFoot + 1.0) return R::failure("The porch's top is over the door's foot");
  if (b.top - b.ground > 2000.0) return R::failure("A porch stands 2000 at most above the ground (a higher one is an outdoor stair)");
  std::tie(b.rise, b.treads) = stepsOf(b.top, b.ground, s.steps);
  const gp_Vec n(door->info.normal.X(), door->info.normal.Y(), 0);
  const gp_Vec along = gp_Vec(0, 0, 1).Crossed(n);
  const gp_Pnt c(door->info.center.X(), door->info.center.Y(), 0);
  b.frame = {gp_Pnt(c.X() + along.X() * s.shift, c.Y() + along.Y() * s.shift, 0), n, along};
  b.behind = door->info.depth / 2;
  b.canopy = onGround ? nullptr : canopyFor(document, s.host, door->info.id, s.canopy);
  if (!s.canopy.empty() && !b.canopy) return R::failure("'canopy' does not name a canopy");
  // Posts and wing walls: the shortcuts placed, each checked to stand on the porch.
  const double half = s.width / 2;
  std::vector<PorchPost> posts;
  for (const PorchPost& p : s.posts) {
    if (!p.wall && p.along > 1e299) {  // front_corners
      posts.push_back({-half + s.postSize / 2, s.depth - s.postSize / 2, false});
      posts.push_back({half - s.postSize / 2, s.depth - s.postSize / 2, false});
    } else if (p.wall && std::abs(p.along) > 1e299) {
      posts.push_back({p.along < 0 ? -half + s.wallThickness / 2 : half - s.wallThickness / 2, s.depth, true});
    } else {
      posts.push_back(p);
    }
  }
  for (const PorchPost& p : posts)
    if (std::abs(p.along) > half + 1.0 || p.out <= 0.0 || p.out > s.depth + 1.0)
      return R::failure("A post or wing wall stands off the porch (along within its half width, out within its depth)");
  s.posts = posts;
  double head = b.top + 2400.0;
  if (b.canopy) {
    const json cj = json::parse(attributeOf(*b.canopy, "canopy"), nullptr, false);
    if (cj.is_object()) head = cj.value("top", head) - cj.value("thickness", 0.0);
  }
  if (!posts.empty() && !b.canopy) return R::failure("Posts and wing walls stand under a canopy: make the canopy first (make_canopy)");
  if (head <= b.top + 100.0) return R::failure("The canopy is not over the porch's top");
  // The solid: the floor from the ground, the steps in front, the posts and walls up to the canopy.
  std::vector<TopoDS_Shape> parts;
  const double floorBottom = b.top - b.ground < 1.0 ? b.top - 1.0 : b.ground;  // a porch at the ground: a 1 mm board
  parts.push_back(prism(b.frame.rect(-half, 0, half, s.depth), floorBottom, b.top));
  for (int i = 1; i <= b.treads; ++i)
    parts.push_back(prism(b.frame.rect(-half, s.depth + (i - 1) * s.tread, half, s.depth + i * s.tread), b.ground, b.top - i * b.rise));
  for (const PorchPost& p : posts) {
    if (p.wall) parts.push_back(prism(b.frame.rect(p.along - s.wallThickness / 2, 0, p.along + s.wallThickness / 2, p.out), b.top, head));
    else parts.push_back(prism(b.frame.rect(p.along - s.postSize / 2, p.out - s.postSize / 2, p.along + s.postSize / 2, p.out + s.postSize / 2),
                               b.top, head));
  }
  for (const TopoDS_Shape& part : parts)
    if (part.IsNull()) return R::failure("The porch could not be built");
  if (parts.size() == 1) {
    b.solid = parts.front();
  } else {
    const auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
    if (!all) return R::failure("The porch could not be built: " + all.error());
    b.solid = all.value();
  }
  b.spec = s;
  return b;
}

std::string porchText(const Built& b) {
  const Bnd_Box box = geom::exactBounds(b.solid);
  json spec = specJson(b.spec);
  spec.erase("top");
  spec.erase("ground");
  if (b.spec.top) spec["top"] = *b.spec.top;
  if (b.spec.ground) spec["ground"] = *b.spec.ground;
  return json{{"spec", spec}, {"opening_id", b.door.info.id},
              {"face", {b.frame.face.X(), b.frame.face.Y()}}, {"out", {b.frame.out.X(), b.frame.out.Y()}}, {"behind", b.behind},
              {"top_z", b.top}, {"ground_z", b.ground}, {"rise", b.rise}, {"treads", b.treads}, {"fl", b.door.floorLevel},
              {"door_foot", b.door.info.bottom},
              {"min", {box.CornerMin().X(), box.CornerMin().Y(), box.CornerMin().Z()}},
              {"max", {box.CornerMax().X(), box.CornerMax().Y(), box.CornerMax().Z()}}}
      .dump();
}
}  // namespace

namespace {
Result<ObjectId> addPorch(Modeler& m, const PorchSpec& spec, const Object* was) {
  using R = Result<ObjectId>;
  const auto b = build(m.document(), spec);
  if (!b) return R::failure(b.error());
  Object o;
  if (was) {
    o.attributes = was->attributes;  // what else was put on it (a tag, a material name) stays
    o.layer = was->layer;
    o.name = was->name;
  } else {
    o.name = m.freshName(!spec.name.empty() ? spec.name : spec.type == "ground" ? "外の段" : "ポーチ");
  }
  o.recipe.base = ImportedShape{b->solid, kKind};
  o.attributes["kind"] = kKind;
  o.attributes["host"] = spec.host;
  o.attributes[kKind] = porchText(*b);
  return m.addMadeObject(std::move(o), "Porch");
}
}  // namespace

Result<ObjectId> makePorch(Modeler& m, const PorchSpec& spec) { return addPorch(m, spec, nullptr); }

Result<ObjectId> changePorch(Modeler& m, const ObjectId& id, const PorchSpec& spec) {
  using R = Result<ObjectId>;
  const Object* o = m.document().find(id);
  if (!o) return R::failure("Object not found");
  if (attributeOf(*o, "kind") != kKind) return R::failure("It is not a porch");
  if (o->locked) return R::failure("'" + o->name + "' is locked");
  if (const auto b = build(m.document(), spec); !b) return R::failure(b.error());
  const Object was = *o;
  m.history().beginGroup("Change Porch");
  if (const Status s = m.remove({id}); !s) {
    m.history().abortGroup();
    return R::failure(s.message());
  }
  const auto made = addPorch(m, spec, &was);
  if (!made) {
    m.history().abortGroup();
    return R::failure(made.error());
  }
  m.history().endGroup();
  return *made;
}

// ---- How they count ----

namespace {
// The porch's area frame: x along (from its middle), y out from the wall's centre line.
struct AreaFrame {
  gp_Pnt origin;  // on the wall's centre line
  gp_Vec out, along;
  gp_Pnt at(double x, double y) const { return gp_Pnt(origin.X() + along.X() * x + out.X() * y, origin.Y() + along.Y() * x + out.Y() * y, 0); }
  std::vector<gp_Pnt> rect(const PlanRect& r) const { return {at(r.x0, r.y0), at(r.x1, r.y0), at(r.x1, r.y1), at(r.x0, r.y1)}; }
  double x(const gp_Pnt& p) const { return gp_Vec(origin, gp_Pnt(p.X(), p.Y(), 0)).Dot(along); }
  double y(const gp_Pnt& p) const { return gp_Vec(origin, gp_Pnt(p.X(), p.Y(), 0)).Dot(out); }
};
// A canopy's plan in `f` (its sides and its front from the wall's centre line).
std::optional<PlanRect> canopyRect(const Document& document, const Object& canopy, const AreaFrame& f) {
  const json c = json::parse(attributeOf(canopy, "canopy"), nullptr, false);
  if (!c.is_object() || !c.contains("face") || !c.contains("out")) return std::nullopt;
  gp_Trsf world = document.worldTransform(canopy);
  gp_Pnt face(c.at("face")[0].get<double>(), c.at("face")[1].get<double>(), 0);
  face.Transform(world);
  gp_Vec out(c.at("out")[0].get<double>(), c.at("out")[1].get<double>(), 0);
  out.Transform(world);
  if (out.Magnitude() < 1e-9) return std::nullopt;
  out.Normalize();
  const gp_Vec along = gp_Vec(0, 0, 1).Crossed(out);
  const double half = c.value("width", 0.0) / 2, depth = c.value("depth", 0.0);
  const gp_Pnt a(face.X() - along.X() * half, face.Y() - along.Y() * half, 0);
  const gp_Pnt b(face.X() + along.X() * half + out.X() * depth, face.Y() + along.Y() * half + out.Y() * depth, 0);
  PlanRect r{std::min(f.x(a), f.x(b)), 0.0, std::max(f.x(a), f.x(b)), std::max(f.y(a), f.y(b))};
  return r;
}
// Whether each side of `r` is an end (not against the building).
std::pair<bool, bool> freeSides(const AreaFrame& f, const PlanRect& r, const PlanTest& inBuilding) {
  if (!inBuilding) return {true, true};
  const double y = std::min(r.y1 / 2, 300.0);
  const gp_Pnt left = f.at(r.x0 - 60.0, y), right = f.at(r.x1 + 60.0, y);
  return {!inBuilding(left.X(), left.Y()), !inBuilding(right.X(), right.Y())};
}
double cellsArea(const std::vector<PlanRect>& cells) {
  double a = 0;
  for (const PlanRect& c : cells) a += (c.x1 - c.x0) * (c.y1 - c.y0);
  return a;
}
}  // namespace

std::vector<std::vector<gp_Pnt>> canopyCounted(const Document& document, const Object& canopy, const PlanTest& inBuilding) {
  std::vector<std::vector<gp_Pnt>> out;
  const json c = json::parse(attributeOf(canopy, "canopy"), nullptr, false);
  if (!c.is_object() || !c.contains("face") || !c.contains("out")) return out;
  gp_Trsf world = document.worldTransform(canopy);
  gp_Pnt face(c.at("face")[0].get<double>(), c.at("face")[1].get<double>(), 0);
  face.Transform(world);
  gp_Vec n(c.at("out")[0].get<double>(), c.at("out")[1].get<double>(), 0);
  n.Transform(world);
  if (n.Magnitude() < 1e-9) return out;
  n.Normalize();
  const double behind = c.value("behind", 0.0);
  AreaFrame f{gp_Pnt(face.X() - n.X() * behind, face.Y() - n.Y() * behind, 0), n, gp_Vec(0, 0, 1).Crossed(n)};
  const auto r = canopyRect(document, canopy, f);
  if (!r) return out;
  const auto [leftFree, rightFree] = freeSides(f, *r, inBuilding);
  for (const PlanRect& cell : eavesCountedCells(*r, {}, leftFree, rightFree)) out.push_back(f.rect(cell));
  return out;
}

std::vector<PorchCount> porchCounts(const Document& document, const PlanTest& inBuilding) {
  std::vector<PorchCount> out;
  for (const PorchInfo& p : porchesIn(document)) {
    PorchCount c;
    c.id = p.id;
    c.name = p.name;
    c.type = p.spec.type;
    const AreaFrame f{gp_Pnt(p.face.X() - p.out.X() * p.behind, p.face.Y() - p.out.Y() * p.behind, 0), gp_Vec(p.out), gp_Vec(p.along)};
    const double half = p.spec.width / 2, reach = p.behind + p.spec.depth;
    const Object* canopy = p.canopy.empty() ? nullptr : document.find(p.canopy);
    const PlanRect whole{-half, 0.0, half, reach};
    const auto addRect = [&](std::vector<std::vector<gp_Pnt>>& to, const PlanRect& r) { to.push_back(f.rect(r)); };
    if (p.spec.type == "recessed") {
      const double b = p.spec.recessWidth > 0 ? p.spec.recessWidth : p.spec.width;
      const double a = p.spec.recessDepth > 0 ? p.spec.recessDepth : reach;
      const PlanRect inside{-b / 2, 0.0, b / 2, a};
      addRect(c.building, inside);
      c.buildingMm2 = a * b;
      c.buildingText = "寄り付き型：外壁等中心線で囲まれた部分に含む（" + std::string(kKanagawa) + " p48 図2-7）。奥行 a " + mm(a) +
                       "（壁芯から）× 間口 b " + mm(b) + " = " + m2(a * b) + "。";
      if (p.spec.enclosed) {
        c.floorMm2 = a * b;
        addRect(c.floorParts, inside);
        c.floorText = "床面積に入れる " + m2(c.floorMm2) + "：シャッター・扉・囲い等を常設して閉鎖的に区画（屋内的用途。" +
                      std::string(kKanagawa) + " p12 (2)、住指発第115号 1(2)）。";
      } else if (a > b + 0.5) {
        c.floorMm2 = (a - b) * b;
        addRect(c.floorParts, {-b / 2, 0.0, b / 2, a - b});
        c.floorText = "一部を床面積に入れる " + m2(c.floorMm2) + "：寄り付き型で奥行 a " + mm(a) + " が間口 b " + mm(b) +
                      " を超える部分 c × b = " + mm(a - b) + " × " + mm(b) + "（概ね a：b ＝ 1：1 を超える部分。" + std::string(kKanagawa) +
                      " p12 (3) 図1-10）。";
        c.lookAt.push_back("寄り付き型の「概ね a：b ＝ 1：1」の取り方（奥行・間口をどこから測るか）を確認検査機関に確かめる。");
      } else {
        c.floorText = "床面積に入れない：寄り付き型で奥行 a " + mm(a) + " が間口 b " + mm(b) + " 以下（" + std::string(kKanagawa) +
                      " p12 (3) 図1-10。原則として床面積に算入しない：住指発第115号 1(2)）。";
      }
      if (canopy) c.canopy = canopy->id;  // within the walls' lines: its own count left out
    } else if (p.spec.type == "ground" || (!canopy && !p.spec.enclosed)) {
      c.floorText = std::string("数えない：") + kGroundText + "。配置図に描く。";
      c.buildingText = c.floorText;
      if (p.spec.type != "ground") c.floorText += "（ポーチの上に庇が無い）";
    } else {
      // ひさし型: the canopy's ends 1 m back, the posts' centre lines as walls (図2-8・2-9).
      if (canopy) {
        c.canopy = canopy->id;
        if (const auto r = canopyRect(document, *canopy, f)) {
          std::vector<std::pair<double, double>> lines;
          int posts = 0, walls = 0;
          for (const PorchPost& q : p.spec.posts) {
            lines.emplace_back(q.along, p.behind + q.out);
            (q.wall ? walls : posts) += 1;
          }
          const auto [leftFree, rightFree] = freeSides(f, *r, inBuilding);
          const auto cells = eavesCountedCells(*r, lines, leftFree, rightFree);
          for (const PlanRect& cell : cells) addRect(c.building, cell);
          c.buildingMm2 = cellsArea(cells);
          const std::string sizes = "庇 " + mm(r->x1 - r->x0) + " × 出 " + mm(r->y1) + "（壁芯から）";
          if (lines.empty()) {
            c.buildingText = sizes + "：庇の端から水平距離 1 m 後退した線の内側" +
                             (c.buildingMm2 > 0 ? " " + m2(c.buildingMm2) : std::string("は無い（入れない）")) +
                             "（令2条1項2号、" + kKanagawa + " p48 図2-8）。";
          } else {
            std::string what;
            if (posts) what += "柱 " + std::to_string(posts) + " 本";
            if (walls) what += std::string(what.empty() ? "" : "・") + "袖壁 " + std::to_string(walls) + " 枚";
            c.buildingText = sizes + "、" + what + "：柱（袖壁）を外壁に代わる柱とし、その中心線で囲まれた部分と、庇の端から 1 m 後退した線" +
                             "（柱の外の出が 1 m 未満の辺は柱の中心線）の内側 " + m2(c.buildingMm2) + "（" + kKanagawa + " p49 図2-9）。";
          }
          if (!leftFree || !rightFree) c.buildingText += "庇の" + std::string(!leftFree && !rightFree ? "両側" : !leftFree ? "左" : "右") +
                                                         "は建物の壁に付くので、そこからは後退しない。";
        } else {
          c.buildingText = "庇の寸法を読めません（形を直接変えた庇）：建築面積は未評価。";
          c.lookAt.push_back("庇の寸法を読めない：庇を作り直す。");
        }
      }
      if (p.spec.enclosed) {
        c.floorMm2 = (2 * half) * reach;
        addRect(c.floorParts, whole);
        addRect(c.building, whole);
        c.buildingMm2 = std::max(c.buildingMm2, c.floorMm2);
        c.floorText = "床面積に入れる " + m2(c.floorMm2) + "：シャッター・扉・囲い等を常設して閉鎖的に区画（屋内的用途。" +
                      std::string(kKanagawa) + " p12 (2)、住指発第115号 1(2)）。";
        c.buildingText += "囲いの中（壁芯から " + mm(reach) + "）も入れる。";
        c.lookAt.push_back("囲い・扉を常設したポーチの建築面積の取り方（囲いの中心線まで）を確認検査機関に確かめる。");
      } else {
        c.floorText = "床面積に入れない：ポーチは原則として床面積に算入しない（住指発第115号 1(2)、" + std::string(kKanagawa) +
                      " p11〜12）。通常の出入りに必要な大きさを超える時などは、玄関・道路との位置関係・機能・用途を総合して判断（同 p12 (3)）。";
      }
    }
    for (const std::string& problem : p.problems) c.lookAt.push_back(problem);
    out.push_back(std::move(c));
  }
  return out;
}

// ---- The permit stages ----

namespace {
std::string porchSummary(const PorchInfo& p) {
  std::string s = typeLabel(p.spec.type) + "　" + mm(p.spec.width) + " × " + mm(p.spec.depth) + "　" +
                  porchLevelText(p.topZ, p.groundZ, "GL") + "（" + porchLevelText(p.topZ, p.floorLevel, "FL") + "）　" + p.spec.finish;
  if (p.spec.steps > 0) s += "\n段 " + std::to_string(p.spec.steps) + "（蹴上 " + mm(p.rise) + "・踏面 " + mm(p.spec.tread) + "）";
  else if (p.topZ - p.groundZ > 1.0) s += "\n段なし（GL から " + mm(p.topZ - p.groundZ) + " を 1 段で上がる）";
  int posts = 0, walls = 0;
  for (const PorchPost& q : p.spec.posts) (q.wall ? walls : posts) += 1;
  if (posts) s += "\n柱 " + std::to_string(posts) + " 本（" + mm(p.spec.postSize) + " 角）";
  if (walls) s += "\n袖壁 " + std::to_string(walls) + " 枚（厚さ " + mm(p.spec.wallThickness) + "）";
  if (p.spec.enclosed) s += "\n囲い・扉を常設";
  if (p.spec.type != "ground") s += p.canopy.empty() ? "\n庇なし" : "\n庇あり";
  return s;
}
std::string rowName(const PorchInfo& p) { return p.name; }
}  // namespace

std::vector<PermitCheck> porchSiteChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto all = porchesIn(document);
  if (all.empty()) {
    out.push_back({"ポーチ・外の段", "入力なし",
                   "玄関の扉を選んでプロパティの「ポーチを付ける...」、勝手口の扉なら「段を付ける...」で足します（AI：make_porch）。"
                   "配置図に輪郭と GL からの高さ、平面図に段と上がりが出ます。",
                   {}});
    return out;
  }
  for (const PorchInfo& p : all) {
    std::string details = porchSummary(p) + "\n配置図：輪郭（上面の投影）と高さ " + porchLevelText(p.topZ, p.groundZ, "GL") + " を描く。";
    if (p.spec.type == "ground" || p.canopy.empty()) details += std::string("\n") + kGroundText + "。";
    for (const std::string& problem : p.problems) details += "\n" + problem;
    out.push_back({rowName(p), p.problems.empty() ? "入力済み" : "要確認", details, {p.id}, !p.problems.empty()});
  }
  return out;
}

std::vector<PermitCheck> porchFloorChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const AreaTable::PorchArea& c : areaTable(document).porchAreas) {
    std::string details = c.floorText;
    if (!c.level.empty()) details += "\n" + c.level + " の床面積に足した（面積の表・床面積求積図）。";
    for (const std::string& l : c.lookAt) details += "\n見る事：" + l;
    const std::string state = c.floorText.rfind("数えない", 0) == 0 ? "数えない"
                              : c.floorMm2 <= 0.0                  ? "入れない"
                              : c.floorText.rfind("一部", 0) == 0   ? "一部入れる"
                                                                   : "入れる";
    out.push_back({c.name + " の床面積", state, details, {c.id}});
  }
  return out;
}

std::vector<PermitCheck> porchRoofChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const AreaTable::PorchArea& c : areaTable(document).porchAreas) {
    std::string details = c.buildingText;
    if (details.empty()) details = "庇も囲いも無い：建築面積に入れない。";
    const std::string state = c.buildingText.rfind("数えない", 0) == 0 ? "数えない" : c.buildingMm2 > 0.0 ? "入れる" : "入れない";
    details += "\n面積の表の建築面積はこの範囲を足した値（庇の分は重ねて数えない）。";
    out.push_back({c.name + " の建築面積", state, details, {c.id}});
  }
  return out;
}

std::vector<PermitCheck> porchElevationChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const PorchInfo& p : porchesIn(document)) {
    std::string details = "立面・断面に、ポーチの床（" + porchLevelText(p.topZ, p.groundZ, "GL") + "）と段がそのまま出ます。";
    if (!p.spec.posts.empty())
      details += "\n柱・袖壁も庇の下まで出ます。\n見る事：外壁の後退距離（法54条）のある敷地では、柱・袖壁の位置を後退線と照らす"
                 "（横浜市の取扱基準 5-6 は屋外階段・バルコニー等の外面を外壁の面とみなす。ポーチを名指しした項目は無い。"
                 "3 m 以下の緩和は令135条の22 第1号）。段階10「外壁の後退距離（法54条）」の行で、柱・袖壁の面から境界線までを測って照らしている。";
    if (p.spec.steps > 0 || p.topZ - p.groundZ > 1.0)
      details += "\n段の蹴上・踏面は描くための値で、法令の値と照らしていない（屋外の段が令23条の表の対象かは読んでいない）。";
    out.push_back({p.name + "（立面）", "参考", details, {p.id}});
  }
  return out;
}

std::string porchesJson(const Document& document) {
  json list = json::array();
  const auto counts = areaTable(document).porchAreas;
  for (const PorchInfo& p : porchesIn(document)) {
    json posts = json::array();
    for (const PorchPost& q : p.spec.posts) posts.push_back({{"along", q.along}, {"out", q.out}, {"wall", q.wall}});
    json one{{"id", p.id}, {"name", p.name}, {"type", p.spec.type}, {"type_label", typeLabel(p.spec.type)}, {"host", p.spec.host},
             {"opening", p.spec.opening}, {"width", p.spec.width}, {"depth", p.spec.depth}, {"shift", p.spec.shift},
             {"behind", p.behind}, {"top_z", p.topZ}, {"ground_z", p.groundZ}, {"gl_offset", p.topZ - p.groundZ}, {"fl_offset", p.topZ - p.floorLevel},
             {"steps", p.spec.steps}, {"rise", p.rise}, {"tread", p.spec.tread}, {"posts", posts}, {"post_size", p.spec.postSize},
             {"wall_thickness", p.spec.wallThickness}, {"enclosed", p.spec.enclosed},
             {"recess", {{"width", p.spec.recessWidth}, {"depth", p.spec.recessDepth}}}, {"canopy", p.canopy},
             {"finish", p.spec.finish}, {"problems", p.problems}};
    for (const AreaTable::PorchArea& c : counts)
      if (c.id == p.id) {
        one["floor_area"] = {{"counted_m2", c.floorMm2 / 1e6}, {"text", c.floorText}};
        one["building_area"] = {{"counted_m2", c.buildingMm2 / 1e6}, {"text", c.buildingText}};
        one["look_at"] = c.lookAt;
      }
    list.push_back(std::move(one));
  }
  return json{{"porches", list},
              {"text", list.empty() ? "ポーチ・外の段はありません（make_porch で足します）。"
                                    : "面積は面積の表（area_table）と段階 3・6 の行に入っています。根拠：" + std::string(kKanagawa) +
                                          "、住指発第115号 1(2)、令2条1項2号。"}}
      .dump();
}

// ---- The drawings ----

std::vector<draw::Item> porchItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                   std::vector<draw::View::BracingMark>& marks) {
  std::vector<draw::Item> out;
  const bool site = spec.kind == draw::ViewKind::SitePlan;
  const bool plan = spec.kind == draw::ViewKind::Plan && spec.framingPreset.empty() && spec.bracingFloor.empty() && !spec.insulation;
  if (!site && !plan) return out;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const double cutZ = spec.frame.Location().Z();
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  for (const PorchInfo& p : porchesIn(document)) {
    if (!document.isVisible(p.id)) continue;
    if (plan) {
      // The plan of the storey it is under: cut over its top, under the next storey's floor.
      double next = 1e300;
      for (const FloorLevel& l : document.settings().levels)
        if (!isGroundLevelName(l.name) && l.elevation > p.floorLevel + 1.0) next = std::min(next, l.elevation);
      if (cutZ <= p.topZ || cutZ >= next - 1.0) continue;
    }
    const Frame f{p.face, gp_Vec(p.out), gp_Vec(p.along)};
    const double half = p.spec.width / 2, depth = p.spec.depth;
    const int treads = std::max(0, p.spec.steps);
    const double reach = depth + treads * p.spec.tread;
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const gp_Pnt& q : f.rect(-half, 0, half, reach)) {
      const gp_Pnt2d a = uv(gp_Pnt(q.X(), q.Y(), p.topZ));
      u0 = std::min(u0, a.X());
      v0 = std::min(v0, a.Y());
      u1 = std::max(u1, a.X());
      v1 = std::max(v1, a.Y());
    }
    const bool ground = p.spec.type == "ground";
    const std::string gl = porchLevelText(p.topZ, p.groundZ, "GL");
    std::string words;
    if (site) words = (ground ? "段 " : "ポーチ ") + gl;
    else words = (ground ? "段（" : "ポーチ（") + p.spec.finish + "）" + gl + "（" + porchLevelText(p.topZ, p.floorLevel, "FL") + "）";
    for (std::size_t at; (at = words.find("−")) != std::string::npos;) words.replace(at, std::string("−").size(), "-");  // DXF / JWW
    const gp_Pnt mid = f.at(0, depth / 2);
    draw::View::BracingMark m{uv(gp_Pnt(mid.X(), mid.Y(), p.topZ)), words, 2.5};
    m.beside = true;
    m.lo = gp_Pnt2d(u0, v0);
    m.hi = gp_Pnt2d(u1, v1);
    marks.push_back(m);
    // The way up: from the front step's middle to the porch's floor, an arrow towards the door, 上 at its tail.
    if (plan && p.topZ - p.groundZ > 1.0) {
      const double tail = treads > 0 ? depth + (treads - 0.5) * p.spec.tread : depth + std::min(300.0, p.spec.tread / 2);
      const gp_Pnt a = f.at(0, tail), b = f.at(0, depth * 0.35);
      const gp_Pnt2d pa = uv(gp_Pnt(a.X(), a.Y(), p.topZ)), pb = uv(gp_Pnt(b.X(), b.Y(), p.topZ));
      draw::Item line;
      line.kind = draw::Item::Kind::Line;
      line.pen = draw::Pen::Visible;
      line.points = {pa, pb};
      out.push_back(line);
      const gp_Vec2d dir(pb, pa);
      if (dir.Magnitude() > 1.0) {
        const gp_Vec2d d = dir.Normalized() * (1.5 * sp);
        for (const double turn : {0.45, -0.45}) {
          draw::Item head;
          head.kind = draw::Item::Kind::Line;
          head.pen = draw::Pen::Visible;
          head.points = {pb, pb.Translated(d.Rotated(turn))};
          out.push_back(head);
        }
        // 上 just beyond the tail, outside the steps when there is no room on them
        const gp_Pnt2d at = pa.Translated(dir.Normalized() * (1.5 * sp));
        marks.push_back({at, "上", 2.5, true});
      }
    }
  }
  return out;
}
}  // namespace sbr::doc
