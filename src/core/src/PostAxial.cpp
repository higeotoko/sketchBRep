// Lane post2 (docs/lanes/structurecalc.md): the columns' axial force from the model (sbr/doc/PostCheck.h columnAxials).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <set>

#include <BRepAdaptor_Surface.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GeomAbs_SurfaceType.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "LoadShares.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/RoofTypes.h"
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/WindLoad.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
using construction::RoofFitLoop;

// 令第85条第1項の表 (一)(ろ) 「大ばり、柱又は基礎の構造計算をする場合」, a dwelling's rooms (e-Gov 325CO0000000338, the revision
// 20261124_508CO0000000355, read 2026-12-24). 第2項's reduction by the floors held is not taken (the larger force).
constexpr double kLiveColumn = 1300;

std::string attr(const Object& o, const Document& d, const char* key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1)
    if (const auto it = def->objects[0].attributes.find(key); it != def->objects[0].attributes.end()) return it->second;
  return {};
}
std::string num(double v, int decimals) {
  char text[64];
  const double k = std::pow(10.0, decimals);
  std::snprintf(text, sizeof text, "%.*f", decimals, std::round(v * k) / k + 0.0);  // never 「-0」
  return text;
}
void once(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
struct Box {
  double x0, y0, z0, x1, y1, z1;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
};
std::optional<Box> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(d, o);
  if (b.IsVoid()) return std::nullopt;
  Box out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
bool floorRole(const std::string& kind) { return kind == "rim_beam" || kind == "floor_beam" || kind == "beam" || kind == "girder"; }
bool inLoop(const RoofFitLoop& loop, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].y > y) != (loop[j].y > y) && x < (loop[j].x - loop[i].x) * (y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x) in = !in;
  return in;
}
using shares::topFaces;

struct Post {
  std::string id, kind;
  Box box;
  int onRun = -1, onPost = -1;
  double onAt = 0;
  std::vector<std::tuple<int, std::size_t>> from;  // (run, support)
  std::vector<int> posts;                          // the posts that stand on this one
  double selfN = 0;                                // a 小屋束's own weight (lane struct1)
  bool guessed = false;                            // nothing read under its foot: the nearest column
  std::vector<std::string> missing;
  std::vector<int> may;                            // lane structverify3: the runs with no two supports read that it may hold an end of
};
struct Support {
  double at = 0;
  int post = -1, run = -1;
  double onAt = 0;
  bool guessed = false;  // nothing read under it: the nearest column
  std::string on;        // the beam the beams' check says it rests on (its first piece), empty: a post, or not told
  bool onHip = false;    // `run` is a 隅木・谷木
};
struct Run {
  std::string kind, name, label;
  std::vector<std::string> pieces;
  bool alongX = true;
  double line = 0, a = 0, b = 0, top = 0, bottom = 0, width = 0;
  std::vector<Support> sup;
  std::vector<std::pair<double, AxialLoad>> loads;  // at a place along the axis
  std::vector<std::string> missing;
  // Lane structverify3: what the beams' check read under a beam it found no two supports for. All of that beam's load goes to the nearest column, and
  // these lose what they held of it: they are as open as that column is (they were within, with nothing of it).
  std::vector<Support> read;
  std::vector<int> may;  // the runs of that kind this one may hold an end of
  // Lane structfig1 (structverify2 2): a 隅木・谷木 is a beam too, on a slanting line: from (px, py) along (ux, uy), 0 = a at its lower end; its
  // middle's height there and at b.
  bool skew = false;
  double px = 0, py = 0, ux = 0, uy = 0, zLow = 0, zHigh = 0;
  std::pair<double, double> place(double at) const { return skew ? std::pair{px + ux * at, py + uy * at} : alongX ? std::pair{at, line} : std::pair{line, at}; }
  bool sloped = false;  // lane structverify3: a 登り梁 the beams' check has worked out: along X or Y, `top` and `bottom` are its box's; nothing is read as lying on it
  double zAt(double at) const { return zLow + (zHigh - zLow) * at / std::max(1.0, b); }
  double spanAt(double at) const {
    double most = 0;
    for (std::size_t i = 0; i + 1 < sup.size(); ++i) {
      if (at >= sup[i].at && at <= sup[i + 1].at) return sup[i + 1].at - sup[i].at;
      most = std::max(most, sup[i + 1].at - sup[i].at);
    }
    return most > 0 ? most : b - a;
  }
};

struct Tracer {
  const Document& d;
  ColumnAxials out;
  std::vector<Run> runs;
  std::vector<Post> posts;
  struct Wall {
    std::string type, id;
    Box box;
    bool alongX;
  };
  std::vector<Wall> walls;
  struct Level {  // a member under the columns' feet
    std::string id;
    Box box;
    bool alongX;
  };
  std::vector<Level> sills;
  struct Cover {
    double z;
    std::vector<std::vector<RoofFitLoop>> faces;
    bool insulated = false;
    bool holds(double x, double y) const {
      for (const auto& face : faces) {
        bool in = false;
        for (const auto& loop : face) in ^= inLoop(loop, x, y);
        if (in) return true;
      }
      return false;
    }
  };
  std::vector<Cover> boards, slabs;
  // Lane structfig1 (structverify2 3): what the person weighed for the earthquake and hangs on a wall (出窓・庇), and the ceilings with 断熱材.
  struct Hung {
    std::string id, kind, name;
    Box box;
  };
  std::vector<Hung> hung;
  struct Ceiling {
    std::string name;
    Box box;
    std::vector<std::vector<RoofFitLoop>> faces;
  };
  std::vector<Ceiling> insulatedCeilings;
  std::vector<AreaRow> areas = areaTable(d).rows;  // lane structload3
  struct Deck {  // structaudit2: a バルコニー's floor
    std::string name;
    Box box;
    RoofFitLoop outline;  // empty: its box
    double top = 0;
    bool holds(double x, double y) const { return x > box.x0 && x < box.x1 && y > box.y0 && y < box.y1 && (outline.empty() || inLoop(outline, x, y)); }
  };
  std::vector<Deck> decks;
  std::vector<construction::RoofFit> roofFits;  // the roofs that can be read
  // Lane structverify3: the 登り梁 of a roof's plane (roof id, plane), and those the beams' check could not work out, with why the columns wait.
  std::map<std::pair<std::string, int>, std::vector<shares::SlopedBar>> slopedOf;
  std::vector<std::pair<std::string, Box>> slopedOpen;
  std::vector<Box> slopedCeilings;
  double ground = 1e300;  // the lowest foot of a column
  // structaudit1: loads that are in the model but on no beam, so in no column's force: every column's N may be too small.
  std::vector<std::string> left;
  void leftOut(const std::string& note, const std::string& what) {
    once(out.notes, note);
    once(left, "どの柱にも入っていない荷重：" + what + "（gp_kn で入れます）");
  }

  explicit Tracer(const Document& document) : d(document) {}

  int nearestColumn(double x, double y, double z) const {  // one whose height reaches z, else any
    int best = -1;
    double bd = 1e300;
    for (const bool strict : {true, false}) {
      for (std::size_t i = 0; i < posts.size(); ++i) {
        const Post& p = posts[i];
        if (p.kind == "roof_post" || p.box.z0 >= z - 20 || (strict && p.box.z1 < z - 1500)) continue;
        const double dist = std::hypot(p.box.cx() - x, p.box.cy() - y);
        if (dist < bd - 1e-6) bd = dist, best = static_cast<int>(i);
      }
      if (best >= 0) return best;
    }
    return best;
  }
  int runUnder(double x, double y, double z, double* at) const {  // a run whose top is at z under this place
    for (std::size_t j = 0; j < runs.size(); ++j) {
      const Run& q = runs[j];
      if (q.skew || q.sloped || std::abs(q.top - z) > 80) continue;
      const double along = q.alongX ? x : y, across = q.alongX ? y : x;
      if (std::abs(across - q.line) > std::max(60.0, q.width / 2 + 40) || along < q.a - 60 || along > q.b + 60) continue;
      *at = along;
      return static_cast<int>(j);
    }
    return -1;
  }

  Deck deckOf(const Object& o, const Box& b) const {
    Deck k{o.name, b, {}, b.z0 + 150};
    const json made = json::parse(attr(o, d, "balcony"), nullptr, false);
    if (!made.is_object()) return k;
    if (made.contains("top") && made.at("top").is_number())
      if (const double z = made.at("top").get<double>(); z > b.z0 - 1 && z < b.z1 + 1) k.top = z;
    if (made.contains("outline") && made.at("outline").is_array() && made.at("outline").size() >= 4) {  // (an L round a corner)
      Box own{1e300, 1e300, b.z0, -1e300, -1e300, b.z1};
      for (const auto& q : made.at("outline")) {
        if (!q.is_array() || q.size() < 2 || !q[0].is_number() || !q[1].is_number()) return k;
        k.outline.push_back({q[0].get<double>(), q[1].get<double>()});
        own.x0 = std::min(own.x0, k.outline.back().x), own.x1 = std::max(own.x1, k.outline.back().x);
        own.y0 = std::min(own.y0, k.outline.back().y), own.y1 = std::max(own.y1, k.outline.back().y);
      }
      if (std::max({std::abs(own.x0 - b.x0), std::abs(own.x1 - b.x1), std::abs(own.y0 - b.y0), std::abs(own.y1 - b.y1)}) > 300) k.outline.clear();  // not where it stands now
    }
    return k;
  }
  bool roofOver(double x, double y, double z) const {
    return std::any_of(roofFits.begin(), roofFits.end(), [&](const construction::RoofFit& r) {
      const int plane = r.planeAt(x, y);
      return plane >= 0 && r.planes[static_cast<std::size_t>(plane)].z(x, y) > z;
    });
  }
  std::vector<double> floorLevels() const {
    std::vector<double> fl;
    for (const FloorLevel& l : d.settings().levels)
      if (isFloorLevelName(l.name)) fl.push_back(l.elevation);
    std::sort(fl.begin(), fl.end());
    fl.erase(std::unique(fl.begin(), fl.end(), [](double a, double b) { return std::abs(a - b) < 1.0; }), fl.end());
    return fl;
  }

  // A 隅木・谷木 by its shape: the way of its longest edge, and the middle of what lies along it.
  std::optional<Run> hipOf(const Object& o, const std::string& kind) const {
    std::vector<gp_Pnt> points;
    gp_Vec along;
    double longest = 0;
    for (TopExp_Explorer e(d.worldShape(o), TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge edge = TopoDS::Edge(e.Current());
      if (BRep_Tool::Degenerated(edge)) continue;
      TopoDS_Vertex v0, v1;
      TopExp::Vertices(edge, v0, v1);
      if (v0.IsNull() || v1.IsNull()) continue;
      const gp_Pnt p = BRep_Tool::Pnt(v0), q = BRep_Tool::Pnt(v1);
      points.push_back(p), points.push_back(q);
      if (const double n = p.Distance(q); n > longest) longest = n, along = gp_Vec(p, q);
    }
    if (longest < 100) return std::nullopt;
    if (along.Z() < 0) along.Reverse();
    const double flat = std::hypot(along.X(), along.Y());
    if (flat < 100) return std::nullopt;
    Run r;
    r.kind = kind, r.name = kind == "hip_rafter" ? "隅木" : "谷木", r.pieces = {o.id}, r.skew = true;
    r.ux = along.X() / flat, r.uy = along.Y() / flat;
    double t0 = 1e300, t1 = -1e300, w0 = 1e300, w1 = -1e300, m0 = 1e300, m1 = -1e300;
    const double rise = along.Z() / flat;
    r.top = -1e300, r.bottom = 1e300;
    for (const gp_Pnt& p : points) {
      const double t = p.X() * r.ux + p.Y() * r.uy, w = -p.X() * r.uy + p.Y() * r.ux, m = p.Z() - rise * t;
      t0 = std::min(t0, t), t1 = std::max(t1, t), w0 = std::min(w0, w), w1 = std::max(w1, w), m0 = std::min(m0, m), m1 = std::max(m1, m);
      r.top = std::max(r.top, p.Z()), r.bottom = std::min(r.bottom, p.Z());
    }
    const double middle = (w0 + w1) / 2;
    r.px = t0 * r.ux - middle * r.uy, r.py = t0 * r.uy + middle * r.ux;
    r.a = 0, r.b = t1 - t0, r.width = w1 - w0;
    r.zLow = (m0 + m1) / 2 + rise * t0, r.zHigh = (m0 + m1) / 2 + rise * t1;
    r.label = r.name + "（X " + num(r.px, 0) + "・Y " + num(r.py, 0) + " から X " + num(r.place(r.b).first, 0) + "・Y " + num(r.place(r.b).second, 0) + "）";
    return r;
  }

  void read() {
    std::map<std::string, Box> boxes;
    std::vector<Run> hips;
    std::vector<std::pair<std::string, Box>> skew;  // walls not along X or Y
    roofFits = construction::roofsToFit(d, gp_Trsf());
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, d, "kind");
      if (kind == "balcony") {
        if (const auto b = boxOf(d, o)) decks.push_back(deckOf(o, *b));
        continue;
      }
      if (kind == "hip_rafter" || kind == "valley_rafter") {
        if (!o.shape.IsNull())
          if (auto hip = hipOf(o, kind)) hips.push_back(std::move(*hip));
        continue;
      }
      if (kind == "baywindow" || kind == "canopy") {
        if (const auto b = boxOf(d, o)) hung.push_back({o.id, kind, o.name, *b});
        continue;
      }
      if (kind == "ceiling") {
        if (attr(o, d, "ceiling_shape") == "sloped")
          if (const auto b = boxOf(d, o)) slopedCeilings.push_back(*b);
        if (const auto b = boxOf(d, o); b && !Modeler::insulationText(o).empty()) {
          insulatedCeilings.push_back({o.name, *b, {}});
          topFaces(d.worldShape(o), insulatedCeilings.back().faces);
        }
        continue;
      }
      const bool post = kind == "column" || kind == "through_column" || kind == "roof_post";
      if (!post && kind != "wall" && kind != "sill" && kind != "floor_sheathing" && kind != "slab" && !floorRole(kind) && kind != "eave_beam" && kind != "roof_beam" &&
          kind != "purlin" && kind != "ridge" && kind != "sloped_beam")
        continue;
      auto b = boxOf(d, o);
      if (!b) continue;
      const bool alongX = b->x1 - b->x0 >= b->y1 - b->y0;
      if (post) {
        posts.push_back({o.id, kind, *b, -1, -1, 0, {}, {}});
        if (kind != "roof_post") ground = std::min(ground, b->z0);
      } else if (kind == "wall") {
        if (o.attributes.count("sill_skirt"))
          if (const auto foot = Modeler::wallFootZ(d, o)) b->z0 = std::max(b->z0, *foot);
        if (std::min(b->x1 - b->x0, b->y1 - b->y0) <= 400) walls.push_back({attr(o, d, "wall_type"), o.id, *b, alongX});
        else skew.emplace_back(o.name, *b);
      } else if (kind == "sill") sills.push_back({o.id, *b, alongX});
      else if (kind == "floor_sheathing") boards.push_back({b->z1, {{RoofFitLoop{{b->x0, b->y0}, {b->x1, b->y0}, {b->x1, b->y1}, {b->x0, b->y1}}}}});
      else if (kind == "slab") {
        Cover c{b->z1, {}, !Modeler::insulationText(o).empty()};
        topFaces(d.worldShape(o), c.faces);
        slabs.push_back(std::move(c));
      } else boxes[o.id] = *b;
    }
    for (const auto& [name, b] : skew) {
      const std::string note = "X・Y に平行でない壁「" + name + "」の重さは入れていません";
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const Post& p : posts) x0 = std::min(x0, p.box.x0), x1 = std::max(x1, p.box.x1), y0 = std::min(y0, p.box.y0), y1 = std::max(y1, p.box.y1);
      const bool ours = b.cx() > x0 - 500 && b.cx() < x1 + 500 && b.cy() > y0 - 500 && b.cy() < y1 + 500;  // the house's, not a garden's
      if (ours) leftOut(note, "X・Y に平行でない壁「" + name + "」の重さ");
      else once(out.notes, note);
    }
    // The runs and their supports: as the beams' check reads them (allBeamChecks), not read again here.
    const json report = json::parse(allBeamChecks(d), nullptr, false);
    for (const auto& row : report.value("beams", json::array())) {
      Run r;
      r.kind = row.value("kind", std::string());
      r.name = row.value("name", std::string());
      r.alongX = row.value("axis", std::string("x")) == "x";
      r.top = -1e300, r.bottom = 1e300;
      double lo = 1e300, hi = -1e300, line = 0;
      for (const auto& id : row.at("beams")) {
        r.pieces.push_back(id.get<std::string>());
        const auto it = boxes.find(r.pieces.back());
        if (it == boxes.end()) continue;
        const Box& b = it->second;
        r.top = std::max(r.top, b.z1), r.bottom = std::min(r.bottom, b.z0);
        lo = std::min(lo, r.alongX ? b.x0 : b.y0), hi = std::max(hi, r.alongX ? b.x1 : b.y1);
        line = r.alongX ? b.cy() : b.cx();
      }
      if (hi <= lo) continue;
      r.a = lo, r.b = hi, r.line = line;
      r.width = row.at("section").value("width_mm", 0.0);
      r.label = r.name + " " + num(r.width, 0) + "×" + num(row.at("section").value("depth_mm", 0.0), 0) + "（" + (r.alongX ? "Y " : "X ") + num(r.line, 0) + "、" +
                (r.alongX ? "X " : "Y ") + num(r.a, 0) + "〜" + num(r.b, 0) + "）";
      r.sloped = r.kind == "sloped_beam";
      if (r.sloped && !row.contains("carries_roof")) {
        slopedOpen.emplace_back(r.label, Box{r.alongX ? r.a : r.line - r.width / 2, r.alongX ? r.line - r.width / 2 : r.a, r.bottom, r.alongX ? r.b : r.line + r.width / 2, r.alongX ? r.line + r.width / 2 : r.b, r.top});
        continue;
      }
      for (const auto& s : row.at("spans")) {
        for (const char* end : {"from_mm", "to_mm"}) {
          const double at = s.value(end, 0.0);
          if (r.sup.empty() || at > r.sup.back().at + 1) r.sup.push_back({at});
        }
      }
      for (const auto& s : row.value("supports", json::array()))
        for (Support& mine : r.sup)
          if (s.at("on").is_string() && std::abs(mine.at - s.at("at_mm").get<double>()) <= 1) mine.on = s.at("on").get<std::string>(), mine.onAt = s.at("on_at_mm").get<double>();
      if (r.sup.empty())
        for (const auto& s : row.value("supports", json::array())) {
          r.read.push_back({s.at("at_mm").get<double>()});
          if (s.at("on").is_string()) r.read.back().on = s.at("on").get<std::string>();
        }
      if (r.sloped) slopedOf[{row.at("carries_roof").at("roof").get<std::string>(), row.at("carries_roof").at("plane").get<int>()}].push_back({static_cast<int>(runs.size()), r.alongX, r.line, r.a, r.b});
      runs.push_back(std::move(r));
    }
    for (auto& [key, list] : slopedOf) std::sort(list.begin(), list.end(), [](const auto& p, const auto& q) { return p.line < q.line; });
    for (Run& hip : hips) runs.push_back(std::move(hip));
  }

  // The 隅木・谷木 at this place, whose middle passes there.
  int hipAt(double x, double y, double z, double* at) const {
    for (std::size_t j = 0; j < runs.size(); ++j) {
      const Run& q = runs[j];
      if (!q.skew) continue;
      const double t = (x - q.px) * q.ux + (y - q.py) * q.uy, off = std::abs(-(x - q.px) * q.uy + (y - q.py) * q.ux);
      if (off > std::max(90.0, q.width / 2 + 62) || t < -150 || t > q.b + 150 || std::abs(q.zAt(t) - z) > 250) continue;
      *at = std::clamp(t, 0.0, q.b);
      return static_cast<int>(j);
    }
    return -1;
  }
  // What holds a 隅木・谷木: the 束・柱 under it, the 桁 at the corner, a 母屋・棟木 it crosses where a 束 stands; with those not two, the 棟木 or the
  // beam its end comes to, when that one stands by itself. One support only (a 方形's 隅木, that lean on each other at the top): all to its foot.
  void joinHip(std::size_t i) {
    Run& r = runs[i];
    struct At {
      Support s;
      int rank;
    };
    std::vector<At> all;
    for (std::size_t k = 0; k < posts.size(); ++k) {
      const Box& p = posts[k].box;
      const double t = (p.cx() - r.px) * r.ux + (p.cy() - r.py) * r.uy, off = std::abs(-(p.cx() - r.px) * r.uy + (p.cy() - r.py) * r.ux);
      if (off > 90 || t < -90 || t > r.b + 90 || p.z1 < r.zAt(t) - 300 || p.z1 > r.zAt(t) + 150 || p.z0 > r.zAt(t) - 200) continue;
      Support s{std::clamp(t, 0.0, r.b)};
      s.post = static_cast<int>(k);
      all.push_back({s, 0});
    }
    std::vector<Support> ends;
    for (std::size_t j = 0; j < runs.size(); ++j) {
      const Run& q = runs[j];
      const double step = q.alongX ? r.uy : r.ux;
      if (q.skew || q.sloped || std::abs(step) < 1e-3) continue;
      const double t = (q.line - (q.alongX ? r.py : r.px)) / step;
      if (t < -150 || t > r.b + 150) continue;
      const auto [x, y] = r.place(t);
      const double on = q.alongX ? x : y, gap = r.zAt(t) - q.top;
      if (on < q.a - 150 || on > q.b + 150) continue;
      Support s{std::clamp(t, 0.0, r.b)};
      s.run = static_cast<int>(j), s.onAt = std::clamp(on, q.a, q.b);
      if (q.kind == "eave_beam" && gap > -250 && gap < 450) all.push_back({s, 1});
      else if ((q.kind == "purlin" || q.kind == "ridge") && std::abs(gap) < 350 && std::any_of(posts.begin(), posts.end(), [&, px = x, py = y](const Post& p) {
                 return p.kind == "roof_post" && std::hypot(p.box.cx() - px, p.box.cy() - py) <= 150 && std::abs(p.box.z1 - q.bottom) <= 100;
               }))
        all.push_back({s, 2});
      else if (std::abs(gap) < 450 && (t < 300 || t > r.b - 300) && std::any_of(q.sup.begin(), q.sup.end(), [](const Support& u) { return !u.onHip && !u.guessed && (u.post >= 0 || u.run >= 0); }))
        ends.push_back(s);
    }
    std::stable_sort(all.begin(), all.end(), [](const At& a, const At& b) { return a.rank < b.rank; });
    r.sup.clear();
    const auto add = [&](const Support& s) {
      if (std::none_of(r.sup.begin(), r.sup.end(), [&](const Support& u) { return std::abs(u.at - s.at) <= 200; })) r.sup.push_back(s);
    };
    for (const At& a : all) add(a.s);
    for (const Support& s : ends)
      if (r.sup.size() < 2) add(s);
    std::sort(r.sup.begin(), r.sup.end(), [](const Support& a, const Support& b) { return a.at < b.at; });
    if (!r.sup.empty()) return;
    Support s{r.b / 2};
    s.guessed = true, s.post = nearestColumn(r.place(s.at).first, r.place(s.at).second, r.bottom);
    if (s.post >= 0) once(out.notes, "支えの下の柱が読めない所は、いちばん近い柱に渡しました（要確認）：" + r.label + " の全部");
    r.sup.push_back(s);
  }

  // What is under each support and each post's foot.
  void join() {
    for (std::size_t i = 0; i < runs.size(); ++i) {
      Run& r = runs[i];
      if (r.skew) continue;
      if (r.sup.empty()) {  // not two supports: what the beams' check could not read
        r.sup.push_back({(r.a + r.b) / 2});
        for (std::size_t j = 0; j < runs.size(); ++j)
          if (j != i && std::any_of(r.read.begin(), r.read.end(), [&](const Support& s) { return !s.on.empty() && std::find(runs[j].pieces.begin(), runs[j].pieces.end(), s.on) != runs[j].pieces.end(); }))
            runs[j].may.push_back(static_cast<int>(i));
        for (Post& p : posts) {  // every column with its head at it, read as a support or not (a head too low for it is told there)
          const double off = std::abs((r.alongX ? p.box.cy() : p.box.cx()) - r.line), at = r.alongX ? p.box.cx() : p.box.cy();
          if (off <= std::max(60.0, r.width / 2 + 40) && at >= r.a - 62 && at <= r.b + 62 && p.box.z0 < r.bottom - 20 && p.box.z1 >= r.bottom - 300) p.may.push_back(static_cast<int>(i));
        }
      }
      for (Support& s : r.sup) {
        const double x = r.alongX ? s.at : r.line, y = r.alongX ? r.line : s.at;
        double best = 1e300;
        for (std::size_t k = 0; k < posts.size() && !(r.sloped && !s.on.empty()); ++k) {  // (a 登り梁's box says nothing of its foot there: what the beams' check read)
          const Box& p = posts[k].box;
          if (std::abs((r.alongX ? p.cy() : p.cx()) - r.line) > std::max(60.0, r.width / 2 + 40)) continue;
          const double off = std::abs((r.alongX ? p.cx() : p.cy()) - s.at);
          if (off > 62 || p.z0 >= r.bottom - 20 || p.z1 < r.bottom - 60 || off >= best) continue;
          best = off, s.post = static_cast<int>(k);
        }
        if (s.post >= 0) continue;
        // Lane structverify1: the beam the beams' check has it on. Then a beam across, and only then the next piece of its own line: the
        // pieces between two long beams end at each other too, and the first one found made them hold each other up, their load lost to
        // the long beams (whether it did hung on the order of the runs: the same house turned by 90° had other loads on its columns).
        for (std::size_t j = 0; j < runs.size() && s.run < 0 && !s.on.empty(); ++j)
          if (j != i && std::find(runs[j].pieces.begin(), runs[j].pieces.end(), s.on) != runs[j].pieces.end()) s.run = static_cast<int>(j);
        if (s.run < 0 && r.sup.size() > 1 && (r.kind == "purlin" || r.kind == "ridge"))
          if (const int hip = hipAt(x, y, (r.top + r.bottom) / 2, &s.onAt); hip >= 0) s.run = hip, s.onHip = true;
        for (const bool acrossIt : {true, false}) {
          for (std::size_t j = 0; j < runs.size() && s.run < 0; ++j) {
            const Run& q = runs[j];
            if (j == i || q.skew || q.sloped || (q.alongX != r.alongX) != acrossIt) continue;
            if (acrossIt) {
              if (r.line < q.a - 60 || r.line > q.b + 60 || std::abs(q.line - s.at) > 62) continue;
              if (std::abs(q.top - r.bottom) > 80 && std::abs(q.top - r.top) > 80) continue;
              s.run = static_cast<int>(j), s.onAt = r.line;
            } else if (std::abs(q.line - r.line) <= 20 && std::abs(q.top - r.top) <= 30 && (std::abs(q.a - s.at) <= 62 || std::abs(q.b - s.at) <= 62)) {
              s.run = static_cast<int>(j), s.onAt = std::clamp(s.at, q.a, q.b);  // the next piece of the same line (a 継手)
            }
          }
        }
        if (s.run >= 0) continue;
        s.guessed = true;
        s.post = nearestColumn(x, y, r.bottom);
        if (s.post >= 0)
          once(out.notes, "支えの下の柱が読めない所は、いちばん近い柱に渡しました（要確認）：" + r.label + (r.sup.size() == 1 ? " の全部" : " の " + num(s.at, 0) + " の端（隅木・谷木に付く端など）"));
      }
    }
    // A 棟木 on its own 束 holds the 隅木's heads, not they it; with none it hangs on them.
    for (Run& r : runs)
      if (r.kind == "ridge" && std::any_of(r.sup.begin(), r.sup.end(), [](const Support& s) { return !s.onHip && !s.guessed; }))
        r.sup.erase(std::remove_if(r.sup.begin(), r.sup.end(), [](const Support& s) { return s.onHip; }), r.sup.end());
    for (std::size_t i = 0; i < runs.size(); ++i)
      if (runs[i].skew) joinHip(i);
    for (std::size_t k = 0; k < posts.size(); ++k) {
      Post& p = posts[k];
      const double x = p.box.cx(), y = p.box.cy();
      p.onRun = runUnder(x, y, p.box.z0, &p.onAt);
      if (p.onRun >= 0) continue;
      if (sillUnder(p.box) || (p.kind != "roof_post" && p.box.z0 < ground + 1200)) continue;  // to the ground
      for (std::size_t j = 0; j < posts.size() && p.onPost < 0; ++j)  // straight on the post below
        if (j != k && std::abs(posts[j].box.z1 - p.box.z0) <= 80 && std::hypot(posts[j].box.cx() - x, posts[j].box.cy() - y) <= 60) p.onPost = static_cast<int>(j);
      if (p.onPost < 0) {
        p.onPost = nearestColumn(x, y, p.box.z0), p.guessed = true;
        if (p.onPost >= 0) once(out.notes, "足の下の梁が読めない柱・束は、いちばん近い下の柱に渡しました（要確認）：X " + num(x, 0) + "・Y " + num(y, 0));
      }
    }
    loops();
    for (std::size_t i = 0; i < runs.size(); ++i)
      for (std::size_t s = 0; s < runs[i].sup.size(); ++s)
        if (runs[i].sup[s].post >= 0) posts[static_cast<std::size_t>(runs[i].sup[s].post)].from.emplace_back(static_cast<int>(i), s);
    for (std::size_t k = 0; k < posts.size(); ++k)
      if (posts[k].onPost >= 0) posts[static_cast<std::size_t>(posts[k].onPost)].posts.push_back(static_cast<int>(k));
  }
  // Members read as holding each other up (two 母屋 that meet at a 隅木): the way round is cut where it closes, that end to
  // the nearest column below, so that nothing is lost.
  void loops() {
    std::vector<int> run(runs.size(), 0), post(posts.size(), 0);  // 0 not yet, 1 on the way, 2 done
    std::function<void(int)> ofRun, ofPost;
    ofPost = [&](int k) {
      if (post[static_cast<std::size_t>(k)]) return;
      post[static_cast<std::size_t>(k)] = 1;
      Post& p = posts[static_cast<std::size_t>(k)];
      if (p.onRun >= 0 && run[static_cast<std::size_t>(p.onRun)] == 1) {
        p.onRun = -1, p.onPost = nearestColumn(p.box.cx(), p.box.cy(), p.box.z0), p.guessed = true;
        once(out.notes, "互いに支え合う形に読める所は、いちばん近い下の柱に渡しました（要確認）：X " + num(p.box.cx(), 0) + "・Y " + num(p.box.cy(), 0) + " の束・柱");
      }
      if (p.onRun >= 0) ofRun(p.onRun);
      if (p.onPost >= 0) ofPost(p.onPost);
      post[static_cast<std::size_t>(k)] = 2;
    };
    ofRun = [&](int i) {
      if (run[static_cast<std::size_t>(i)]) return;
      run[static_cast<std::size_t>(i)] = 1;
      Run& r = runs[static_cast<std::size_t>(i)];
      for (Support& s : r.sup) {
        if (s.run >= 0 && run[static_cast<std::size_t>(s.run)] == 1) {
          s.run = -1, s.guessed = true, s.onHip = false;
          s.post = nearestColumn(r.place(s.at).first, r.place(s.at).second, r.bottom);
          once(out.notes, "互いに支え合う形に読める所は、いちばん近い下の柱に渡しました（要確認）：" + r.label + " の " + num(s.at, 0) + " の端");
        }
        if (s.run >= 0) ofRun(s.run);
        if (s.post >= 0) ofPost(s.post);
      }
      run[static_cast<std::size_t>(i)] = 2;
    };
    for (std::size_t i = 0; i < runs.size(); ++i) ofRun(static_cast<int>(i));
    for (std::size_t k = 0; k < posts.size(); ++k) ofPost(static_cast<int>(k));
  }
  const Level* sillUnder(const Box& b) const {
    for (const Level& s : sills) {
      if (std::abs(s.box.z1 - b.z0) > 80) continue;
      if (b.cx() > s.box.x0 - 10 && b.cx() < s.box.x1 + 10 && b.cy() > s.box.y0 - 10 && b.cy() < s.box.y1 + 10) return &s;
    }
    return nullptr;
  }

  void put(int run, double at, const AxialLoad& load) {
    Run& r = runs[static_cast<std::size_t>(run)];
    r.loads.emplace_back(r.sloped ? at : std::clamp(at, r.a, r.b), load);  // (an eaves past a 登り梁's end: the lever from where it is)
    out.applied += load;
  }

  // The roofs: surface × (roofing + もや), and the snow on the horizontal projection, down the rafters to the members above and below by the lever
  // rule (shares::roofParts, the beams' check's too); the top ceiling to the nearest 桁・小屋梁.
  void roofs() {
    const LoadValue ceiling = loadValueFor(d, "ceiling"), chosen = loadValueFor(d, "purlin");
    const RoofWind wind = roofWind(d);
    const std::vector<double> inner = windCpi(windLoadInputsOf(d).openness);
    const double pressCpi = *std::min_element(inner.begin(), inner.end());
    const auto roofs = construction::roofsToFit(d, gp_Trsf());
    out.roofRead = !roofs.empty();
    out.liftKnown = wind.known && !roofs.empty(), out.liftWhy = roofs.empty() ? "モデルに屋根がありません（屋根を描くか、柱の軸力の行に「屋根の風の吹上げ」kN を出典つきで入れます）" : wind.why;
    for (const auto& roof : roofs) {
      const Object* o = d.find(roof.id);
      const std::string key = "roof:" + (o ? attr(*o, d, "roof_type") : std::string());
      const LoadValue roofing = loadValueFor(d, key);
      const auto [purlins, widest] = roofPurlinSupports(d, roof);
      const LoadRow* row = purlins == 0 ? nullptr : loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : widest <= 4000 + 1 ? "purlin_4m" : "");
      const bool own = chosen.known && chosen.from == "given", purlinUnknown = !own && purlins > 0 && !row;
      const std::string timbersMissing = !own && purlins == 0 ? roofTimberOf(d, roof.id).missing(roof.name) : std::string();  // lane wronganswer1 (with a unit weight: frameWeights)
      const Insulation wool = o ? insulationOf(*o, "insulation_roof", "屋根「" + roof.name + "」") : Insulation{};
      const double unit = roofing.value + (own ? chosen.value : row ? row->value : 0) + wool.nPerM2;
      std::vector<int> ceilers;
      std::vector<shares::RoofBar> carriers;
      bool carried = false;
      for (std::size_t i = 0; i < runs.size(); ++i) {
        const Run& r = runs[i];
        if (r.skew) {
          const auto [x, y] = r.place(r.b / 2);
          const int plane = roof.planeAt(x, y);
          const double off = plane < 0 ? 1e300 : r.zAt(r.b / 2) - roof.planes[static_cast<std::size_t>(plane)].z(x, y);
          if (off < 250 && off > -600) carriers.push_back({static_cast<int>(i), r.px, r.py, r.ux, r.uy, r.b, true, false});
          continue;
        }
        if (const int role = shares::roofRole(roof, r.kind, r.alongX, r.line, r.a, r.b, r.top); role > 0)
          carriers.push_back(shares::levelBar(static_cast<int>(i), r.alongX, r.line, r.a, r.b, role == 2)), carried = carried || role == 1;
        const auto under = [&](double k) {
          const double at = r.a + k * (r.b - r.a), x = r.alongX ? at : r.line, y = r.alongX ? r.line : at;
          const int plane = roof.planeAt(x, y);
          return plane >= 0 && r.top <= roof.planes[static_cast<std::size_t>(plane)].z(x, y) + 250;
        };
        const bool onRoof = under(0.5) || under(0.25) || under(0.75);
        if (!onRoof) continue;
        if ((r.kind == "roof_beam" || r.kind == "eave_beam") && r.top >= roof.bearing - 700 && r.top <= roof.bearing + 150) ceilers.push_back(static_cast<int>(i));
      }
      if (!carried) carriers.clear();
      // Lane structverify3: a 登り梁 of this roof that is not worked out: which of its members takes how much is not known.
      for (const auto& [label, b] : slopedOpen)
        if (roof.planeAt(b.cx(), b.cy()) >= 0)
          for (const auto& c : carriers)
            once(runs[static_cast<std::size_t>(c.index)].missing, "屋根「" + roof.name + "」の登り梁（" + label + "）の反力は計算していないので、それを受ける柱の軸力が出せません（柱の gp_kn などを入れるか、登り梁の支えを直します）");
      if (carriers.empty())
        leftOut("屋根「" + roof.name + "」を受ける母屋・棟木・桁が見つからないので、その重さと積雪はどの柱にも入っていません（柱の軸力が小さく出ます）", "屋根「" + roof.name + "」の重さと積雪");
      if (ceilers.empty()) leftOut("屋根「" + roof.name + "」の下の天井を受ける桁・小屋梁が見つからないので、その天井の重さはどの柱にも入っていません", "屋根「" + roof.name + "」の下の天井の重さ");
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const auto& plane : roof.planes)
        for (const auto& face : plane.faces)
          for (const auto& loop : face)
            for (const auto& p : loop) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
      const auto nearest = [&](const std::vector<int>& list, double x, double y) {
        int best = -1;
        double bd = 1e300;
        for (const int i : list) {
          const Run& r = runs[static_cast<std::size_t>(i)];
          const double along = r.alongX ? x : y, across = r.alongX ? y : x;
          const double dist = std::hypot(along < r.a ? r.a - along : along > r.b ? along - r.b : 0.0, across - r.line);
          if (dist < bd) bd = dist, best = i;
        }
        return best;
      };
      const double cell = 100;
      const double dx = (x1 - x0) / std::max(1.0, std::ceil((x1 - x0) / 100)), dy = (y1 - y0) / std::max(1.0, std::ceil((y1 - y0) / 100));  // no cell past the edges
      for (double x = x0 + dx / 2; x < x1; x += dx)
        for (double y = y0 + dy / 2; y < y1; y += dy) {
          const int plane = roof.planeAt(x, y);
          if (plane < 0) continue;
          const double slope = roof.planes[static_cast<std::size_t>(plane)].slope(), m2 = dx * dy / 1e6;
          const auto own = slopedOf.find({roof.id, plane});
          // (slopedParts' `at` is along X or Y, put's too; roofParts' from the bar's start)
          auto parts = own != slopedOf.end() ? shares::slopedParts(own->second, x, y) : shares::roofParts(roof, carriers, x, y);
          if (own != slopedOf.end())
            for (auto& part : parts) part.at -= runs[static_cast<std::size_t>(part.index)].a;
          const bool boarded = own != slopedOf.end() && std::any_of(slopedCeilings.begin(), slopedCeilings.end(), [&](const Box& b) { return x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1; });
          if (!parts.empty()) {
            for (const auto& part : parts) {
              Run& r = runs[static_cast<std::size_t>(part.index)];
              once(r.missing, wool.lacks);
              if (roofing.known) once(r.missing, timbersMissing);
              if (!roofing.known) once(r.missing, "屋根「" + roof.name + "」の重さ：" + loadPartLabel(key) + " に当たる令第84条の行が決まっていません");
              if (purlinUnknown) once(r.missing, "屋根「" + roof.name + "」のもや：支点間の距離が " + num(widest, 0) + " mm で、令第84条の表（4 m 以下まで）に行がありません");
            }
            AxialLoad load{roofing.known && !purlinUnknown ? m2 * std::sqrt(1 + slope * slope) * unit : 0, 0, m2};
            {  // lane structfig1: the wind that presses the roof down (表三's 正の係数, less the least Cpi over the rooms); q comes later, the slope is enough
              const auto& p = roof.planes[static_cast<std::size_t>(plane)];
              const double theta = std::atan(slope) * 180 / std::acos(-1.0), fallX = slope > 1e-6 ? -p.a / slope : 0, fallY = slope > 1e-6 ? -p.b / slope : 0;
              for (std::size_t way = 0; way < 4; ++way)
                load.pressM2[way] = windRoofPress(theta, (way % 2 ? -1 : 1) * (way < 2 ? fallX : fallY), inLoop(roof.outline, x, y) ? pressCpi : 0.0) * m2;
            }
            // Lane structaudit3: the wind's lift goes the way of the weight. The pressure is square to the roof; its vertical part on the slope is
            // the pressure on the plan.
            if (wind.known) {
              const auto& p = roof.planes[static_cast<std::size_t>(plane)];
              const double theta = std::atan(slope) * 180 / std::acos(-1.0), fallX = slope > 1e-6 ? -p.a / slope : 0, fallY = slope > 1e-6 ? -p.b / slope : 0;
              const bool over = !inLoop(roof.outline, x, y);
              for (std::size_t way = 0; way < 4; ++way) {
                const bool alongX = way < 2;
                const double sign = way % 2 ? -1 : 1, end = sign > 0 ? (alongX ? x - x0 : y - y0) : (alongX ? x1 - x : y1 - y);
                double cf = windRoofLift(theta, sign * (alongX ? fallX : fallY), end / 1000, wind.endM[alongX ? 0 : 1]);
                if (over)  // an overhang to windward: down the wind from it stands the wall
                  for (double t = cell; t <= 2000; t += cell)
                    if (inLoop(roof.outline, x + (alongX ? sign * t : 0), y + (alongX ? 0 : sign * t))) {
                      cf += wind.soffit;
                      break;
                    }
                if (!over) cf = std::max(0.0, cf + wind.cpi);  // lane structfig1: Cf = Cpe - Cpi; a press is not taken off a lift
                load.liftM2[way] = cf * m2, out.liftX[way] += cf * m2 * x / 1000, out.liftY[way] += cf * m2 * y / 1000;
              }
            }
            if (boarded && inLoop(roof.outline, x, y)) {  // boards along the roof hang on the 登り梁, not on the 桁
              load.g += m2 * std::sqrt(1 + slope * slope) * ceiling.value;
              if (!ceiling.known)
                for (const auto& part : parts) once(runs[static_cast<std::size_t>(part.index)].missing, "天井の重さ：天井に当たる令第84条の行が決まっていません");
            }
            load.roofG = load.g;
            for (const auto& part : parts) put(part.index, runs[static_cast<std::size_t>(part.index)].a + part.at, load * part.share);
          }
          if (inLoop(roof.outline, x, y) && !boarded)
            if (const int c = nearest(ceilers, x, y); c >= 0) {
              Run& r = runs[static_cast<std::size_t>(c)];
              if (!ceiling.known) once(r.missing, "天井の重さ：天井に当たる令第84条の行が決まっていません");
              else {
                AxialLoad under{m2 * ceiling.value, 0, 0};
                under.roofG = under.g;
                put(c, r.alongX ? x : y, under);
              }
            }
        }
    }
    bool anyRoof = false;
    for (const auto& o : d.objects())
      if (attr(o, d, "kind") == "roof") {
        anyRoof = true;
        bool read = false;
        for (const auto& roof : construction::roofsToFit(d, gp_Trsf())) read = read || roof.id == o.id;
        if (!read) leftOut("屋根「" + o.name + "」は形が手で変えられていて読めないので、その重さと積雪は入っていません", "屋根「" + o.name + "」の重さと積雪");
      }
    if (!anyRoof) leftOut("屋根がモデルに無いので、その重さと積雪は入っていません", "屋根（モデルに屋根がありません）の重さと積雪");
  }

  // The roof's frame (lane struct1): the weight the person gave for the earthquake, on the beams themselves; a 登り梁, which is no beam read here, on the nearest 母屋・棟木・桁・小屋梁.
  void frameWeights() {
    const auto unit = roofFrameUnitWeight(d);
    // Lane structverify3: with no weight given, what these timbers stand on is open, as the beams' and the earthquake's checks have it (the columns left
    // it out with a word in the assumptions, and were within).
    const std::string noUnit = "小屋組の横架材（桁・小屋梁・登り梁・小屋束・隅木・谷木）の重さ：「建物の重さと地震力」に値（N/㎥）と出典が入っていません";
    std::map<std::string, int> runOf;
    for (std::size_t i = 0; i < runs.size(); ++i)
      for (const auto& id : runs[i].pieces) runOf[id] = static_cast<int>(i);
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, d, "kind");
      if (!roofFrameKind(kind)) continue;
      const auto b = boxOf(d, o);
      if (!b) continue;
      if (const auto it = runOf.find(o.id); !unit && it != runOf.end()) {
        once(runs[static_cast<std::size_t>(it->second)].missing, noUnit);
        continue;
      }
      const double n = unit ? geom::volume(d.worldShape(o)) / 1e9 * *unit : 0;
      if (kind == "roof_post" && !unit) {
        for (Post& p : posts)
          if (p.id == o.id) p.missing.push_back(noUnit);
        continue;
      }
      if (kind == "roof_post") {
        for (Post& p : posts)
          if (p.id == o.id) p.selfN = n, out.applied.g += n;
        continue;
      }
      if (const auto it = runOf.find(o.id); it != runOf.end() && runs[static_cast<std::size_t>(it->second)].skew) {
        const double length = runs[static_cast<std::size_t>(it->second)].b;
        const int parts = std::max(1, static_cast<int>(std::ceil(length / 100)));
        for (int k = 0; k < parts; ++k) put(it->second, (k + 0.5) * length / parts, {n / parts, 0, 0});
        continue;
      }
      if (const auto it = runOf.find(o.id); it != runOf.end()) {
        const bool alongX = runs[static_cast<std::size_t>(it->second)].alongX;
        const double from = alongX ? b->x0 : b->y0, to = alongX ? b->x1 : b->y1;
        const int parts = std::max(1, static_cast<int>(std::ceil((to - from) / 100)));
        for (int k = 0; k < parts; ++k) put(it->second, from + (k + 0.5) * (to - from) / parts, {n / parts, 0, 0});
        continue;
      }
      int best = -1;
      double least = 1e300;
      for (std::size_t i = 0; i < runs.size(); ++i) {
        const Run& r = runs[i];
        if (r.kind != "purlin" && r.kind != "ridge" && r.kind != "eave_beam" && r.kind != "roof_beam") continue;
        const double along = r.alongX ? b->cx() : b->cy(), across = r.alongX ? b->cy() : b->cx();
        const double off = std::hypot(across - r.line, std::max({0.0, r.a - along, along - r.b})) + std::max(0.0, b->z0 - r.top - 300) + std::max(0.0, r.bottom - b->z1 - 300);
        if (off < least) least = off, best = static_cast<int>(i);
      }
      if (best < 0) {
        leftOut("登り梁を受ける梁が見つからないので、その重さは入っていません", "登り梁の重さ");  // lane structmerge1: on no beam, so in no column
        continue;
      }
      if (!unit) {
        once(runs[static_cast<std::size_t>(best)].missing, noUnit);
        continue;
      }
      put(best, runs[static_cast<std::size_t>(best)].alongX ? b->cx() : b->cy(), {n, 0, 0});
      once(out.notes, "登り梁の重さは、いちばん近い母屋・棟木・桁・小屋梁の 1 か所に載せました（要確認）");
    }
  }

  // Each wall's weight by its height: every part of it to the nearest of the beams on its line (half way between two), the
  // part nearest to its foot on the 土台 straight down.
  void wallWeights() {
    const double frame = loadTableRow("wall_frame")->value;
    for (const Wall& w : walls) {
      const LoadValue outer = loadValueFor(d, "wall_out:" + w.type), inner = loadValueFor(d, "wall_in:" + w.type);
      const Object* object = d.find(w.id);
      const Insulation wool = object ? insulationOf(*object, "insulation_wall", "壁「" + object->name + "」") : Insulation{};
      const double unit = frame + outer.value + inner.value + wool.nPerM2;
      const double from = w.alongX ? w.box.x0 : w.box.y0, to = w.alongX ? w.box.x1 : w.box.y1, line = w.alongX ? w.box.cy() : w.box.cx();
      auto face = object ? wallFace(d, *object) : std::nullopt;  // lane structload1: a head that slopes, by what is there at each place
      std::vector<std::array<double, 4>> gaps;  // its windows and doors: along X or Y, and the heights
      if (face && (std::abs(face->ux) > std::abs(face->uy)) == w.alongX)
        for (const WallGap& g : wallGaps(d, *object, *face)) {
          const double p = w.alongX ? face->px + face->ux * g.t0 : face->py + face->uy * g.t0, q = w.alongX ? face->px + face->ux * g.t1 : face->py + face->uy * g.t1;
          gaps.push_back({std::min(p, q), std::max(p, q), g.z0, g.z1});
        }
      if (face && (face->head.empty() || (std::abs(face->ux) > std::abs(face->uy)) != w.alongX)) face.reset();
      std::vector<int> on;
      std::vector<double> cuts{from, to};
      for (std::size_t i = 0; i < runs.size(); ++i) {
        const Run& r = runs[i];
        if (r.alongX != w.alongX || std::abs(r.line - line) > 100 || r.top < w.box.z0 - 300 || r.bottom > w.box.z1 + 300 || !(floorRole(r.kind) || r.kind == "eave_beam" || r.kind == "roof_beam"))
          continue;
        on.push_back(static_cast<int>(i));
        for (const double at : {r.a, r.b}) cuts.push_back(at);
        for (const Support& s : r.sup) cuts.push_back(s.at);
      }
      std::sort(cuts.begin(), cuts.end());
      for (std::size_t c = 0; c + 1 < cuts.size(); ++c) {
        const double a = std::max(from, cuts[c]), b = std::min(to, cuts[c + 1]);
        if (b - a < 0.5) continue;
        const double mid = (a + b) / 2;
        std::vector<std::pair<double, int>> at;  // the heights that take it, -1: the 土台
        for (const int i : on)
          if (const Run& r = runs[static_cast<std::size_t>(i)]; mid >= r.a - 60 && mid <= r.b + 60) at.emplace_back(std::clamp(r.top, w.box.z0, w.box.z1), i);
        // Lane structfig1 (structverify2 5): at a corner the wall goes on to its outer face, past the end of a beam that butts the other one: that part is on
        // this beam's end too (it went straight to the 土台, or up to the 桁), unless another beam of about its height is there.
        for (const int i : on) {
          const Run& r = runs[static_cast<std::size_t>(i)];
          if ((mid >= r.a - 60 && mid <= r.b + 60) || !((mid < r.a && r.a - from < 300) || (mid > r.b && to - r.b < 300))) continue;
          const double top = std::clamp(r.top, w.box.z0, w.box.z1);
          if (std::none_of(at.begin(), at.end(), [&](const auto& other) { return std::abs(other.first - top) < 300; })) at.emplace_back(top, i);
        }
        std::sort(at.begin(), at.end());
        const bool grounded = w.box.z0 < ground + 600;
        if (grounded) at.insert(at.begin(), {w.box.z0, -1});
        else if (at.empty()) {  // an upper wall on no beam's line: to the floor's nearest beam along it, else the nearest column
          int best = -1;
          double bd = 1000;
          for (std::size_t i = 0; i < runs.size(); ++i) {
            const Run& r = runs[i];
            if (!floorRole(r.kind) || std::abs(r.top - w.box.z0) > 300 || r.alongX != w.alongX || mid < r.a - 60 || mid > r.b + 60 || std::abs(r.line - line) >= bd) continue;
            bd = std::abs(r.line - line), best = static_cast<int>(i);
          }
          if (best < 0) {
            leftOut("真下と近く（1,000 mm）に梁が無い上の階の壁があり、その重さはどの柱にも入っていません（要確認）", "真下と近くに梁が無い上の階の壁の重さ");
            continue;
          }
          at.emplace_back(w.box.z0, best);
        }
        for (std::size_t k = 0; k < at.size(); ++k) {
          const double lo = k == 0 ? w.box.z0 : (at[k - 1].first + at[k].first) / 2, hi = k + 1 == at.size() ? w.box.z1 : (at[k].first + at[k + 1].first) / 2;
          if (hi - lo < 0.5) continue;
          std::vector<std::pair<double, double>> loads;  // the place, N
          if (!face) loads.emplace_back(mid, (hi - lo) * (b - a) / 1e6 * unit);
          else {
            const int parts = std::max(1, static_cast<int>(std::ceil((b - a) / 100)));
            for (int q = 0; q < parts; ++q) {
              const double x0 = a + (b - a) * q / parts, x1 = a + (b - a) * (q + 1) / parts;
              const double t0 = w.alongX ? face->along(x0, line) : face->along(line, x0), t1 = w.alongX ? face->along(x1, line) : face->along(line, x1);
              loads.emplace_back((x0 + x1) / 2, face->areaM2(std::min(t0, t1), std::max(t0, t1), lo, hi) * unit);
            }
          }
          if (at[k].second < 0) {
            for (const auto& [x, n] : loads) out.straightKn += n / 1000;
            continue;
          }
          Run& r = runs[static_cast<std::size_t>(at[k].second)];
          for (const auto& [side, v] : {std::pair<std::string, const LoadValue*>{"wall_out:", &outer}, {"wall_in:", &inner}})
            if (!v->known) once(r.missing, "壁の重さ：" + loadPartLabel(side + w.type) + " に当たる令第84条の行が決まっていません");
          once(r.missing, wool.lacks);
          if (outer.known && inner.known)
            for (const auto& [x, n] : loads) put(at[k].second, face ? std::clamp(x, std::min(mid, r.a), std::max(mid, r.b)) : x, {n, 0, 0});
          if (outer.known && inner.known)
            for (const auto& [g0, g1, low, high] : gaps) {  // lane structfig1: the part of that weight over a window or a door
              const double from1 = std::max(a, g0), to1 = std::min(b, g1), tall = std::min(hi, high) - std::max(lo, low);
              if (to1 - from1 < 0.5 || tall < 0.5) continue;
              AxialLoad open;
              open.gapG = (to1 - from1) * tall / 1e6 * unit;
              put(at[k].second, std::clamp((from1 + to1) / 2, std::min(mid, r.a), std::max(mid, r.b)), open);
            }
        }
      }
    }
  }

  // structaudit2: the walls between the eaves and the roof that are not drawn (妻の三角, a 片流れ's high side): the area and the unit weight
  // 建物の重さと地震力 takes (wallsUnderRoofs), on the beam at the eaves along their line, by the height the roof leaves at each place.
  void gableWeights() {
    std::vector<SeismicStorey> storeys;
    for (const double z : floorLevels()) {
      SeismicStorey s;
      s.id = std::to_string(storeys.size() + 1), s.elevation = z;
      storeys.push_back(s);
    }
    if (storeys.empty()) {  // (the storey is not used here: only that there is one)
      SeismicStorey s;
      s.id = "1", s.elevation = ground < 1e299 ? ground : 0;
      storeys.push_back(s);
    }
    const double frame = loadTableRow("wall_frame")->value;
    for (const RoofSideWall& g : wallsUnderRoofs(d, storeys)) {
      const Object* o = d.find(g.wall);
      if (!o || g.areaM2 <= 0) continue;
      const std::string type = attr(*o, d, "wall_type");
      const LoadValue outer = loadValueFor(d, "wall_out:" + type), inner = loadValueFor(d, "wall_in:" + type);
      const Insulation wool = insulationOf(*o, "insulation_wall", "壁「" + o->name + "」");
      const double unit = frame + outer.value + inner.value + wool.nPerM2;
      const bool alongX = std::abs(g.x1 - g.x0) >= std::abs(g.y1 - g.y0), square = std::min(std::abs(g.x1 - g.x0), std::abs(g.y1 - g.y0)) <= 1;
      const double eaves = g.head;
      double lost = 0;
      for (const auto& [x, y, m2] : g.parts) {
        if (m2 <= 0) continue;
        int best = -1;
        double bd = 1000;
        for (std::size_t i = 0; square && i < runs.size(); ++i) {
          const Run& r = runs[i];
          const double along = alongX ? x : y, off = std::abs(r.line - (alongX ? y : x));
          if (r.alongX != alongX || !(floorRole(r.kind) || r.kind == "eave_beam" || r.kind == "roof_beam") || std::abs(r.top - eaves) > 600 || along < r.a - 100 || along > r.b + 100 || off >= bd) continue;
          bd = off, best = static_cast<int>(i);
        }
        if (best < 0) {
          lost += m2;
          continue;
        }
        Run& r = runs[static_cast<std::size_t>(best)];
        for (const auto& [side, v] : {std::pair<std::string, const LoadValue*>{"wall_out:", &outer}, {"wall_in:", &inner}})
          if (!v->known) once(r.missing, "壁の重さ：" + loadPartLabel(side + type) + " に当たる令第84条の行が決まっていません");
        once(r.missing, wool.lacks);
        if (outer.known && inner.known) put(best, alongX ? x : y, {m2 * unit, 0, 0});
      }
      if (lost > 0.01) {
        const std::string where = "軒から屋根までの壁（妻・片流れの高い側。" + std::string(alongX ? "Y " + num(g.y0, 0) : "X " + num(g.x0, 0)) + "）の " + num(lost, 2) + " ㎡";
        leftOut(where + " は、軒の高さに受ける横架材が読めず、その重さはどの柱にも入っていません（要確認）", where + "の重さ");
      }
    }
  }

  // Is there a floor at this place (the frame's boards or a slab, as check_beams reads it: lane structload2; a slab drawn where the frame's
  // boards are open came to no column)? No floor in the model at that height: told by nullopt.
  std::optional<bool> floorAt(double z, double x, double y) const {
    bool any = false;
    for (const auto* list : {&boards, &slabs})
      for (const Cover& c : *list) {
        if (std::abs(c.z - z) > 300) continue;
        for (const auto& face : c.faces) {
          any = true;
          bool in = false;
          for (const auto& loop : face) in ^= inLoop(loop, x, y);
          if (in) return true;
        }
      }
    return any ? std::optional<bool>(false) : std::nullopt;
  }

  // The upper floors: each place between beams once, to the two beams of the shorter way across it, the nearer of them.
  void floors() {
    LoadValue floor = loadValueFor(d, "floor_upper");
    if (!floor.known) floor = loadValueFor(d, "floor");
    const bool assumed = !floor.known;
    if (assumed) floor.known = true, floor.value = loadTableRow("floor_tatami")->value;
    const auto tellFloor = [&] {
      once(out.notes, "2 階より上の床の仕上げを選んでいないので、令第84条の床の行の大きい方（畳敷 " + num(floor.value, 0) + " N/㎡）で見ました（構造・材料の入力 › 荷重）");
    };
    const LoadValue ceiling = loadValueFor(d, "ceiling"), chosen = loadValueFor(d, "floor_beam_upper");
    const double live = liveLoad();
    const std::vector<StairPlan> stairs = stairPlans(d);  // lane structload1
    std::vector<double> levels;
    for (const Run& r : runs)
      if (floorRole(r.kind) && r.top > ground + 1500 && std::none_of(levels.begin(), levels.end(), [&](double z) { return std::abs(z - r.top) <= 200; })) levels.push_back(r.top);
    // the same floor between beams of another height (the 床梁 under the 床梁): counted there
    const auto between = [&](double z, double x, double y) {
      for (const double other : levels) {
        if (other == z || std::abs(other - z) > 600) continue;
        bool below[2] = {false, false}, above[2] = {false, false};
        for (const Run& r : runs) {
          const double t = r.alongX ? x : y, across = r.alongX ? y : x;
          if (!floorRole(r.kind) || std::abs(r.top - other) > 200 || t < r.a || t > r.b) continue;
          (r.line <= across ? below : above)[r.alongX ? 0 : 1] = true;
        }
        if ((below[0] && above[0]) || (below[1] && above[1])) return true;
      }
      return false;
    };
    double pastAll = 0;
    for (const double z : levels) {
      std::vector<int> along[2];  // along X, along Y
      std::vector<double> cuts[2];
      for (std::size_t i = 0; i < runs.size(); ++i) {
        const Run& r = runs[i];
        if (!floorRole(r.kind) || std::abs(r.top - z) > 200) continue;
        along[r.alongX ? 0 : 1].push_back(static_cast<int>(i));
        auto& mine = cuts[r.alongX ? 0 : 1];
        mine.push_back(r.a), mine.push_back(r.b);
        for (const Support& s : r.sup) mine.push_back(s.at);
      }
      for (int w = 0; w < 2; ++w)  // the lines across, and half way between any two of them
        for (const int i : along[w])
          for (const int j : along[w]) cuts[1 - w].push_back((runs[static_cast<std::size_t>(i)].line + runs[static_cast<std::size_t>(j)].line) / 2);
      for (const auto* list : {&boards, &slabs})
        for (const Cover& c : *list)
          if (std::abs(c.z - z) <= 300)
            for (const auto& face : c.faces)
              for (const auto& loop : face)
                for (const auto& p : loop) cuts[0].push_back(p.x), cuts[1].push_back(p.y);
      for (auto& list : cuts) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end(), [](double a, double b) { return b - a < 0.5; }), list.end());
      }
      if (assumed) tellFloor();
      double without = 0, past = 0, climbed = 0;
      bool told = false;
      // Lane structload3: the 床面積 has the open places round a stair and the rooms without a floor too, and the 地震力 weighs them: what the
      // drawn floors and the stairs lack of it goes evenly on the open places within the walls (pass 0 measures them).
      const AreaRow* law = nullptr;
      for (const AreaRow& row : areas)
        if (row.legalKnown && !row.basement && std::abs(row.elevation - z) <= 300) law = &row;
      std::vector<RoofFitLoop> outline;
      if (law)
        for (const auto& loop : Modeler::enclosedOutlines(d, law->elevation)) {
          outline.emplace_back();
          for (const gp_Pnt& p : loop) outline.back().push_back({p.X(), p.Y()});
        }
      double floored = 0, opened = 0, fill = 0, filled = 0;
      for (int pass = 0; pass < 2; ++pass) {
      if (pass == 1 && law && opened > 0.01) fill = std::clamp((law->legalFloor / 1e6 - floored) / opened, 0.0, 1.0);
      for (std::size_t i = 0; i + 1 < cuts[0].size(); ++i)
        for (std::size_t j = 0; j + 1 < cuts[1].size(); ++j) {
          const double x = (cuts[0][i] + cuts[0][i + 1]) / 2, y = (cuts[1][j] + cuts[1][j + 1]) / 2;
          double m2 = (cuts[0][i + 1] - cuts[0][i]) * (cuts[1][j + 1] - cuts[1][j]) / 1e6, putM2 = 0;
          struct Pair {
            int low = -1, high = -1;
            double a = -1e300, b = 1e300;
            bool ok() const { return low >= 0 && high >= 0; }
          } pair[2];
          for (int w = 0; w < 2; ++w)
            for (const int k : along[w]) {
              const Run& r = runs[static_cast<std::size_t>(k)];
              const double t = w == 0 ? x : y, across = w == 0 ? y : x;
              if (t < r.a || t > r.b) continue;
              if (r.line <= across && r.line > pair[w].a) pair[w].a = r.line, pair[w].low = k;
              if (r.line > across && r.line < pair[w].b) pair[w].b = r.line, pair[w].high = k;
            }
          if (!pair[0].ok() && !pair[1].ok()) {  // a floor past the beams (the board's edge over the outer beam itself: not told)
            if (pass == 1 && cuts[0][i + 1] - cuts[0][i] > 150 && cuts[1][j + 1] - cuts[1][j] > 150 && floorAt(z, x, y).value_or(false) && !between(z, x, y)) past += m2;
            continue;
          }
          const auto covered = floorAt(z, x, y);
          if (covered && !*covered) {
            if (std::none_of(decks.begin(), decks.end(), [&](const Deck& k) { return std::abs(k.top - z) <= 600 && k.holds(x, y); })) without += pass * m2;  // (a balcony's: balconies())
            else continue;
            // Lane structload1: a stair arriving there is a floor as large as its plan, as the 地震力 and the foundation take it.
            constexpr int kIn = 8;
            int held = 0;
            for (int a = 0; a < kIn; ++a)
              for (int b = 0; b < kIn; ++b)
                held += std::any_of(stairs.begin(), stairs.end(), [&](const StairPlan& s) {
                  return std::abs(s.z - z) <= 300 && s.holds(cuts[0][i] + (cuts[0][i + 1] - cuts[0][i]) * (a + 0.5) / kIn, cuts[1][j] + (cuts[1][j + 1] - cuts[1][j]) * (b + 0.5) / kIn);
                });
            const double stair = m2 * held / (kIn * kIn);
            const bool within = std::any_of(outline.begin(), outline.end(), [&](const RoofFitLoop& loop) { return loop.size() >= 3 && inLoop(loop, x, y); });
            if (pass == 0) {
              floored += stair, opened += within ? m2 - stair : 0;
              continue;
            }
            const double added = within ? (m2 - stair) * fill : 0;
            m2 = stair + added, without -= m2, climbed += stair, filled += added;
            if (m2 <= 0) continue;
          }
          if (pass == 0) {
            floored += m2;
            continue;
          }
          told = told || !covered;
          const double gap0 = pair[0].ok() ? pair[0].b - pair[0].a : 1e300, gap1 = pair[1].ok() ? pair[1].b - pair[1].a : 1e300;
          for (int w = 0; w < 2; ++w) {
            const double mine = w == 0 ? gap0 : gap1, other = w == 0 ? gap1 : gap0;
            if (!pair[w].ok() || mine > other + 1) continue;
            const double share = std::abs(mine - other) <= 1 ? 0.5 : 1.0;  // a square bay: half each way
            const double across = w == 0 ? y : x, at = w == 0 ? x : y;
            const int to = across - pair[w].a <= pair[w].b - across ? pair[w].low : pair[w].high;
            Run& r = runs[static_cast<std::size_t>(to)];
            const double span = r.spanAt(at);
            const LoadRow* row = loadTableRow(span <= 4000 + 1 ? "floor_beam_4m" : span <= 6000 + 1 ? "floor_beam_6m" : span <= 8000 + 1 ? "floor_beam_8m" : "");
            const bool own = chosen.known && chosen.from == "given";
            if (!own && !row) once(r.missing, "床ばり：支えの間が " + num(span, 0) + " mm で、令第84条の床ばりの行（8 m 以下まで）にありません");
            if (!ceiling.known) once(r.missing, "天井の重さ：天井に当たる令第84条の行が決まっていません");
            double g = floor.value + (ceiling.known ? ceiling.value : 0) + (own ? chosen.value : row ? row->value : 0);
            if (covered && *covered && std::any_of(slabs.begin(), slabs.end(), [&](const Cover& c) { return c.insulated && std::abs(c.z - z) <= 300 && c.holds(x, y); })) {
              if (const auto wool = otherWeight("insulation_floor")) g += *wool;
              else once(r.missing, "2 階より上の床の断熱材の重さ（「建物の重さと地震力」のその他の荷重に、N/㎡ と出典を入れます）");
            }
            put(to, at, AxialLoad{g * m2, live * m2, 0, m2} * share);
            putM2 += m2 * share;
          }
          if (covered && *covered) laid.push_back({cuts[0][i], cuts[1][j], cuts[0][i + 1], cuts[1][j + 1], z, putM2 / m2});
        }
      }
      if (filled > 0.01)
        once(out.notes, "高さ " + num(z, 0) + " の床で、描いた床と階段が法の床面積 " + num(law->legalFloor / 1e6, 2) + " ㎡ に足りない " + num(filled, 2) + " ㎡ の荷重は、床の無い所（階段のまわりなど）に均して載せました（地震力の重さに合わせて）");
      pastAll += past;
      if (past > 0.01)
        leftOut("高さ " + num(z, 0) + " の床で、梁と梁の間に入らない床板・床 " + num(past, 2) + " ㎡ の荷重は、どの柱にも入っていません（持ち出しの床など。要確認）",
                "高さ " + num(z, 0) + " の、梁と梁の間に入らない床 " + num(past, 2) + " ㎡ の荷重");
      if (without > 0.01) once(out.notes, "高さ " + num(z, 0) + " の床で、床板・床の無い所 " + num(without, 2) + " ㎡ は、床の荷重を入れていません（吹抜けなど）");
      if (climbed > 0.01) once(out.notes, "高さ " + num(z, 0) + " の床の、階段の穴 " + num(climbed, 2) + " ㎡ は、階段を同じ広さの床と見て荷重を入れました");
      if (told) once(out.notes, "高さ " + num(z, 0) + " の床板・床がモデルに無いので、梁に囲まれた所は全部床と見ました（吹抜け・階段も。多め）");
    }
    floorsAgainstTheModel(pastAll);
    // Lane structload3: the whole house: the upper storeys' 床面積, which the 地震力 weighs, is on the beams (balconies and 小屋裏物置 are not in it).
    for (const AreaRow& row : areas)
      if (row.legalKnown && !row.basement && row.elevation > ground + 1500) out.floorLawM2 += row.legalFloor / 1e6;
    const double lacking = out.floorLawM2 - out.applied.floorM2;
    if (lacking > 0.05 && lacking > pastAll + out.floorOnNoneM2 + 0.05)
      leftOut("家全体の床の照らし合わせ：上の階の法の床面積 " + num(out.floorLawM2, 2) + " ㎡ のうち、梁に載せたのは " + num(out.applied.floorM2, 2) + " ㎡ です（受ける梁の間に入らない床。要確認）",
              "上の階の床 " + num(lacking, 2) + " ㎡ の荷重（法の床面積との差）");
  }

  // Lane structload2: the floors of the model (boards, slabs) over again, 100 mm by 100 mm, against what floors() put on the beams. applied =
  // arrived says only that what was put on came down: a floor put on no beam at all was in neither.
  struct Laid {
    double x0, y0, x1, y1, z, times;
  };
  std::vector<Laid> laid;
  void floorsAgainstTheModel(double alreadyTold) {
    std::vector<const Cover*> covers;
    for (const auto* list : {&boards, &slabs})
      for (const Cover& c : *list)
        if (c.z > ground + 1500) covers.push_back(&c);
    const auto attics = atticStoragesOf(d).items;
    double whole = 0, none = 0, twice = 0;
    constexpr double kCell = 100, kCellM2 = kCell * kCell / 1e6;
    std::vector<std::pair<Box, double>> places;  // what is on no beam, a floor each: its bounds, m2
    for (std::size_t n = 0; n < covers.size(); ++n) {
      const double z = covers[n]->z;
      double here = 0;
      Box at{1e300, 1e300, z, -1e300, -1e300, z};
      for (const auto& face : covers[n]->faces) {
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const auto& loop : face)
          for (const auto& p : loop) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
        const auto inside = [&](const std::vector<RoofFitLoop>& loops, double x, double y) {
          bool in = false;
          for (const auto& loop : loops) in ^= inLoop(loop, x, y);
          return in;
        };
        for (double x = (std::floor(x0 / kCell) + 0.5) * kCell; x < x1; x += kCell)
          for (double y = (std::floor(y0 / kCell) + 0.5) * kCell; y < y1; y += kCell) {
            if (!inside(face, x, y)) continue;
            bool before = false;  // a slab under the frame's boards: the same floor
            for (std::size_t k = 0; k < n && !before; ++k)
              before = std::abs(covers[k]->z - z) <= 300 && std::any_of(covers[k]->faces.begin(), covers[k]->faces.end(), [&](const auto& f) { return inside(f, x, y); });
            if (before || std::any_of(decks.begin(), decks.end(), [&](const Deck& k) { return std::abs(k.top - z) <= 600 && k.holds(x, y); })) continue;
            if (std::any_of(attics.begin(), attics.end(), [&](const AtticStorage& a) {
                  RoofFitLoop loop;
                  for (const gp_Pnt& p : a.outline) loop.push_back({p.X(), p.Y()});
                  return std::abs(a.floorZ - z) <= 300 && loop.size() >= 3 && inLoop(loop, x, y);
                }))
              continue;  // attics()
            double times = 0;
            for (const Laid& l : laid)
              if (std::abs(l.z - z) <= 600 && x >= l.x0 && x < l.x1 && y >= l.y0 && y < l.y1) times += l.times;
            // the board's edge over the outer beam and the wall
            if (times < 0.5 && std::any_of(runs.begin(), runs.end(), [&](const Run& r) {
                  const double along = r.alongX ? x : y, across = r.alongX ? y : x;
                  return floorRole(r.kind) && std::abs(r.top - z) <= 300 && along > r.a - 150 && along < r.b + 150 && std::abs(across - r.line) <= 150;
                }))
              continue;
            whole += kCellM2;
            if (times < 0.5) {
              none += kCellM2, here += kCellM2;
              at.x0 = std::min(at.x0, x - kCell / 2), at.x1 = std::max(at.x1, x + kCell / 2), at.y0 = std::min(at.y0, y - kCell / 2), at.y1 = std::max(at.y1, y + kCell / 2);
            }
            else if (times > 1.5) twice += kCellM2;
          }
      }
      if (here > 0) places.emplace_back(at, here);
    }
    out.floorM2 = whole, out.floorOnNoneM2 = none, out.floorTwiceM2 = twice;
    if (none <= std::max(0.05, alreadyTold * 1.02 + 0.05)) return;
    std::string where;
    for (const auto& [b, m2] : places) where += (where.empty() ? "" : "、") + ("高さ " + num(b.z1, 0) + "・X " + num(b.x0, 0) + "〜" + num(b.x1, 0) + "・Y " + num(b.y0, 0) + "〜" + num(b.y1, 0) + " の中の " + num(m2, 2) + " ㎡");
    leftOut("床の面積の照らし合わせ：モデルの上の階の床 " + num(whole, 2) + " ㎡ のうち " + num(none, 2) + " ㎡（" + where + "）は、どの梁にも載せていません（近くの高さに受ける梁が読めない床。要確認）",
            "どの梁にも載っていない床 " + num(none, 2) + " ㎡ の荷重");
  }

  double liveLoad() const {
    const json all = json::parse(d.settings().projectOutline, nullptr, false);
    if (all.is_object() && all.contains("post_check") && all.at("post_check").contains("live")) return all.at("post_check").at("live").value("n_m2", kLiveColumn);
    return kLiveColumn;
  }
  // structaudit2: a weight the person gave for the earthquake (「建物の重さと地震力」のその他の荷重), N/m2: the same thing, not asked for twice.
  std::optional<double> otherWeight(const char* part) const {
    return shares::otherWeight(d, part);
  }
  // Lane structfig1 (structverify2 3): the 断熱材 of a wall, a roof ...: the person's own weight of the earthquake's chapter, the same way as what it is in.
  struct Insulation {
    double nPerM2 = 0;
    std::string lacks;  // it is there, and its weight was not given
  };
  Insulation insulationOf(const Object& o, const char* part, const std::string& where) const {
    if (!shares::insulated(o, std::string(part) == "insulation_roof" ? attr(o, d, "roof_type") : std::string())) return {};
    if (const auto n = otherWeight(part)) return {*n, {}};
    return {0, where + "の断熱材の重さ（「建物の重さと地震力」のその他の荷重に、N/㎡ と出典を入れます）"};
  }
  void ceilingInsulation() {
    const auto weight = otherWeight("insulation_ceiling");
    for (const Ceiling& c : insulatedCeilings) {
      std::vector<std::string> lacks;
      if (!weight) lacks.push_back("天井「" + c.name + "」の断熱材の重さ（「建物の重さと地震力」のその他の荷重に、N/㎡ と出典を入れます）");
      const Cover cover{c.box.z1, c.faces};
      const double lost = spread(c.box, [&](double x, double y) { return c.faces.empty() || cover.holds(x, y); },
                                 [&](const Run& r) { return !r.skew && (floorRole(r.kind) || r.kind == "roof_beam" || r.kind == "eave_beam") && r.top > c.box.z0 && r.top < c.box.z1 + 1500; }, 2000, lacks,
                                 [&](double, double, double m2) {
                                   AxialLoad load{weight.value_or(0) * m2, 0, 0};
                                   load.roofG = load.g;
                                   return load;
                                 });
      if (lost > 0.01) leftOut("天井「" + c.name + "」の断熱材 " + num(lost, 2) + " ㎡ は、近くに受ける梁が無く、その重さはどの柱にも入っていません（要確認）", "天井「" + c.name + "」の断熱材 " + num(lost, 2) + " ㎡ の重さ");
    }
  }
  // 出窓・庇: on the beam of the wall it hangs on that is nearest to its middle's height, as a wall's weight; near the ground, the 土台.
  void hangings() {
    for (const Hung& h : hung) {
      const bool bay = h.kind == "baywindow";
      const char* part = bay ? "bay_window" : "canopy";
      const std::string what = std::string(bay ? "出窓" : "庇") + "「" + h.name + "」";
      const auto weight = otherWeight(part);
      const Object* o = d.find(h.id);
      const double n = weight.value_or(0) * (bay || !o ? 1.0 : overhangAreaM2(d, *o));
      std::vector<shares::LevelBeam> beams;
      for (std::size_t i = 0; i < runs.size(); ++i)
        if (const Run& r = runs[i]; !r.skew && (floorRole(r.kind) || r.kind == "eave_beam" || r.kind == "roof_beam")) beams.push_back({static_cast<int>(i), r.alongX, r.line, r.a, r.b, r.top});
      const auto [best, a, b, onSill] = shares::hangPlace(beams, {h.box.x0, h.box.y0, h.box.z0, h.box.x1, h.box.y1, h.box.z1}, ground);
      if (best >= 0) {
        Run& r = runs[static_cast<std::size_t>(best)];
        if (!weight) once(r.missing, what + "の重さ（「建物の重さと地震力」のその他の荷重に、" + (bay ? "N/か所" : "N/㎡") + " と出典を入れます）");
        for (int k = 0; k < 10; ++k) put(best, a + (k + 0.5) * (b - a) / 10, {n / 10, 0, 0});
      } else if (onSill) out.straightKn += n / 1000;
      else if (n > 0 || !weight) leftOut(what + "を受ける梁が読めないので、その重さはどの柱にも入っていません（要確認）", what + "の重さ");
    }
  }
  // structaudit2: a floor that is no slab nor board (a バルコニー, a 小屋裏物置) in small cells, each to the nearest of the beams `carries`
  // takes, not farther than `reach`. m2 that found none is told.
  template <class Inside, class Carries, class Load>
  double spread(const Box& b, const Inside& inside, const Carries& carries, double reach, const std::vector<std::string>& lacks, const Load& load) {
    const int nx = std::max(1, static_cast<int>(std::ceil((b.x1 - b.x0) / 100))), ny = std::max(1, static_cast<int>(std::ceil((b.y1 - b.y0) / 100)));
    const double dx = (b.x1 - b.x0) / nx, dy = (b.y1 - b.y0) / ny, m2 = dx * dy / 1e6;
    std::vector<int> list;
    for (std::size_t i = 0; i < runs.size(); ++i)
      if (carries(runs[i])) list.push_back(static_cast<int>(i));
    double lost = 0;
    for (int i = 0; i < nx; ++i)
      for (int j = 0; j < ny; ++j) {
        const double x = b.x0 + (i + 0.5) * dx, y = b.y0 + (j + 0.5) * dy;
        if (!inside(x, y)) continue;
        int best = -1;
        double bd = reach;
        for (const int k : list) {
          const Run& r = runs[static_cast<std::size_t>(k)];
          const double along = r.alongX ? x : y, across = r.alongX ? y : x;
          const double dist = std::hypot(std::max({0.0, r.a - along, along - r.b}), across - r.line);
          if (dist <= bd) bd = dist, best = k;
        }
        if (best < 0) {
          lost += m2;
          continue;
        }
        Run& r = runs[static_cast<std::size_t>(best)];
        for (const auto& m : lacks) once(r.missing, m);
        put(best, r.alongX ? x : y, load(x, y, m2));
      }
    return lost;
  }
  // structaudit2: バルコニー: its floor and rail (the person's weight), the live load of 令第85条第1項の表 (八) (a dwelling's: that of (一)), and the
  // snow where no roof is over it. Before, none of them came to any column and nothing told so.
  void balconies() {
    const auto weight = otherWeight("balcony");
    const double live = liveLoad();
    for (const Deck& k : decks) {
      std::vector<std::string> lacks;
      if (!weight) lacks.push_back("バルコニー「" + k.name + "」の床と手すりの重さ（「建物の重さと地震力」のその他の荷重に、N/㎡ と出典を入れます）");
      const double lost = spread(k.box, [&](double x, double y) { return k.holds(x, y); }, [&](const Run& r) { return floorRole(r.kind) && std::abs(r.top - k.top) <= 600; }, 1000, lacks,
                                 [&](double x, double y, double m2) { return AxialLoad{weight.value_or(0) * m2, live * m2, roofOver(x, y, k.top) ? 0 : m2}; });
      if (lost > 0.01)
        leftOut("バルコニー「" + k.name + "」の " + num(lost, 2) + " ㎡ は、近く（1,000 mm）に受ける梁が無く、その荷重はどの柱にも入っていません（跳ね出しの梁を作ります。要確認）",
                "バルコニー「" + k.name + "」の受ける梁が読めない所 " + num(lost, 2) + " ㎡ の荷重");
      else once(out.notes, "バルコニー「" + k.name + "」の床・手すり、積載荷重（床と同じ " + num(live, 0) + " N/㎡）、上に屋根の無い所の積雪は、いちばん近い梁に載せました");
    }
  }
  // structaudit2: 小屋裏物置, on the 小屋梁・桁・床梁 under it, with the two values the earthquake's chapter asks for.
  void attics() {
    const auto weight = otherWeight("attic_floor"), live = otherWeight("attic_live");
    for (const AtticStorage& a : atticStoragesOf(d).items) {
      RoofFitLoop loop;
      Box b{1e300, 1e300, a.floorZ, -1e300, -1e300, a.floorZ};
      for (const gp_Pnt& p : a.outline) {
        loop.push_back({p.X(), p.Y()});
        b.x0 = std::min(b.x0, p.X()), b.x1 = std::max(b.x1, p.X()), b.y0 = std::min(b.y0, p.Y()), b.y1 = std::max(b.y1, p.Y());
      }
      if (loop.size() < 3) {
        leftOut("小屋裏物置「" + a.name + "」の範囲が読めないので、その荷重は入っていません", "小屋裏物置「" + a.name + "」の荷重");
        continue;
      }
      // on 床梁 of its own height: floors() has counted it
      const bool counted = std::any_of(runs.begin(), runs.end(), [&](const Run& r) {
        return floorRole(r.kind) && std::abs(r.top - a.floorZ) <= 200 && r.line > (r.alongX ? b.y0 : b.x0) - 100 && r.line < (r.alongX ? b.y1 : b.x1) + 100 &&
               r.b > (r.alongX ? b.x0 : b.y0) + 100 && r.a < (r.alongX ? b.x1 : b.y1) - 100;
      }) && floorAt(a.floorZ, b.cx(), b.cy()).value_or(true);
      if (counted) continue;
      std::vector<std::string> lacks;
      if (!weight) lacks.push_back("小屋裏物置「" + a.name + "」の床の重さ（「建物の重さと地震力」のその他の荷重に、N/㎡ と出典を入れます）");
      if (!live) lacks.push_back("小屋裏物置「" + a.name + "」の積載荷重（「建物の重さと地震力」のその他の荷重に、N/㎡ と出典を入れます）");
      const double lost = spread(b, [&](double x, double y) { return inLoop(loop, x, y); },
                                 [&](const Run& r) { return (floorRole(r.kind) || r.kind == "roof_beam" || r.kind == "eave_beam") && r.top <= a.floorZ + 150 && r.top >= a.floorZ - 1000; }, 2000, lacks,
                                 [&](double, double, double m2) { return AxialLoad{weight.value_or(0) * m2, live.value_or(0) * m2, 0}; });
      if (lost > 0.01)
        leftOut("小屋裏物置「" + a.name + "」の " + num(lost, 2) + " ㎡ は、近くに受ける梁が無く、その荷重はどの柱にも入っていません（要確認）", "小屋裏物置「" + a.name + "」の受ける梁が読めない所 " + num(lost, 2) + " ㎡ の荷重");
    }
  }
  // structaudit2: rooms with neither an upper storey nor a roof over them (a 下屋 whose roof is not drawn, a flat top used as a terrace): the roof's
  // weight and snow are in no column. (No roof at all is told in roofs().)
  void openTops() {
    if (roofFits.empty()) return;
    const std::vector<double> fl = floorLevels();
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;  // the house, not a garden's walls
    for (const Post& p : posts) x0 = std::min(x0, p.box.x0), x1 = std::max(x1, p.box.x1), y0 = std::min(y0, p.box.y0), y1 = std::max(y1, p.box.y1);
    std::vector<std::vector<RoofFitLoop>> rooms;
    for (const double z : fl) {
      std::vector<RoofFitLoop> loops;
      for (const auto& poly : Modeler::enclosedOutlines(d, z)) {
        RoofFitLoop loop;
        for (const auto& p : poly) loop.push_back({p.X(), p.Y()});
        if (loop.size() >= 3) loops.push_back(std::move(loop));
      }
      rooms.push_back(std::move(loops));
    }
    const auto in = [](const std::vector<RoofFitLoop>& loops, double x, double y) { return std::any_of(loops.begin(), loops.end(), [&](const RoofFitLoop& l) { return inLoop(l, x, y); }); };
    for (std::size_t s = 0; s < fl.size(); ++s) {
      const auto open = [&](double x, double y) {
        if (!in(rooms[s], x, y) || roofOver(x, y, fl[s] + 1000)) return false;
        for (std::size_t up = s + 1; up < fl.size(); ++up)
          if (in(rooms[up], x, y)) return false;
        return std::none_of(decks.begin(), decks.end(), [&](const Deck& k) { return k.top > fl[s] + 1000 && k.holds(x, y); });  // its load is there: balconies()
      };
      double area = 0;
      bool wide = false;  // more than a strip along a wall
      const double cell = 100;
      for (double x = x0 + cell / 2; x < x1; x += cell)
        for (double y = y0 + cell / 2; y < y1; y += cell) {
          if (!open(x, y)) continue;
          area += cell * cell / 1e6;
          wide = wide || (open(x - 250, y) && open(x + 250, y) && open(x, y - 250) && open(x, y + 250));
        }
      if (!wide) continue;
      const std::string where = std::to_string(s + 1) + " 階の、上の階も屋根も上に無い所 約 " + num(area, 1) + " ㎡（下屋・屋上）";
      leftOut(where + "の屋根の重さ・積載・積雪は、どの柱にも入っていません（下屋の屋根を作ります。柱の軸力が小さく出ます）", where + "の屋根の重さと積雪");
    }
  }

  // ---- handing down
  struct Got {
    AxialLoad load;
    std::vector<std::string> missing;
  };
  std::vector<std::vector<Got>> reactions;
  std::vector<int> state;  // 0 not yet, 1 on the way, 2 done
  Got postTotal(int k) {
    Got t;
    const Post& p = posts[static_cast<std::size_t>(k)];
    t.load.g = p.selfN;
    for (const auto& [run, s] : p.from) take(t, reaction(run)[s]);
    for (const int other : p.posts) take(t, postTotal(other));
    for (const auto& m : p.missing) once(t.missing, m);
    for (const int run : p.may) once(t.missing, supportUnread(runs[static_cast<std::size_t>(run)]));
    if (p.guessed) once(t.missing, "軸力の流れ（X " + num(p.box.cx(), 0) + "・Y " + num(p.box.cy(), 0) + " の柱・束の足の下が読めず、いちばん近い柱へ渡した仮の読みです。足の下の梁・柱を描くか、gp_kn で入れます）");
    return t;
  }
  static std::string supportUnread(const Run& r) {
    return "軸力の流れ（" + r.label + " の支えが読めず、いちばん近い柱へ渡した仮の読みです。支えの柱・束・梁を描くか、gp_kn で入れます）";
  }
  static void take(Got& to, const Got& from) {
    to.load += from.load;
    for (const auto& m : from.missing) once(to.missing, m);
  }
  const std::vector<Got>& reaction(int i) {
    auto& mine = reactions[static_cast<std::size_t>(i)];
    if (state[static_cast<std::size_t>(i)] == 2) return mine;
    const Run& r = runs[static_cast<std::size_t>(i)];
    if (state[static_cast<std::size_t>(i)] == 1) {  // two beams that hold each other up
      once(out.notes, "互いに支え合う形に読める梁があり、荷重の一部が下に流れていません（要確認）：" + r.label);
      return mine;
    }
    state[static_cast<std::size_t>(i)] = 1;
    mine.assign(r.sup.size(), {});
    auto loads = r.loads;
    std::vector<std::string> missing = r.missing;
    const auto land = [&](double at, const Got& got) {
      loads.emplace_back(at, got.load);
      for (const auto& m : got.missing) once(missing, m);
    };
    for (const int open : r.may) once(missing, supportUnread(runs[static_cast<std::size_t>(open)]));
    for (std::size_t k = 0; k < posts.size(); ++k)
      if (posts[k].onRun == i) land(posts[k].onAt, postTotal(static_cast<int>(k)));
    for (std::size_t j = 0; j < runs.size(); ++j)
      for (std::size_t s = 0; s < runs[j].sup.size(); ++s)
        if (runs[j].sup[s].run == i) {
          const Got got = reaction(static_cast<int>(j)).at(s);
          land(runs[j].sup[s].onAt, got);
        }
    std::vector<Got> result(r.sup.size());
    for (const auto& [at, load] : loads) {
      if (r.sup.size() == 1) {
        result.front().load += load;
        continue;
      }
      // Past an end support the same lever over the end span: more than the load to that support, the next one relieved.
      std::size_t j = 0;
      while (j + 2 < r.sup.size() && at > r.sup[j + 1].at) ++j;
      const double k = (at - r.sup[j].at) / (r.sup[j + 1].at - r.sup[j].at);
      result[j].load += load * (1 - k);
      result[j + 1].load += load * k;
    }
    for (auto& g : result) g.missing = missing;
    // Lane structfig1 (structverify2 2・4): what is guessed is no value to hold a column against.
    for (std::size_t s = 0; s < r.sup.size(); ++s)
      if (r.sup[s].guessed) once(result[s].missing, "軸力の流れ（" + r.label + " の" + (r.sup.size() == 1 ? std::string("支え") : " " + num(r.sup[s].at, 0) + " の端を受ける物") + "が読めず、いちばん近い柱へ渡した仮の読みです。支えの柱・束・梁を描くか、gp_kn で入れます）");
    if (r.sup.size() > 1 && (r.sup.front().at - r.a > 1000 || r.b - r.sup.back().at > 1000))
      once(out.notes, "支えの外へ 1,000 mm を超えて出る梁があります。端の支えはてこで増え、その内側の支えは減ります（読めていない支えが無いか要確認）：" + r.label);
    auto& kept = reactions[static_cast<std::size_t>(i)];
    kept = std::move(result);
    state[static_cast<std::size_t>(i)] = 2;
    return kept;
  }

  // Lane structverify3: the columns below a place on a beam, by the levers of the beams (as reaction() hands the loads down).
  void handDown(int run, double at, double share, std::map<int, double>& to, bool& guessed, int depth = 0) const {
    const Run& r = runs[static_cast<std::size_t>(run)];
    if (depth > 40 || r.sup.empty()) {
      guessed = true;
      return;
    }
    const auto give = [&](const Support& s, double part) {
      if (std::abs(part) < 1e-9) return;
      guessed = guessed || s.guessed || (s.post < 0 && s.run < 0);
      if (s.post >= 0) handDown(s.post, part, to, guessed, depth + 1);
      else if (s.run >= 0) handDown(s.run, s.onAt, part, to, guessed, depth + 1);
    };
    if (r.sup.size() == 1) return give(r.sup.front(), share);
    std::size_t j = 0;
    while (j + 2 < r.sup.size() && at > r.sup[j + 1].at) ++j;
    const double k = (at - r.sup[j].at) / (r.sup[j + 1].at - r.sup[j].at);
    give(r.sup[j], share * (1 - k)), give(r.sup[j + 1], share * k);
  }
  void handDown(int post, double share, std::map<int, double>& to, bool& guessed, int depth) const {
    const Post& p = posts[static_cast<std::size_t>(post)];
    if (p.kind != "roof_post") to[post] += share;
    else if (p.guessed || (p.onRun < 0 && p.onPost < 0)) guessed = true;
    else if (p.onRun >= 0) handDown(p.onRun, p.onAt, share, to, guessed, depth + 1);
    else handDown(p.onPost, share, to, guessed, depth + 1);
  }
  void stands() {
    const std::vector<double> fl = floorLevels();
    for (const Post& p : posts) {
      if (p.kind == "roof_post" || (p.onRun < 0 && p.onPost < 0)) continue;
      ColumnStand one;
      one.id = p.id, one.x = p.box.cx(), one.y = p.box.cy(), one.guessed = p.guessed;
      one.storey = static_cast<int>(std::count_if(fl.begin(), fl.end(), [&](double f) { return f <= p.box.z0 + 500; }));
      std::map<int, double> to;
      if (p.onRun >= 0) handDown(p.onRun, p.onAt, 1.0, to, one.guessed);
      else handDown(p.onPost, 1.0, to, one.guessed, 0);
      for (const auto& [k, share] : to)
        if (std::abs(share) > 1e-6) one.on.push_back({posts[static_cast<std::size_t>(k)].id, posts[static_cast<std::size_t>(k)].box.cx(), posts[static_cast<std::size_t>(k)].box.cy(), share});
      out.stands.push_back(std::move(one));
    }
  }

  void columns() {
    reactions.assign(runs.size(), {});
    state.assign(runs.size(), 0);
    const std::vector<double> fl = floorLevels();
    std::map<std::pair<std::string, int>, double> length;
    std::map<std::string, std::pair<double, double>> section;
    for (const ColumnRow& c : columnRows(d))
      for (const auto& id : c.ids) length[{id, c.storey}] = c.distanceMm, section[id] = {(std::min)(c.widthMm, c.depthMm), (std::max)(c.widthMm, c.depthMm)};
    std::map<int, std::vector<std::vector<gp_Pnt>>> rooms;
    for (std::size_t k = 0; k < posts.size(); ++k) {
      const Post& p = posts[k];
      const Got whole = postTotal(static_cast<int>(k));
      if (p.onRun < 0 && p.onPost < 0) out.arrived += whole.load;
      if (p.kind == "roof_post") continue;
      std::vector<double> stops{p.box.z0};
      if (p.kind == "through_column")
        for (std::size_t s = 1; s < fl.size(); ++s)
          if (fl[s] > p.box.z0 + 1 && fl[s] < p.box.z1 - 1) stops.push_back(fl[s]);
      stops.push_back(p.box.z1);
      const Object* o = d.find(p.id);
      for (std::size_t s = 0; s + 1 < stops.size(); ++s) {
        ColumnAxial c;
        c.id = p.id, c.kind = p.kind;
        c.key = o ? attr(*o, d, "frame_key") : std::string();
        c.x = p.box.cx(), c.y = p.box.cy(), c.z0 = stops[s], c.z1 = stops[s + 1];
        const double mid = (c.z0 + c.z1) / 2;
        c.storey = 0;
        for (const double f : fl) c.storey += f <= mid;
        c.storey = std::max(c.storey, fl.empty() ? 0 : 1);
        // (the box has a hair of slack around the shape)
        c.widthX = std::round((p.box.x1 - p.box.x0) * 100) / 100, c.widthY = std::round((p.box.y1 - p.box.y0) * 100) / 100;
        // structaudit1: a column turned in plan (or leaning) has a box larger than its section: the section's smaller side both ways
        if (const auto own = section.find(p.id); own != section.end() && ((std::min)(c.widthX, c.widthY) > own->second.first + 1 || (std::max)(c.widthX, c.widthY) > own->second.second + 1)) {
          c.widthX = c.widthY = own->second.first;
          once(out.notes, "X・Y に対して回っているか傾いている柱は、断面を小さい方の辺の正方形と見ました（柱に厳しい側）：X " + num(c.x, 0) + "・Y " + num(c.y, 0));
        }
        const auto known = length.find({p.id, c.storey});
        c.lengthMm = known != length.end() ? known->second : c.z1 - c.z0;
        for (const auto& [run, at] : p.from) {
          const Run& r = runs[static_cast<std::size_t>(run)];
          if (r.top <= mid) continue;
          const Got& got = reaction(run)[at];
          if (std::abs(got.load.g) + std::abs(got.load.p) + std::abs(got.load.snowM2) > 1e-9)
            c.parts.push_back({(r.sup[at].guessed ? "（支えが読めない）" : "") + r.label, r.pieces.front(), r.top, got.load});
          c.sum += got.load;
          for (const auto& m : got.missing) once(c.missing, m);
        }
        for (const int run : p.may)
          if (runs[static_cast<std::size_t>(run)].top > mid) once(c.missing, supportUnread(runs[static_cast<std::size_t>(run)]));
        for (const int other : p.posts) {
          const Got got = postTotal(other);
          const Post& up = posts[static_cast<std::size_t>(other)];
          if (up.box.z0 <= mid) continue;
          c.parts.push_back({(up.kind == "roof_post" ? "束" : "上の柱") + std::string("（X ") + num(up.box.cx(), 0) + "・Y " + num(up.box.cy(), 0) + "）", up.id, up.box.z0, got.load});
          c.sum += got.load;
          for (const auto& m : got.missing) once(c.missing, m);
        }
        if (std::none_of(p.from.begin(), p.from.end(), [&](const auto& f) { return runs[static_cast<std::size_t>(std::get<0>(f))].top > mid; }) &&
            std::none_of(p.posts.begin(), p.posts.end(), [&](int up) { return posts[static_cast<std::size_t>(up)].box.z0 > mid; }))
          once(c.missing, "柱に載る梁・束（モデルから読めないので、軸力が 0 のままです。gp_kn で入れます）");
        if (c.sum.g + c.sum.p < -1) once(out.notes, "張り出しのてこで、固定・積載の荷重が引き上げる側に出る柱があります（要確認）：X " + num(c.x, 0) + "・Y " + num(c.y, 0));
        // its foot
        if (s > 0) c.foot = "column";
        else if (p.onRun >= 0) {
          const Run& r = runs[static_cast<std::size_t>(p.onRun)];
          c.foot = "beam", c.footId = r.pieces.front(), c.footWidthMm = r.width, c.footAlongX = r.alongX;
        } else if (const Level* sill = sillUnder(p.box)) {
          c.foot = "sill", c.footId = sill->id, c.footAlongX = sill->alongX;
          c.footWidthMm = std::round((sill->alongX ? sill->box.y1 - sill->box.y0 : sill->box.x1 - sill->box.x0) * 100) / 100;
        } else c.foot = p.onPost >= 0 ? "column" : "foundation";
        // free to move along X / Y: past a storey's floor where neither a beam that way nor the floor beside it holds it
        const auto held = [&](double z, bool alongX) {
          for (const Run& r : runs) {
            if (r.skew || r.sloped || r.alongX != alongX || std::abs(r.top - z) > 400) continue;
            const double along = alongX ? c.x : c.y, across = alongX ? c.y : c.x;
            if (std::abs(across - r.line) <= std::max(60.0, r.width / 2 + 40) && along >= r.a - 80 && along <= r.b + 80) return true;
          }
          for (const double u : {-300.0, 300.0})
            for (const double v : {-150.0, 150.0})
              if (const auto f = floorAt(z, c.x + (alongX ? u : v), c.y + (alongX ? v : u)); f && *f) return true;
          return false;
        };
        for (const bool alongX : {true, false}) {
          std::size_t lo = s, hi = s + 1;
          while (lo > 0 && !held(stops[lo], alongX)) --lo;
          while (hi + 1 < stops.size() && !held(stops[hi], alongX)) ++hi;
          (alongX ? c.freeX : c.freeY) = lo == s && hi == s + 1 ? c.lengthMm : stops[hi] - stops[lo];
        }
        // the outer wall's face: inside the storey's walls on one side of the column, outside on the other
        const double level = c.storey >= 1 && static_cast<std::size_t>(c.storey) <= fl.size() ? fl[static_cast<std::size_t>(c.storey - 1)] : c.z0;
        if (!rooms.count(c.storey)) rooms[c.storey] = Modeler::enclosedOutlines(d, level);
        out.columns.push_back(std::move(c));
      }
    }
    const auto inside = [&](int storey, double x, double y) {
      for (const auto& poly : rooms[storey]) {
        RoofFitLoop loop;
        for (const auto& p : poly) loop.push_back({p.X(), p.Y()});
        if (inLoop(loop, x, y)) return true;
      }
      return false;
    };
    for (auto& c : out.columns) {
      if (rooms[c.storey].empty()) {
        c.faceNotes.push_back("この階の外壁の線（壁で囲まれた所）が読めないので、外壁に面する柱かどうかが分かりません");
        continue;
      }
      for (const bool windX : {true, false})
        for (const double side : {-1.0, 1.0}) {  // along the wall: toward − and +
          const double v = 200 * side;
          const bool one = windX ? inside(c.storey, c.x - 300, c.y + v) : inside(c.storey, c.x + v, c.y - 300);
          const bool two = windX ? inside(c.storey, c.x + 300, c.y + v) : inside(c.storey, c.x + v, c.y + 300);
          if (one == two) continue;
          double next = 1e300;  // the next column of the storey on that wall
          for (const auto& q : out.columns) {
            if (q.storey != c.storey || std::abs(windX ? q.x - c.x : q.y - c.y) > 100) continue;
            const double t = side * (windX ? q.y - c.y : q.x - c.x);
            if (t > 1) next = std::min(next, t);
          }
          if (next > 1e299) once(c.faceNotes, std::string(windX ? "X" : "Y") + " 方向の風を受ける面で、隣の柱が読めない側があります（風を受ける幅 wind_width_mm を入れます）");
          else (windX ? c.faceX : c.faceY) += next / 2;
        }
    }
    for (auto& c : out.columns)
      for (const auto& what : left) once(c.missing, what);
    // free past a floor: bent over the storeys together, with the wider of their faces
    for (const bool windX : {true, false}) {
      std::map<std::string, double> widest;
      for (const auto& c : out.columns)
        if ((windX ? c.freeX : c.freeY) > c.lengthMm + 500) widest[c.id] = std::max(widest[c.id], windX ? c.faceX : c.faceY);
      for (auto& c : out.columns)
        if ((windX ? c.freeX : c.freeY) > c.lengthMm + 500) (windX ? c.faceX : c.faceY) = widest[c.id];
    }
    std::sort(out.columns.begin(), out.columns.end(), [](const ColumnAxial& a, const ColumnAxial& b) {
      if (a.storey != b.storey) return a.storey < b.storey;
      const long long ay = std::llround(a.y), by = std::llround(b.y);
      return ay != by ? ay > by : a.x < b.x;
    });
  }

  ColumnAxials work() {
    read();
    join();
    roofs();
    frameWeights();
    wallWeights();
    gableWeights();
    floors();
    balconies();
    attics();
    ceilingInsulation();
    hangings();
    openTops();
    columns();
    stands();
    out.assumptions = {
        "軸力の流れ：屋根 → 母屋・棟木・桁、天井 → 桁・小屋梁、床 → 床梁・胴差、壁 → その線の梁。梁は支えの間ごとの単純梁として、てこの割合で両端の支えへ（支えの外へ出た分は、端の支えが増えて内側が減ります）。束・柱は受けた分を足して、足の下の梁か柱へ渡します（梁と支えは「横架材の検討」と同じ読み）",
        "床は、梁に囲まれた所を 1 回だけ数え、短い方の間を渡る床として、近い方の梁に載せました（正方形の所は両方の向きに半分ずつ）",
        "壁は高さで分け、いちばん近い横架材に載せました（1 階の壁の下半分は土台へ直接）。開口の分も壁の重さのまま数えます（多め）。柱の引抜きを押さえる時だけ、窓と戸の分を引きます。軒から屋根までの、描かれていない壁（妻・片流れの高い側）は、下の壁と同じ仕上げと見て、軒の高さの横架材に載せました",
        "上に梁の無い間仕切り壁は、床に立つ壁と見て、重さの全部を足の下の床の梁へ載せました（上の階の天井や小屋梁へは分けていません）",
        "積載荷重は 令第85条第1項の表（一）（ろ）「大ばり、柱又は基礎」1,300 N/㎡（バルコニーも、表（八）により同じ。小屋裏物置は入れた値）。第2項の床の数による減らしはしていません（多め）",
        std::string(roofFrameUnitWeight(d) ? "小屋組の横架材の重さは、「建物の重さと地震力」に入れた値で載せました。入れていない物：柱自身の重さ（"
                                           : "入れていない物：小屋梁・桁・束・柱自身の重さ（") +
            "床ばり・もや・壁の軸組の行に含まれる分は入っています）、太陽光パネル、設備。ある時は柱ごとの G＋P の入力で直します",
        "断熱材・出窓・庇は、「建物の重さと地震力」に入れた重さを、付いている壁・屋根・天井・床と同じ道で足しました（出窓・庇は、付いている壁のいちばん近い高さの横架材へ）",
        "隅木・谷木は、桁・束・棟木を支えにした梁と見て、掛かる母屋・棟木の端の力を、てこで両側の支えへ渡しました（支えが足の桁だけの時は、全部そこへ）",
    };
    return out;
  }
};
}  // namespace

ColumnAxials columnAxials(const Document& document) {
  return document.kept<ColumnAxials>("post_axials", [&] { return Tracer(document).work(); });
}

}  // namespace sbr::doc
