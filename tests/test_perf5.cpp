// Lane perf5 (docs/lanes/perf5.md): the bodies' cuts, the height limits' measuring and the hidden lines given to the
// drawing set's workers. What is made, and its order, does not depend on how many workers there are, on whether there are
// any, or on whether they fail:
//  - a job is bytes and so is its answer: the answers are the same bytes, in the jobs' order;
//  - the height limits' rows of many parts;
//  - a small framed house on a site: the whole set, sheet by sheet, item by item, the notes too;
//  - the walls' fittings made wall by wall are those made at once.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../src/core/src/DrawHiddenJobs.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BayWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

#ifdef SBR_HLR_WORKER_PATH
const std::string kWorker = SBR_HLR_WORKER_PATH;
#else
const std::string kWorker;
#endif
const std::string kNoSuchWorker = "/no/such/folder/sbr_cli";  // a worker program that never starts

// How the work is shared, while alive.
struct Shared {
  Shared(int threads, const std::string& worker) : before(draw::drawingThreads()) {
    draw::setDrawingThreads(threads);
    draw::setHiddenLineWorker(worker);
  }
  ~Shared() {
    draw::setDrawingThreads(before);
    draw::setHiddenLineWorker(kWorker);
  }
  int before;
};

struct House {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
  void site() {
    const auto outline = ok("create_polygon", {{"points", {{-3000, -3500, 0}, {9000, -3500, 0}, {9000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空"}});
    ok("set_site_north", {{"angle", -12}, {"source", "架空"}, {"checked_on", "2026-11-30"}});
    ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {9000, -3500, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0}, {"source", "架空"}});
    ok("set_height_study", {{"ground_z", 0},
                            {"road", {{"edge_z", 7500.0}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}},
                            {"north_rise_m", 5},
                            {"boundaries", {{{9000, 9000, 0}, {-3000, 9000, 0}}, {{-3000, 9000, 0}, {-3000, -3500, 0}}}}});
  }
};

std::string textOf(const DrawingSet& set, std::size_t i) {
  std::ostringstream o;
  o.precision(17);
  const draw::Sheet& s = set.sheets[i];
  o << "#" << set.numbers[i] << "|" << set.names[i] << "|" << s.paper << "|" << s.scale << "|" << s.title << "\n";
  for (const auto& n : s.notes) o << "note " << n << "\n";
  for (const draw::Item& it : s.items) {
    o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.closed << " " << it.text << " " << it.height << " "
      << it.angle << " " << it.centre.X() << "," << it.centre.Y() << " " << it.radius << " " << it.start << " " << it.sweep;
    for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
    for (const auto& h : it.holes)
      for (const auto& p : h) o << " h" << p.X() << "," << p.Y();
    o << "\n";
  }
  return o.str();
}
std::string differences(const DrawingSet& a, const DrawingSet& b) {
  std::string out;
  if (a.names != b.names || a.numbers != b.numbers) out += "the sheets' order; ";
  for (std::size_t i = 0; i < a.sheets.size() && i < b.sheets.size(); ++i)
    if (textOf(a, i) != textOf(b, i)) out += a.numbers[i] + " " + a.names[i] + "; ";
  if (a.notes != b.notes) out += "the set's notes; ";
  return out;
}

}  // namespace

// Cuts of 24 bodies of very different size (the small ones are done long before the large ones), three to a job.
TEST(Perf5, TheAnswersAreInTheJobsOrderWhoeverWorksThemOut) {
  using namespace draw::detail;
  std::vector<std::string> bodies;
  for (int k = 0; k < 24; ++k) {
    TopoDS_Shape body = BRepPrimAPI_MakeBox(gp_Pnt(100.0 * k, 0, 0), 900 + 10 * k, 700, 2500).Shape();
    if (k % 3 == 0) {
      body = BRepAlgoAPI_Cut(body, BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(100.0 * k + 400, 350, -10), gp::DZ()), 120, 2600).Shape()).Shape();
      body = BRepAlgoAPI_Fuse(body, BRepPrimAPI_MakeSphere(gp_Pnt(100.0 * k + 900, 700, 1200), 300 + 7 * k).Shape()).Shape();
    }
    bodies.push_back(shapeBytes(body));
  }
  CutPlane plane;
  plane.frame = gp_Ax3(gp_Pnt(0, 0, 1100), gp::DZ(), gp::DX());
  plane.deflection = 0.5;
  plane.big = 20000;
  plane.keepDepth = 3000;
  plane.boxOrigin = gp_Pnt(-20000, -20000, 1100 - 3000);
  std::vector<std::string> jobs;
  for (std::size_t k = 0; k < bodies.size(); k += 3) jobs.push_back(cutJob(plane, {bodies[k], bodies[k + 1], bodies[k + 2]}));
  jobs.push_back(cutJob(plane, {"not a body"}));  // fails in the kernel, wherever: told as a body not cut
  jobs.push_back("no such job");                  // not worked out anywhere: ""
  const std::vector<std::string> here = workedOutAll(nullptr, jobs);
  ASSERT_EQ(here.size(), jobs.size());
  for (std::size_t j = 0; j + 2 < jobs.size(); ++j) {
    const auto cuts = cutsIn(here[j]);
    ASSERT_EQ(cuts.size(), 3u);
    for (std::size_t b = 0; b < 3; ++b) {
      ASSERT_TRUE(cuts[b].made);
      EXPECT_FALSE(cuts[b].lines.empty());
      EXPECT_TRUE(cuts[b].part.done);
      // The cut of this very body: its least x is the body's.
      double least = 1e300;
      for (const auto& item : cuts[b].lines)
        for (const auto& p : item.points) least = std::min(least, p.X());
      EXPECT_NEAR(least, 100.0 * static_cast<double>(3 * j + b), 1e-6);
      const BodyCut alone = cutOf(bodies[3 * j + b], plane);  // as a view does it by itself
      EXPECT_EQ(shapeBytes(alone.part.shape), shapeBytes(cuts[b].part.shape));
    }
  }
  const auto bad = cutsIn(here[jobs.size() - 2]);
  ASSERT_EQ(bad.size(), 1u);
  EXPECT_FALSE(bad[0].made);
  EXPECT_EQ(here.back(), "");
  std::vector<std::pair<std::string, int>> pools{{kNoSuchWorker, 3}};
  if (!kWorker.empty())
    for (const int n : {1, 2, 4, 8}) pools.push_back({kWorker, n});
  for (const auto& [worker, n] : pools) {
    WorkerPool pool(worker, n);
    ASSERT_TRUE(pool.usable());
    for (int round = 0; round < 2; ++round) {
      const auto there = workedOutAll(&pool, jobs);
      ASSERT_EQ(there.size(), here.size());
      for (std::size_t j = 0; j < here.size(); ++j) EXPECT_TRUE(there[j] == here[j]) << "job " << j << " by " << n << " of " << worker;
    }
    // One given and left (its asker gone): the pool ends without it.
    (void)pool.submit(jobs.front());
  }
}

// The parts of a site against the combined limits: the rows as measured one after another, in their order; and the
// failure, the first part's that cannot be measured.
TEST(Perf5, HeightRowsAreTheSameByTheWorkers) {
  House h;
  h.site();
  std::vector<std::string> ids;
  for (int k = 0; k < 14; ++k)
    ids.push_back(h.ok("create_box", {{"origin", {-2900 + 800 * k, -3400 + 700 * k, 0}}, {"width", 900 + 100 * (k % 4)}, {"depth", 2500 - 90 * k}, {"height", 3000 + 700 * k}})["id"]);
  const auto study = savedHeightStudy(h.m.document());
  ASSERT_TRUE(study);
  const auto rowsBy = [&](int threads, const std::string& worker, const std::vector<std::string>& parts) {
    Shared shared(threads, worker);
    draw::ViewReplay kept(draw::newViewCache(), "perf5", &h.m.document());  // as the drawing set measures them
    const auto compared = compareCombinedHeight(h.m.document(), *study, parts);
    if (!compared) return "failed: " + compared.error();
    std::ostringstream o;
    o.precision(17);
    for (const auto& r : compared->rows)
      o << r.id << "|" << r.name << "|" << r.state << "|" << (r.excessMm ? *r.excessMm : -1e9) << "|" << r.needsReview << "|"
        << (r.controllingSource ? static_cast<int>(*r.controllingSource) : -1) << "\n";
    return o.str();
  };
  const std::string one = rowsBy(1, "", ids);
  EXPECT_EQ(std::count(one.begin(), one.end(), '\n'), 14) << one;
  EXPECT_NE(one.find("超過"), std::string::npos) << one;
  for (const int n : {2, 4, 8}) EXPECT_EQ(rowsBy(n, kWorker, ids), one) << n;
  EXPECT_EQ(rowsBy(4, kNoSuchWorker, ids), one);
  const auto alone = compareCombinedHeight(h.m.document(), *study, ids);  // no drawing set: in this process
  ASSERT_TRUE(alone);
  EXPECT_EQ(alone->rows.size(), ids.size());
  std::vector<std::string> wrong = ids;
  wrong.push_back(h.ok("create_line", {{"points", {{0, 0, 0}, {1000, 0, 0}, {1000, 500, 0}}}})["id"]);
  const std::string failed = rowsBy(1, "", wrong);
  EXPECT_EQ(failed.rfind("failed: ", 0), 0u) << failed;
  EXPECT_EQ(rowsBy(4, kWorker, wrong), failed);
}

// A framed house with openings, a site, a height study and a wall calculation (its 見付面積算定図 and 軸組図 made ahead).
TEST(Perf5, TheSetIsTheSameHoweverManyWorkOnIt) {
  House h;
  h.ok("generate_frame", {{"system", "timber"}, {"recipe", "post_beam_2storey"},
                          {"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"module", 910}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}}},
                          {"preview", false}, {"expected_revision", h.m.history().revision()}});
  const auto walls = h.ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 600}});
  const auto wall = walls["ids"].is_array() ? walls["ids"] : json::array({walls["id"]});
  h.ok("place_openings", {{"host", wall[0]}, {"face_normal", {0, -1, 0}}, {"at", {2275, 0, 1600.0}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"type", "sliding"}});
  h.ok("create_room", {{"at", {2700, 1800}}, {"base", 600}, {"name", "居間"}});
  h.ok("create_roof", {{"outline", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}}}, {"kind", "gable"}, {"height", 6200}, {"pitch", 4}, {"eave", 600}});
  h.site();
  h.ok("set_wall_calculation",
       {{"inputs", {{"height_m", 7.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "架空"},
                    {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 80}, {"wind_x_m2", 15}, {"wind_y_m2", 20}, {"walls_complete", false}}}}}}});
  struct Made {
    DrawingSet set;
    draw::DrawingsKept counts;
  };
  const auto by = [&](int threads, const std::string& worker, bool nothingKept = false) {
    Shared shared(threads, worker);
    DrawingSetSpec spec;
    spec.title.date = "2026-12-24";
    if (nothingKept) spec.nothingKept = true;
    else spec.cache = newDrawingSetCache();
    const auto made = drawingSet(h.m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return Made{made ? *made : DrawingSet{}, nothingKept ? draw::DrawingsKept{} : drawingSetKept(spec.cache, h.m.document(), spec)};
  };
  const std::string model = serializeDocument(h.m.document());
  const Made one = by(1, "");
  const auto has = [&](const std::string& words) {
    return std::any_of(one.set.names.begin(), one.set.names.end(), [&](const auto& n) { return n.find(words) != std::string::npos; });
  };
  EXPECT_TRUE(has("軸組図"));
  EXPECT_TRUE(has("見付面積算定図"));
  EXPECT_GT(one.counts.cutsMade, 0);
  for (const auto& [threads, worker] : std::vector<std::pair<int, std::string>>{{2, kWorker}, {4, kWorker}, {8, kWorker}, {4, ""}, {4, kNoSuchWorker}}) {
    const Made many = by(threads, worker);
    EXPECT_EQ(differences(many.set, one.set), "") << threads << " with '" << worker << "'";
    // Nothing drawn ahead that is not used: no more views, cuts or hidden lines than one after another.
    EXPECT_EQ(many.counts.viewsMade, one.counts.viewsMade) << threads << " with '" << worker << "'";
    EXPECT_EQ(many.counts.hiddenLinesMade, one.counts.hiddenLinesMade) << threads << " with '" << worker << "'";
    EXPECT_EQ(many.counts.cutsMade, one.counts.cutsMade) << threads << " with '" << worker << "'";
  }
  EXPECT_EQ(differences(by(1, "", true).set, one.set), "") << "afresh";
  EXPECT_EQ(differences(by(4, kWorker, true).set, one.set), "") << "afresh, on several";
  EXPECT_EQ(serializeDocument(h.m.document()), model) << "the model's shapes are not changed by drawing them";
}

// makeView makes the fittings wall by wall (each wall's once for the set): the bay windows' first, then each wall's in the
// document's order, as fittingSolids gives those of all the walls at once.
TEST(Perf5, FittingsWallByWallAreThoseMadeAtOnce) {
  House h;
  const auto made = h.ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 0}});
  const json walls = made["ids"];
  ASSERT_EQ(walls.size(), 4u);
  h.ok("place_openings", {{"host", walls[0]}, {"face_normal", {0, -1, 0}}, {"at", {1500, 0, 1300}}, {"width", 1650}, {"height", 1100}, {"sill", 800}, {"type", "sliding"}});
  h.ok("place_openings", {{"host", walls[1]}, {"face_normal", {1, 0, 0}}, {"at", {5460, 1800, 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}, {"type", "door"}});
  h.ok("place_openings", {{"host", walls[2]}, {"face_normal", {0, 1, 0}}, {"at", {2000, 3640, 1300}}, {"width", 1650}, {"height", 1100}, {"sill", 800}, {"type", "sliding"}});
  h.ok("make_bay_window", {{"at", {1500, 0}}, {"z", 1300}, {"shape", "box"}, {"depth", 400}});
  const Document& d = h.m.document();
  std::set<std::string> hosts;
  for (const auto& w : walls) hosts.insert(w.get<std::string>());
  for (const draw::FittingUse catalogue : {draw::FittingUse::Screen, draw::FittingUse::Drawing, draw::FittingUse::MiddleDrawing, draw::FittingUse::SmallDrawing}) {
    const auto textOfAll = [&](const std::vector<draw::FittingSolid>& solids, std::size_t from) {
      std::vector<std::string> out;
      for (std::size_t k = from; k < solids.size(); ++k) out.push_back(draw::detail::shapeBytes(solids[k].shape));
      return out;
    };
    const auto atOnce = textOfAll(draw::fittingSolids(d, &hosts, catalogue), 0);
    std::vector<std::string> byWall;
    for (const auto& f : bayWindowFittings(d, &hosts, catalogue)) byWall.push_back(draw::detail::shapeBytes(f.shape));
    EXPECT_FALSE(byWall.empty()) << "the bay window's";
    for (const Object& o : d.objects()) {
      if (!hosts.count(o.id) || !o.attributes.count("opening_fittings")) continue;
      const std::set<std::string> alone{o.id};
      const auto its = textOfAll(draw::fittingSolids(d, &alone, catalogue), bayWindowFittings(d, &alone, catalogue).size());
      EXPECT_FALSE(its.empty());
      byWall.insert(byWall.end(), its.begin(), its.end());
    }
    EXPECT_GE(atOnce.size(), catalogue == draw::FittingUse::SmallDrawing ? 1u : 5u);  // lane sashmodel1: a small scale has the outline alone
    EXPECT_TRUE(byWall == atOnce) << byWall.size() << " and " << atOnce.size();
  }
}
