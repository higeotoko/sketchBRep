// Lane wallmove (docs/lanes/wallmove.md): a wall moved makes the walls, roofs, corners and skirts that follow it once,
// not stage after stage, and what it makes is what the stages made one after another:
//  1. the law's results, areas and verdicts (as they are shown, rounded) the same;
//  2. every line and letter of the drawing set within 0.01 mm;
//  3. every shape's points within 1e-6 mm.
// Checked on a house made here whose walls just touch a lean-to roof (the borders of each decision), and, for the
// record, on copies of the examples (SBR_WALLMOVE_FILES="a.sbr;b.sbr"; skipped otherwise).
#include <gtest/gtest.h>

#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

double seconds(const std::chrono::steady_clock::time_point& since) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

struct Model {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
};

// ---- 3. the shapes: every object's points (world), within 1e-6 mm --------------------------------------------------

struct Points {
  std::map<ObjectId, std::vector<gp_Pnt>> of;
  std::map<ObjectId, std::string> name;
};

Points pointsOf(const Document& d) {
  Points out;
  for (const Object& o : d.objects()) {
    out.name[o.id] = o.name;
    std::vector<gp_Pnt>& ps = out.of[o.id];
    if (o.shape.IsNull()) continue;
    const gp_Trsf world = d.worldTransform(o);
    TopTools_IndexedMapOfShape vertices;
    TopExp::MapShapes(o.shape, TopAbs_VERTEX, vertices);
    for (int i = 1; i <= vertices.Extent(); ++i) ps.push_back(BRep_Tool::Pnt(TopoDS::Vertex(vertices(i))).Transformed(world));
  }
  return out;
}

// "" when the two are the same within `tol`; else what differs (the first few). Points in another order: compared
// sorted (the same points, found in another order, are the same shape's points).
std::string pointDifferences(const Points& a, const Points& b, double tol, double* largest = nullptr) {
  std::ostringstream o;
  int n = 0;
  double worst = 0.0;
  if (a.of.size() != b.of.size()) o << a.of.size() << " objects, not " << b.of.size() << "; ";
  // Objects made anew in an edit (a balcony following its wall, a wall split) have new ids, drawn at random: those
  // found in one only are matched by their names.
  std::map<std::string, std::vector<ObjectId>> onlyInB;
  for (const auto& [id, pb] : b.of)
    if (!a.of.count(id)) onlyInB[b.name.at(id)].push_back(id);
  for (const auto& [id, pa] : a.of) {
    auto it = b.of.find(id);
    if (it == b.of.end()) {
      auto& named = onlyInB[a.name.at(id)];
      if (named.size() == 1) it = b.of.find(named.front());
    }
    if (it == b.of.end()) {
      if (n++ < 5) o << a.name.at(id) << " only in one; ";
      continue;
    }
    const auto& pb = it->second;
    if (pa.size() != pb.size()) {
      if (n++ < 5) o << a.name.at(id) << ": " << pa.size() << " points, not " << pb.size() << "; ";
      continue;
    }
    double d = 0.0;
    for (std::size_t i = 0; i < pa.size(); ++i) d = std::max(d, pa[i].Distance(pb[i]));
    if (d > tol) {
      auto sorted = [](std::vector<gp_Pnt> v) {
        std::sort(v.begin(), v.end(), [](const gp_Pnt& p, const gp_Pnt& q) {
          if (std::abs(p.X() - q.X()) > 1e-4) return p.X() < q.X();
          if (std::abs(p.Y() - q.Y()) > 1e-4) return p.Y() < q.Y();
          return p.Z() < q.Z();
        });
        return v;
      };
      const auto sa = sorted(pa), sb = sorted(pb);
      d = 0.0;
      for (std::size_t i = 0; i < sa.size(); ++i) d = std::max(d, sa[i].Distance(sb[i]));
    }
    worst = std::max(worst, d);
    if (d > tol && n++ < 5) o << a.name.at(id) << ": " << d << " mm; ";
  }
  if (largest) *largest = worst;
  return o.str();
}

// ---- 2. the drawing set: every line and letter within 0.01 mm ------------------------------------------------------

std::string drawingDifferences(const DrawingSet& a, const DrawingSet& b, double tol, double* largest = nullptr) {
  std::ostringstream o;
  double worst = 0.0;
  int n = 0;
  auto note = [&](const std::string& s) {
    if (n++ < 8) o << s << "; ";
  };
  if (a.sheets.size() != b.sheets.size()) note(std::to_string(a.sheets.size()) + " sheets, not " + std::to_string(b.sheets.size()));
  if (a.notes != b.notes) note("the set's notes");
  for (std::size_t i = 0; i < a.sheets.size() && i < b.sheets.size(); ++i) {
    const draw::Sheet &s = a.sheets[i], &t = b.sheets[i];
    const std::string where = a.numbers[i] + " " + a.names[i];
    if (a.names[i] != b.names[i] || s.paper != t.paper || s.scale != t.scale || s.title != t.title || s.notes != t.notes ||
        s.overflows != t.overflows || s.hatchPatterns != t.hatchPatterns || s.symbols != t.symbols) {
      note(where + ": the sheet's own");
      continue;
    }
    if (s.items.size() != t.items.size()) {
      note(where + ": " + std::to_string(s.items.size()) + " items, not " + std::to_string(t.items.size()));
      continue;
    }
    for (std::size_t k = 0; k < s.items.size(); ++k) {
      const draw::Item &x = s.items[k], &y = t.items[k];
      double d = 0.0;
      bool same = x.kind == y.kind && x.pen == y.pen && x.closed == y.closed && x.text == y.text && x.hAlign == y.hAlign &&
                  x.vAlign == y.vAlign && x.labelKey == y.labelKey && x.labelLine == y.labelLine && x.byHand == y.byHand &&
                  x.rgb == y.rgb && x.dash == y.dash && x.legend == y.legend && x.aside == y.aside &&
                  x.points.size() == y.points.size() && x.holes.size() == y.holes.size() &&
                  x.imageWidth == y.imageWidth && x.imageHeight == y.imageHeight;
      if (same) {
        d = std::max({d, std::abs(x.height - y.height), std::abs(x.angle - y.angle), std::abs(x.width - y.width),
                      x.centre.Distance(y.centre), std::abs(x.radius - y.radius), std::abs(x.start - y.start),
                      std::abs(x.sweep - y.sweep), x.labelAnchor.Distance(y.labelAnchor)});
        for (std::size_t p = 0; p < x.points.size(); ++p) d = std::max(d, x.points[p].Distance(y.points[p]));
        for (std::size_t h = 0; h < x.holes.size() && same; ++h) {
          same = x.holes[h].size() == y.holes[h].size();
          for (std::size_t p = 0; same && p < x.holes[h].size(); ++p) d = std::max(d, x.holes[h][p].Distance(y.holes[h][p]));
        }
      }
      if (!same) {
        note(where + ": item " + std::to_string(k) + " (" + x.text + " / " + y.text + ")");
        break;
      }
      worst = std::max(worst, d);
      if (d > tol) {
        note(where + ": item " + std::to_string(k) + " off by " + std::to_string(d) + " mm");
        break;
      }
    }
  }
  if (largest) *largest = worst;
  return o.str();
}

DrawingSet drawingSetOf(const Document& d) {
  DrawingSetSpec spec;
  spec.title.date = "2026-12-15";
  const auto s = drawingSet(d, spec);
  EXPECT_TRUE(s) << s.error();
  return s ? *s : DrawingSet{};
}

// ---- 1. the law: results, areas and verdicts as shown --------------------------------------------------------------

// Numbers rounded to what is shown (0.01 at most; the texts carry their own rounding). Object ids (drawn at random
// for an object made anew, as a balcony that follows its wall) are not the law's: written "<id>".
json rounded(const json& j) {
  if (j.is_number_float()) return std::round(j.get<double>() * 100.0) / 100.0;
  if (j.is_string()) {
    static const std::regex id("[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}");
    return std::regex_replace(j.get<std::string>(), id, "<id>");
  }
  if (j.is_array()) {
    json out = json::array();
    for (const json& e : j) out.push_back(rounded(e));
    return out;
  }
  if (j.is_object()) {
    json out = json::object();
    for (auto it = j.begin(); it != j.end(); ++it) out[it.key()] = rounded(it.value());
    return out;
  }
  return j;
}

json lawOf(Model& x) {
  json out = json::object();
  for (int stage = 1; stage <= 12; ++stage) out["permit_checks " + std::to_string(stage)] = rounded(x.run("permit_checks", {{"stage", stage}}));
  for (const char* c : {"area_table", "check_wall_quantity", "room_schedule", "check_structure"}) out[c] = rounded(x.run(c));
  return out;
}

std::string lawDifferences(const json& a, const json& b) {
  std::string out;
  for (auto it = a.begin(); it != a.end(); ++it)
    if (!b.contains(it.key()) || b[it.key()] != it.value()) out += it.key() + "; ";
  return out;
}

// ---- the two ways ----------------------------------------------------------------------------------------------------

// Serialises the model through `way` (true: made once, the new way; false: stage after stage, as before).
struct Way {
  explicit Way(bool once) : before(Modeler::batchedWallRebuilds()) { Modeler::setBatchedWallRebuilds(once); }
  ~Way() { Modeler::setBatchedWallRebuilds(before); }
  bool before;
};

}  // namespace

// Measurement and comparison on copies of the examples (SBR_WALLMOVE_FILES="a.sbr;b.sbr"; skipped otherwise).
// SBR_WALLMOVE_WALLS: how many walls each (default 6: those standing up to a roof first); SBR_WALLMOVE_SETS: after
// which moves the drawing set and the law are compared too ("first", the default; "all"; "0": none, shapes only).
TEST(WallMove, Examples) {
  const char* files = std::getenv("SBR_WALLMOVE_FILES");
  if (!files) GTEST_SKIP() << "SBR_WALLMOVE_FILES not given (measurement only)";
  const char* wallsGiven = std::getenv("SBR_WALLMOVE_WALLS");
  const int wallCount = wallsGiven ? std::atoi(wallsGiven) : 6;
  const char* setsGiven = std::getenv("SBR_WALLMOVE_SETS");
  const std::string sets = setsGiven ? setsGiven : "first";
  std::stringstream in(files);
  std::string path;
  while (std::getline(in, path, ';')) {
    Model old, now;
    {
      Way w(false);
      old.ok("open", {{"path", path}});
    }
    {
      Way w(true);
      now.ok("open", {{"path", path}});
    }
    // Walls up to a roof first (they make every stage work), then the rest, in the file's order.
    std::vector<std::pair<ObjectId, std::string>> walls;
    for (int pass = 0; pass < 2; ++pass)
      for (const Object& o : old.m.document().objects()) {
        const auto k = o.attributes.find("kind");
        if (k == o.attributes.end() || k->second != "wall" || o.locked || o.shape.IsNull()) continue;
        if ((pass == 0) != (o.attributes.count("top_roof") > 0)) continue;
        walls.emplace_back(o.id, o.name);
      }
    // SBR_WALLMOVE_ONLY="Wall 5,Wall 9": those walls only.
    if (const char* only = std::getenv("SBR_WALLMOVE_ONLY")) {
      const std::string names = std::string(",") + only + ",";
      std::vector<std::pair<ObjectId, std::string>> kept;
      for (const auto& w : walls)
        if (names.find("," + w.second + ",") != std::string::npos) kept.push_back(w);
      walls = kept;
    }
    if (static_cast<int>(walls.size()) > wallCount) walls.resize(static_cast<std::size_t>(wallCount));
    double tOld = 0, tNew = 0;
    for (const auto& [id, name] : walls) {
      // Across its line, 10 mm (the wall's own frame: its first axis along).
      const Object* o = old.m.document().find(id);
      const gp_Dir along = gp::DX().Transformed(old.m.document().worldTransform(*o));
      gp_Vec across(-along.Y(), along.X(), 0);
      if (across.Magnitude() < 1e-6) across = gp_Vec(10, 0, 0);
      across.Normalize();
      across *= 10.0;
      const json vector = {across.X(), across.Y(), 0.0};
      double a = 0, b = 0;
      {
        Way w(false);
        const auto t0 = std::chrono::steady_clock::now();
        old.ok("move", {{"ids", {id}}, {"vector", vector}});
        a = seconds(t0);
      }
      {
        Way w(true);
        const auto t0 = std::chrono::steady_clock::now();
        now.ok("move", {{"ids", {id}}, {"vector", vector}});
        b = seconds(t0);
      }
      tOld += a;
      tNew += b;
      double worst = 0.0;
      const std::string shapes = pointDifferences(pointsOf(old.m.document()), pointsOf(now.m.document()), 1e-6, &worst);
      EXPECT_EQ(shapes, "") << path << " " << name << ": the shapes";
      std::fprintf(stderr, "WM|%s|%s|before %.2f s|after %.2f s|shapes %s (largest %.2e mm)\n", path.c_str(), name.c_str(), a, b,
                   shapes.empty() ? "the same" : "DIFFER", worst);
      if (sets == "all" || (sets == "first" && &id == &walls.front().first)) {
        double drawn = 0.0;
        const std::string sheets = drawingDifferences(drawingSetOf(old.m.document()), drawingSetOf(now.m.document()), 0.01, &drawn);
        EXPECT_EQ(sheets, "") << path << " " << name << ": the drawing set";
        const json lawOld = lawOf(old), lawNow = lawOf(now);
        const std::string law = lawDifferences(lawOld, lawNow);
        if (const char* dump = std::getenv("SBR_WALLMOVE_DUMP"); dump && !law.empty()) {
          std::ofstream(std::string(dump) + "/law_before.json", std::ios::binary) << lawOld.dump(1);
          std::ofstream(std::string(dump) + "/law_after.json", std::ios::binary) << lawNow.dump(1);
        }
        EXPECT_EQ(law, "") << path << " " << name << ": the law";
        std::fprintf(stderr, "WM|%s|%s|drawing set %s (largest %.2e mm)|law %s\n", path.c_str(), name.c_str(),
                     sheets.empty() ? "the same" : sheets.c_str(), drawn, law.empty() ? "the same" : law.c_str());
      }
      {
        Way w(false);
        old.ok("undo");
      }
      {
        Way w(true);
        now.ok("undo");
      }
    }
    std::fprintf(stderr, "WM|%s|%zu walls|before %.2f s|after %.2f s\n", path.c_str(), walls.size(), tOld, tNew);
  }
}

namespace {

// A house of two storeys whose walls just touch its roofs: a ground floor 10920 x 7280; an upper storey over its west
// 7280 (walls `upperBase` up, 2700 high) under a gable roof the upper walls stand up to; a lean-to (片流れ, falling east,
// no eaves) over the ground floor cut by the upper storey, the ground floor's walls east of the upper storey standing up
// to it, the lean-to's east edge on the east wall's outer face. Every wall mitred at its corners.
struct Borderline {
  Model x;
  std::string upperEast, groundEast, groundNorthEast, leanTo;
  explicit Borderline(double upperBase) {
    const double t = 120, h = t / 2;
    auto wall = [&](std::vector<std::array<double, 2>> pts, double base, double height) {
      json points = json::array();
      for (const auto& p : pts) points.push_back({p[0], p[1]});
      return x.ok("create_wall", {{"points", points}, {"thickness", t}, {"height", height}, {"base", base}})["ids"];
    };
    // Ground floor: the west part (under the upper storey) and the east part (under the lean-to), in walls of their own.
    std::vector<std::string> ground, upper;
    for (const json& id : wall({{7280, 0}, {0, 0}, {0, 7280}, {7280, 7280}}, 0, 2900)) ground.push_back(id);
    const json east = wall({{7280, 7280}, {10920, 7280}, {10920, 0}, {7280, 0}}, 0, 2900);
    for (const json& id : east) ground.push_back(id);
    groundEast = east[1];
    groundNorthEast = east[0];
    const json up = wall({{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}, {0, 0}}, upperBase, 2700);
    for (const json& id : up) upper.push_back(id);
    upperEast = up[1];
    x.ok("mitre_wall_corners", {{"ids", ground}, {"on", true}});
    x.ok("mitre_wall_corners", {{"ids", upper}, {"on", true}});
    const std::string top = x.ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}}}, {"kind", "gable"},
                                                 {"height", upperBase + 2700}, {"pitch", 4}})["id"];
    x.ok("fit_walls_to_roof", {{"roof", top}, {"walls", upper}});
    leanTo = x.ok("create_roof", {{"outline", {{0, -h}, {10920 + h, -h}, {10920 + h, 7280 + h}, {0, 7280 + h}}}, {"kind", "shed"},
                                  {"height", 2900}, {"pitch", 2}, {"eave", 0}, {"gable_eave", 0}, {"fall", {1, 0}},
                                  {"cut_by_upper_storey", true}})["id"];
    x.ok("fit_walls_to_roof", {{"roof", leanTo}, {"walls", east}});
  }
  // The house `made` was saved to `path`, opened again (the same objects, the same ids).
  Borderline(const Borderline& made, const std::string& path)
      : upperEast(made.upperEast), groundEast(made.groundEast), groundNorthEast(made.groundNorthEast), leanTo(made.leanTo) {
    x.ok("open", {{"path", path}});
  }
  double top(const std::string& id) { return x.m.document().worldBounds(*x.m.document().find(id)).CornerMax().Z(); }
};

// The two ways after the same edit on two such houses: the shapes (3), the law (1) and, when `drawings`, the drawing set (2).
void compareWays(Borderline& old, Borderline& now, const std::string& what, bool drawings) {
  double worst = 0.0;
  EXPECT_EQ(pointDifferences(pointsOf(old.x.m.document()), pointsOf(now.x.m.document()), 1e-6, &worst), "") << what << ": the shapes";
  json lawOld = json::object(), lawNow = json::object();
  for (const char* c : {"area_table", "check_wall_quantity", "list_wall_bays", "roof_info"}) {
    const json args = std::string(c) == "roof_info" ? json{{"id", old.leanTo}} : json::object();
    lawOld[c] = rounded(old.x.run(c, args));
    lawNow[c] = rounded(now.x.run(c, args));
  }
  EXPECT_EQ(lawDifferences(lawOld, lawNow), "") << what << ": the law";
  if (drawings)
    EXPECT_EQ(drawingDifferences(drawingSetOf(old.x.m.document()), drawingSetOf(now.x.m.document()), 0.01), "") << what << ": the drawing set";
}

}  // namespace

// The house above, the walls moved across the borders of what the stages decide; each move made both ways on two copies
// of the house, and what they make compared.
TEST(WallMove, AtTheBordersTheWallsAreMadeAsStageAfterStage) {
  // Where the ground floor's wall under the lean-to tops out (it reaches the lean-to's high side, at the upper storey).
  double reach = 0.0;
  {
    Way w(false);
    Borderline probe(2900);
    reach = probe.top(probe.groundNorthEast);
  }
  ASSERT_GT(reach, 2900 + 100) << "the ground floor's wall stands up to the lean-to at the upper storey";
  // The upper storey's walls stood so that they share 3 mm of their height with that wall: moving the upper storey's
  // east wall east cuts the lean-to shorter, its high side 0.2 mm lower a mm (pitch 2/10): at 10 mm the two walls share
  // 1 mm (the line between one storey and two), past it they are told to be on two storeys, in the stages after the
  // lean-to is cut again.
  const double base = reach - 1.0 - 2.0;
  const std::string path = (std::filesystem::temp_directory_path() / "sbr_wallmove_borderline.sbr").string();
  Borderline made(base);
  made.x.ok("save", {{"replace", true}, {"path", path}});
  Borderline old(made, path), now(made, path);
  std::filesystem::remove(path);
  {
    Way w(false);
    ASSERT_NEAR(old.top(old.groundNorthEast) - base, 3.0, 1e-3);
  }
  struct Move {
    std::string Borderline::*wall;
    std::array<double, 3> by;
    bool drawings;
    const char* what;
  };
  const std::vector<Move> moves = {
      {&Borderline::upperEast, {20, 0, 0}, true, "the upper storey's east wall 20 mm east (the shared height crosses 1 mm)"},
      {&Borderline::upperEast, {10, 0, 0}, false, "10 mm east (shares 1 mm: on the line)"},
      {&Borderline::upperEast, {10 + 5e-4, 0, 0}, false, "10.0005 mm east (just under 1 mm)"},
      {&Borderline::upperEast, {10 - 5e-4, 0, 0}, false, "9.9995 mm east (just over 1 mm)"},
      {&Borderline::upperEast, {1, 0, 0}, false, "1 mm east (far from the line)"},
      {&Borderline::upperEast, {-10, 0, 0}, false, "10 mm west"},
      {&Borderline::groundEast, {1e-4, 0, 0}, false, "the ground floor's east wall 0.0001 mm out past the lean-to's edge"},
      {&Borderline::groundEast, {-1e-4, 0, 0}, false, "0.0001 mm in under the lean-to"},
      {&Borderline::groundEast, {-300, 0, 0}, true, "300 mm in"},
      {&Borderline::groundNorthEast, {0, 10, 0}, false, "the ground floor's north wall under the lean-to 10 mm north"},
  };
  int redone = 0;
  for (const Move& mv : moves) {
    const json by = {mv.by[0], mv.by[1], mv.by[2]};
    {
      Way w(false);
      old.x.ok("move", {{"ids", {old.*mv.wall}}, {"vector", by}});
    }
    const long long before = Modeler::batchedWallsRedone();
    {
      Way w(true);
      now.x.ok("move", {{"ids", {now.*mv.wall}}, {"vector", by}});
    }
    const long long again = Modeler::batchedWallsRedone() - before;
    redone += again > 0 ? 1 : 0;
    std::fprintf(stderr, "WMB|%s|batches done again stage after stage: %lld\n", mv.what, again);
    compareWays(old, now, mv.what, mv.drawings);
    {
      Way w(false);
      old.x.ok("undo");
    }
    {
      Way w(true);
      now.x.ok("undo");
    }
    compareWays(old, now, std::string(mv.what) + ", undone", false);
  }
  // The guard was asked: at least the moves onto the line were done again stage after stage.
  EXPECT_GT(redone, 0);
}

// The same house with its upper storey 200 mm lower than the line (the walls share some 200 mm of height, far from
// 1 mm): the walls are made once (no batch done again), and make what the stages made.
TEST(WallMove, AwayFromTheBordersTheWallsAreMadeOnce) {
  double reach = 0.0;
  {
    Way w(false);
    Borderline probe(2900);
    reach = probe.top(probe.groundNorthEast);
  }
  const std::string path = (std::filesystem::temp_directory_path() / "sbr_wallmove_away.sbr").string();
  Borderline made(reach - 1.0 - 200.0);
  made.x.ok("save", {{"replace", true}, {"path", path}});
  Borderline old(made, path), now(made, path);
  std::filesystem::remove(path);
  for (const auto& [wall, by] : std::vector<std::pair<std::string Borderline::*, std::array<double, 3>>>{
           {&Borderline::upperEast, {10, 0, 0}}, {&Borderline::upperEast, {-10, 0, 0}}, {&Borderline::groundEast, {-300, 0, 0}}}) {
    const json v = {by[0], by[1], by[2]};
    {
      Way w(false);
      old.x.ok("move", {{"ids", {old.*wall}}, {"vector", v}});
    }
    const long long before = Modeler::batchedWallsRedone();
    {
      Way w(true);
      now.x.ok("move", {{"ids", {now.*wall}}, {"vector", v}});
    }
    EXPECT_EQ(Modeler::batchedWallsRedone(), before) << v.dump() << ": made once";
    compareWays(old, now, "moved " + v.dump(), false);
    {
      Way w(false);
      old.x.ok("undo");
    }
    {
      Way w(true);
      now.x.ok("undo");
    }
  }
}
