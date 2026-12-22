// Lane perfdrawings3 (docs/lanes/perfdrawings3.md): the hidden lines of the drawing set worked out on several cores at
// once, and what is drawn the same as when they are worked out one after another.
//  - HlrThreads: OCCT's hidden line removal (HLRBRep_Algo) run on many threads at once, each on copies of its own, gives
//    what it gives on one thread (the trial asked for before anything is put on threads; docs/lanes/perfdrawings2.md §8-2).
//  - A small house: the drawing set with the hidden lines on threads is the set made on one thread, sheet by sheet, item
//    by item; and so through a change (a beam moved) made with the cache.
//  - Measurement (SBR_PERFDRAWINGS3_FILES="a.sbr;b.sbr", copies of the examples): the seconds of the whole set on one
//    thread and on all, and of the set made again after a beam moved; every sheet compared.
#include <gtest/gtest.h>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepFilletAPI_MakeFillet.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCone.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepPrimAPI_MakeTorus.hxx>
#include <BRep_Builder.hxx>
#include <GCPnts_QuasiUniformDeflection.hxx>
#include <HLRAlgo_Projector.hxx>
#include <HLRBRep_Algo.hxx>
#include <HLRBRep_HLRToShape.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Ax2.hxx>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <mutex>
#include <thread>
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

// Bodies with curved faces, holes and fillets, fused and cut: the kinds of faces the hidden lines meet in a house.
TopoDS_Shape trialBodies() {
  TopoDS_Shape box = BRepPrimAPI_MakeBox(gp_Pnt(0, 0, 0), 4000, 3000, 2500).Shape();
  BRepFilletAPI_MakeFillet fillet(box);
  for (TopExp_Explorer e(box, TopAbs_EDGE); e.More(); e.Next()) fillet.Add(120, TopoDS::Edge(e.Current()));
  const TopoDS_Shape rounded = fillet.Shape();
  const TopoDS_Shape hole = BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(2000, 1500, -100), gp::DZ()), 600, 2800).Shape();
  const TopoDS_Shape holed = BRepAlgoAPI_Cut(rounded, hole).Shape();
  const TopoDS_Shape ball = BRepPrimAPI_MakeSphere(gp_Pnt(4000, 3000, 2500), 900).Shape();
  const TopoDS_Shape fused = BRepAlgoAPI_Fuse(holed, ball).Shape();
  BRep_Builder b;
  TopoDS_Compound all;
  b.MakeCompound(all);
  b.Add(all, fused);
  b.Add(all, BRepPrimAPI_MakeTorus(gp_Ax2(gp_Pnt(-1500, 1500, 1200), gp::DX()), 800, 200).Shape());
  b.Add(all, BRepPrimAPI_MakeCone(gp_Ax2(gp_Pnt(6000, 500, 0), gp::DZ()), 700, 100, 2600).Shape());
  for (int k = 0; k < 6; ++k)
    b.Add(all, BRepPrimAPI_MakeBox(gp_Pnt(-3000 + 1300.0 * k, -2500, 0), 900, 300 + 40.0 * k, 2000 + 100.0 * k).Shape());
  return all;
}

// The hidden lines of `shape` seen along `toward`, as text (each edge's ends and points along it). With `updateLock`,
// the bodies are read in (Update) one at a time, as the drawings do (Drawing.cpp, hiddenLinesOf).
std::string hiddenLinesText(const TopoDS_Shape& shape, const gp_Dir& toward, std::mutex* updateLock) {
  Handle(HLRBRep_Algo) hlr = new HLRBRep_Algo();
  {
    std::unique_lock<std::mutex> l;
    if (updateLock) l = std::unique_lock<std::mutex>(*updateLock);
    hlr->Add(shape);
    const gp_Dir x = std::abs(toward.Z()) > 0.9 ? gp::DX() : gp::DZ().Crossed(toward);
    hlr->Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(1000, 1000, 1000), toward, x)));
    hlr->Update();
  }
  hlr->Hide();
  HLRBRep_HLRToShape out(hlr);
  std::ostringstream o;
  o.precision(17);
  int part = 0;
  for (const TopoDS_Shape& s : {out.VCompound(), out.OutLineVCompound(), out.HCompound(), out.OutLineHCompound()}) {
    o << "part " << part++ << "\n";
    if (s.IsNull()) continue;
    for (TopExp_Explorer e(s, TopAbs_EDGE); e.More(); e.Next()) {
      BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
      GCPnts_QuasiUniformDeflection points(c, 0.5, c.FirstParameter(), c.LastParameter());
      o << static_cast<int>(c.GetType());
      if (points.IsDone())
        for (int k = 1; k <= points.NbPoints(); ++k) o << " " << points.Value(k).X() << "," << points.Value(k).Y() << "," << points.Value(k).Z();
      o << "\n";
    }
  }
  return o.str();
}

std::vector<gp_Dir> trialDirections() {
  return {gp_Dir(0, -1, 0), gp_Dir(1, 0, 0),  gp_Dir(0, 1, 0),   gp_Dir(-1, 0, 0), gp_Dir(0, 0, 1),
          gp_Dir(1, -1, 0.5), gp_Dir(-1, -2, 1), gp_Dir(0.3, 1, -0.4), gp_Dir(1, 1, 1), gp_Dir(-2, 1, 0.2)};
}

}  // namespace

TEST(PerfDrawings3, HlrThreads) {
  const TopoDS_Shape model = trialBodies();
  const std::vector<gp_Dir> dirs = trialDirections();
  // On one thread, each on its own copy (as the drawings do).
  std::vector<std::string> one;
  for (const gp_Dir& d : dirs) one.push_back(hiddenLinesText(BRepBuilderAPI_Copy(model, true, false).Shape(), d, nullptr));
  for (const std::string& s : one) ASSERT_GT(s.size(), 100u);
  // Again, on fresh copies, and on one other thread alone: the same, to the last digit.
  for (std::size_t k = 0; k < dirs.size(); ++k)
    EXPECT_EQ(hiddenLinesText(BRepBuilderAPI_Copy(model, true, false).Shape(), dirs[k], nullptr), one[k]) << "direction " << k << " again";
  std::thread([&] {
    for (std::size_t k = 0; k < dirs.size(); ++k)
      EXPECT_EQ(hiddenLinesText(BRepBuilderAPI_Copy(model, true, false).Shape(), dirs[k], nullptr), one[k]) << "direction " << k << " on a thread alone";
  }).join();
  // On many threads at once, each job on a copy made on the calling thread, every direction several times over.
  const unsigned threads = std::max(4u, std::min(16u, std::thread::hardware_concurrency()));
  struct Job {
    std::size_t dir;
    TopoDS_Shape copy;
    std::string text;
  };
  const auto onThreads = [&](std::mutex* updateLock) {
    std::vector<Job> jobs;
    for (int r = 0; r < 4; ++r)
      for (std::size_t k = 0; k < dirs.size(); ++k) jobs.push_back({k, BRepBuilderAPI_Copy(model, true, false).Shape(), {}});
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
      pool.emplace_back([&] {
        for (std::size_t j; (j = next++) < jobs.size();) jobs[j].text = hiddenLinesText(jobs[j].copy, dirs[jobs[j].dir], updateLock);
      });
    for (std::thread& t : pool) t.join();
    return jobs;
  };
  // Update one at a time (as the drawings): every job the same as on one thread.
  std::mutex updateLock;
  for (int round = 0; round < 3; ++round)
    for (const Job& j : onThreads(&updateLock)) EXPECT_EQ(j.text, one[j.dir]) << "direction " << j.dir << " on " << threads << " threads";
  // For the record only (not checked: it differs only now and then): Update on all threads at once.
  int apart = 0;
  for (const Job& j : onThreads(nullptr)) apart += j.text != one[j.dir] ? 1 : 0;
  std::fprintf(stderr, "HLR|Update on %u threads at once: %d of %zu jobs not as on one thread\n", threads, apart, dirs.size() * 4);
}

namespace {

// Everything a sheet carries, as text (two sheets are the same when this is; as test_perfdrawings2.cpp).
std::string textOf(const DrawingSet& set, std::size_t i) {
  std::ostringstream o;
  o.precision(17);
  const draw::Sheet& s = set.sheets[i];
  o << "#" << set.numbers[i] << "|" << set.names[i] << "|" << s.paper << "|" << s.scale << "|" << s.paperWidth << "x"
    << s.paperHeight << "|" << s.title << "|" << s.overflows << "\n";
  for (const auto& n : s.notes) o << "note " << n << "\n";
  for (const int p : s.hatchPatterns) o << "hatch " << p << "\n";
  for (const auto& p : s.symbols) o << "symbol " << p << "\n";
  for (const draw::Item& it : s.items) {
    o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.closed << " " << it.text << " " << it.height
      << " " << it.angle << " " << it.hAlign << it.vAlign << " " << it.labelKey << " " << it.labelLine << it.byHand << " "
      << it.rgb << " " << it.width << " " << it.dash << " " << it.legend << " " << it.aside << " " << it.centre.X() << ","
      << it.centre.Y() << " " << it.radius << " " << it.start << " " << it.sweep << " " << it.imageWidth << "x" << it.imageHeight
      << " " << it.labelAnchor.X() << "," << it.labelAnchor.Y() << " " << (it.rgba ? it.rgba->size() : 0);
    for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
    for (const auto& h : it.holes) {
      o << " h";
      for (const auto& p : h) o << " " << p.X() << "," << p.Y();
    }
    o << "\n";
  }
  return o.str();
}
std::string textOf(const DrawingSet& set) {
  std::string out;
  for (std::size_t i = 0; i < set.sheets.size(); ++i) out += textOf(set, i);
  for (const auto& n : set.notes) out += "set note " + n + "\n";
  return out;
}
std::string differences(const DrawingSet& a, const DrawingSet& b) {
  std::string out;
  if (a.sheets.size() != b.sheets.size()) out += std::to_string(a.sheets.size()) + " sheets, not " + std::to_string(b.sheets.size()) + "; ";
  for (std::size_t i = 0; i < a.sheets.size() && i < b.sheets.size(); ++i)
    if (textOf(a, i) != textOf(b, i)) out += a.numbers[i] + " " + a.names[i] + "; ";
  if (a.notes != b.notes) out += "the set's notes; ";
  return out;
}
double seconds(const std::chrono::steady_clock::time_point& since) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

// sbr_cli of this build (the worker of the hidden lines in processes of their own), when it is built.
#ifdef SBR_HLR_WORKER_PATH
const std::string kWorker = SBR_HLR_WORKER_PATH;
#else
const std::string kWorker;
#endif

// The threads the drawings use and the worker program ("" : none, the jobs on threads), while alive.
struct Threads {
  Threads(int n, const std::string& worker) : before(draw::drawingThreads()) {
    draw::setDrawingThreads(n);
    draw::setHiddenLineWorker(worker);
  }
  ~Threads() {
    draw::setDrawingThreads(before);
    draw::setHiddenLineWorker(kWorker);
  }
  int before;
};

struct Model {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
  const Object* firstOf(const std::vector<std::string>& kinds) const {
    for (const std::string& kind : kinds)
      for (const Object& o : m.document().objects()) {
        const auto k = o.attributes.find("kind");
        if (k != o.attributes.end() && k->second == kind && !o.shape.IsNull() && m.document().isVisible(o.id)) return &o;
      }
    return nullptr;
  }
  // The set made through `cache` on `threads` threads, and the seconds it took.
  std::pair<DrawingSet, double> set(const std::shared_ptr<DrawingSetCache>& cache, int threads, draw::DrawingsKept* made = nullptr,
                                    const std::string& worker = kWorker) {
    Threads t(threads, worker);
    DrawingSetSpec spec;
    spec.title.date = "2026-12-15";
    spec.cache = cache;
    spec.nothingKept = !cache;  // lane perf4: made afresh
    const draw::DrawingsKept before = cache ? drawingSetKept(cache, m.document(), spec) : draw::DrawingsKept{};
    const auto t0 = std::chrono::steady_clock::now();
    const auto s = drawingSet(m.document(), spec);
    const double took = seconds(t0);
    EXPECT_TRUE(s) << s.error();
    if (made && cache) {
      const draw::DrawingsKept after = drawingSetKept(cache, m.document(), spec);
      made->hiddenLinesMade = after.hiddenLinesMade - before.hiddenLinesMade;
      made->hiddenLinesKept = after.hiddenLinesKept - before.hiddenLinesKept;
      made->viewsMade = after.viewsMade - before.viewsMade;
    }
    return {s ? *s : DrawingSet{}, took};
  }
};

}  // namespace

// A small house with a timber frame: the set with the hidden lines on several threads is the set made on one thread
// (through a cache of its own) and the set made afresh (no cache), sheet by sheet; and again after a beam moved and a
// wall moved, made with what the cache keeps.
TEST(PerfDrawings3, ThreadsGiveTheSetMadeOnOne) {
  Model h;
  ASSERT_TRUE(h.m.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}}));
  h.ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}});
  h.ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"thickness", 105}, {"height", 2800}, {"base", 500}});
  h.ok("create_room", {{"at", {1800, 2700}}, {"base", 500}, {"name", "居間"}});
  h.ok("create_room", {{"at", {5400, 2700}}, {"base", 500}, {"name", "寝室"}});
  const std::string beam = h.ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 120}, {"depth", 240}}},
                                                  {"start", {0, 2730, 3200}},
                                                  {"end", {7280, 2730, 3200}},
                                                  {"role", "beam"}})["id"].get<std::string>();
  h.ok("set_tag", {{"id", beam}, {"tag", "2階床組"}});
  const auto one = newDrawingSetCache(), many = newDrawingSetCache(), threads = newDrawingSetCache();
  const auto compare = [&](const char* what) {
    draw::DrawingsKept onMany, onThreads;
    const std::string model = serializeDocument(h.m.document());
    const auto [a, ta] = h.set(one, 1);
    EXPECT_EQ(serializeDocument(h.m.document()), model) << what << ": the model's shapes are not changed by drawing them";
    const auto [b, tb] = h.set(many, 4, &onMany);  // in processes of their own (sbr_cli of this build), when built
    EXPECT_EQ(serializeDocument(h.m.document()), model) << what << ": nor on workers";
    const auto [d, td] = h.set(threads, 4, &onThreads, "");  // on threads, Update one at a time
    const auto [c, tc] = h.set(nullptr, 1);
    EXPECT_GT(a.sheets.size(), 5u) << what;
    EXPECT_EQ(differences(b, a), "") << what << ": on 4 at once and on one";
    EXPECT_EQ(differences(d, a), "") << what << ": on 4 threads and on one";
    EXPECT_EQ(differences(b, c), "") << what << ": on 4 at once and afresh";
    EXPECT_EQ(onMany.hiddenLinesMade, onThreads.hiddenLinesMade) << what;
    std::fprintf(stderr, "HOUSE|%s|%zu sheets|one %.2f s|four (%s) %.2f s|four threads %.2f s|afresh %.2f s|hidden lines made %d kept %d\n", what,
                 a.sheets.size(), ta, kWorker.empty() ? "threads" : "processes", tb, td, tc, onMany.hiddenLinesMade, onMany.hiddenLinesKept);
    return onMany;
  };
  const draw::DrawingsKept first = compare("first");
  EXPECT_GT(first.hiddenLinesMade, 3);
  h.ok("move", {{"ids", {beam}}, {"vector", {0, 0, 10}}});
  const draw::DrawingsKept moved = compare("a beam moved");
  EXPECT_GT(moved.hiddenLinesMade, 0);
  EXPECT_GT(moved.hiddenLinesKept, 0) << "the hidden lines worked out on the threads are the ones the views are given";
  const Object* wall = h.firstOf({"wall"});
  ASSERT_TRUE(wall);
  h.ok("move", {{"ids", {wall->id}}, {"vector", {0, 0, 10}}});
  compare("a wall moved");
  h.ok("undo");
  const draw::DrawingsKept back = compare("the wall back");
  EXPECT_EQ(back.hiddenLinesMade, 0);
}

// Measurement (SBR_PERFDRAWINGS3_FILES="a.sbr;b.sbr", copies of the examples; skipped otherwise): of each, the set on one
// thread and on drawingThreads() threads (each through a cache of its own), the first time and after a beam moved 10 mm;
// every sheet compared, and with the set made afresh (SBR_PERFDRAWINGS3_AFRESH=0: not). SBR_PERFDRAWINGS3_DUMP=<folder>:
// the sets made on the threads written as text there (to compare two builds).
TEST(PerfDrawings3, Examples) {
  const char* files = std::getenv("SBR_PERFDRAWINGS3_FILES");
  if (!files) GTEST_SKIP() << "SBR_PERFDRAWINGS3_FILES not given (measurement only)";
  const char* afreshGiven = std::getenv("SBR_PERFDRAWINGS3_AFRESH");
  const bool afresh = !(afreshGiven && std::string(afreshGiven) == "0");
  const char* dump = std::getenv("SBR_PERFDRAWINGS3_DUMP");
  const char* apartGiven = std::getenv("SBR_PERFDRAWINGS3_APART");  // "0": on threads, not in processes
  const std::string worker = apartGiven && std::string(apartGiven) == "0" ? std::string() : kWorker;
  const int threads = draw::drawingThreads() > 1 ? draw::drawingThreads() : 8;
  std::stringstream in(files);
  std::string path;
  int n = 0;
  while (std::getline(in, path, ';')) {
    Model x;
    x.ok("open", {{"path", path}});
    const auto one = newDrawingSetCache(), many = newDrawingSetCache();
    const auto run = [&](const char* what) {
      draw::DrawingsKept madeOne, madeMany;
      const auto [a, ta] = x.set(one, 1, &madeOne);
      const auto [b, tb] = x.set(many, threads, &madeMany, worker);
      std::string vsAfresh = "not compared";
      double tc = 0;
      if (afresh) {
        const auto [c, t] = x.set(nullptr, 1);
        tc = t;
        vsAfresh = differences(b, c);
        EXPECT_EQ(vsAfresh, "") << path << " " << what << ": on threads and afresh";
        if (vsAfresh.empty()) vsAfresh = "the same as afresh";
      }
      const std::string vsOne = differences(b, a);
      EXPECT_EQ(vsOne, "") << path << " " << what << ": on threads and on one";
      std::fprintf(stderr, "EX|%s|%s|%zu sheets|one thread %.1f s (hidden lines made %d)|%d at once (%s) %.1f s (made %d)|afresh %.1f s|%s|%s\n",
                   path.c_str(), what, b.sheets.size(), ta, madeOne.hiddenLinesMade, threads, worker.empty() ? "threads" : "processes", tb, madeMany.hiddenLinesMade, tc,
                   vsOne.empty() ? "the same as on one" : ("DIFFERS: " + vsOne).c_str(), vsAfresh.c_str());
      if (dump) {
        std::ofstream out(std::string(dump) + "/set" + std::to_string(n) + "_" + what[0] + ".txt", std::ios::binary);
        out << textOf(b);
      }
    };
    ++n;
    run("first");
    if (const Object* beam = x.firstOf({"floor_beam", "beam", "girder", "lintel", "joist"})) {
      x.ok("move", {{"ids", {beam->id}}, {"vector", {0, 0, 10}}});
      run("beam moved 10 mm");
    }
  }
}
