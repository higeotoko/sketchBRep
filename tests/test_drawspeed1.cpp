// Lane drawspeed1 (docs/lanes/drawspeed1.md): the steps of a drawing set on the way at once go in turns, never two of them;
// what one makes another is given; a detail is the same whether the timbers off its window are cut or not; the sets are the
// same however many work on them, and nothing of the model before a change is given after it.
#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/core/src/DrawMemo.h"
#include "../src/core/src/DrawTogether.h"
#include "../src/core/src/DrawingInternal.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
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

struct Shared {  // how many work on it, while alive
  explicit Shared(int threads) : before(draw::drawingThreads()) {
    draw::setDrawingThreads(threads);
    draw::setHiddenLineWorker(threads > 1 ? kWorker : std::string());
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
  json walls;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json());
  }
  // A framed house of two rooms with a window, a floor and a roof.
  House() {
    ok("generate_frame", {{"system", "timber"}, {"recipe", "post_beam_2storey"},
                          {"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"module", 910}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}}},
                          {"preview", false}, {"expected_revision", m.history().revision()}});
    json levels = json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}});
    for (const auto& l : m.levels()) levels.push_back(json{{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});
    ok("set_levels", {{"levels", levels}});
    walls = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 600}})["ids"];
    ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 600}});
    ok("place_openings", {{"host", southWall()}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 2050}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"top", 600}, {"thickness", 150}});
    ok("create_room", {{"at", {1800, 1800}}, {"base", 600}, {"name", "居間"}});
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"kind", "gable"}, {"height", 6200}, {"pitch", 4}, {"eave", 600}});
  }
  std::string southWall() {  // the wall along y = 0
    std::string best;
    double nearest = 1e300;
    for (const auto& id : walls) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(x0, y0, z0, x1, y1, z1);
      const double away = std::abs((y0 + y1) / 2) + std::abs((x0 + x1) / 2 - 3640);
      if (away < nearest) nearest = away, best = id.get<std::string>();
    }
    return best;
  }
};

std::string made(const Document& d, std::shared_ptr<DrawingSetCache> cache) {
  DrawingSetSpec spec;
  spec.title.date = "2026-12-30";
  spec.purpose = kConstructionPurpose;
  spec.cache = std::move(cache);
  const auto set = drawingSet(d, spec);
  EXPECT_TRUE(set) << set.error();
  std::ostringstream o;
  if (set)
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const auto key = draw::keys::keyOf("sheet", set->sheets[i]);  // every field, every bit
      o << set->numbers[i] << "|" << set->names[i] << "|" << key.a << "," << key.b << "\n";
    }
  return o.str();
}

}  // namespace

// Steps that wait for the workers (and steps of their own within them): never two at once, each once, their answers their own;
// a thing under one key made by one of them; one that throws is not done and does not stop the others.
TEST(DrawSpeed1, StepsGoInTurns) {
  if (kWorker.empty()) GTEST_SKIP() << "no worker program";
  const Shared shared(3);
  const auto store = std::make_shared<draw::memo::Store>();
  const Document document;
  const draw::memo::Use use(store, draw::keys::keyOf("a model"), &document);
  EXPECT_FALSE(draw::detail::inTogether());
  std::atomic<int> going{0}, most{0};
  const auto here = [&](int by) { most = std::max(most.load(), going += by); };
  const auto wait = [&] {  // hands the turn on: a job no worker can read is answered "" in the end
    auto* const pool = draw::detail::workersOf(*store);
    ASSERT_TRUE(draw::detail::stepOf(pool));
    const auto ticket = pool->submit("no job");
    here(-1);
    EXPECT_EQ(draw::detail::answerInTurn(*pool, ticket), "");
    here(+1);
  };
  const auto key = draw::keys::keyOf("one thing");
  int madeOfIt = 0;
  std::vector<int> done(12, 0), within(12, 0);
  std::vector<std::function<void()>> steps;
  for (int k = 0; k < 12; ++k)
    steps.push_back([&, k] {
      here(+1);
      EXPECT_TRUE(draw::detail::inTogether());
      EXPECT_EQ(draw::memo::current(), store.get());
      wait();
      {
        here(-1);  // (waits for the one making it: hands the turn on too)
        const draw::detail::Making making(key);
        here(+1);
        if (!store->others.find(key, store->run)) {
          wait();
          ++madeOfIt;
          store->others.put(key, std::any(k), store->run);
        }
      }
      if (k == 5) {
        here(-1);
        throw std::runtime_error("this one only");
      }
      here(-1);
      const auto of = draw::detail::madeTogether<int>({[&] { here(+1), wait(), here(-1); return 1; }, [&] { here(+1), wait(), here(-1); return 2; }});
      here(+1);
      within[k] = of[0].value_or(0) + of[1].value_or(0);
      done[k] = 1;
      here(-1);
    });
  ASSERT_TRUE(draw::detail::together(steps));
  EXPECT_EQ(most.load(), 1);
  EXPECT_EQ(madeOfIt, 1);
  for (int k = 0; k < 12; ++k) {
    EXPECT_EQ(done[k], k == 5 ? 0 : 1) << k;
    EXPECT_EQ(within[k], k == 5 ? 0 : 3) << k;
  }
  EXPECT_FALSE(draw::detail::inTogether());
}

TEST(DrawSpeed1, NoStepIsBegunWithoutWorkers) {
  const Shared shared(1);
  const auto store = std::make_shared<draw::memo::Store>();
  const Document document;
  const draw::memo::Use use(store, draw::keys::keyOf("a model"), &document);
  int done = 0;
  EXPECT_FALSE(draw::detail::together({[&] { ++done; }}));
  EXPECT_EQ(done, 0);
}

// A detail's window all over the house's section: every field of the view as with every timber cut.
TEST(DrawSpeed1, ADetailIsTheSameWithTheTimbersOffItUncut) {
  House h;
  const Document& d = h.m.document();
  int details = 0;
  for (const double x : {20.0, 1820.0, 3640.0})
    for (const double y0 : {-1200.0, 0.0, 2400.0, 3300.0})
      for (const double z0 : {0.0, 2600.0, 5600.0}) {
        draw::ViewSpec spec = draw::sectionView(gp_Pnt(x, 0, 0), gp_Dir(1, 0, 0));
        spec.annotations = spec.grid = spec.levels = false;
        spec.insulation = true;
        spec.sectionDepth = 150.0;
        spec.paperScale = spec.hatchScale = 10.0;
        const gp_Vec to(spec.frame.Location(), gp_Pnt(x, y0, z0));
        const double u = to.Dot(gp_Vec(spec.frame.XDirection())), v = to.Dot(gp_Vec(spec.frame.YDirection()));
        spec.window = std::array<double, 4>{u - 500, v, u + 700, v + 900};
        const auto one = draw::makeView(d, spec), all = draw::detail::viewWithAllCut(d, spec);
        ASSERT_EQ(static_cast<bool>(one), static_cast<bool>(all)) << x << " " << y0 << " " << z0;
        if (!one) continue;
        ++details;
        EXPECT_TRUE(draw::keys::keyOf("view", *one) == draw::keys::keyOf("view", *all)) << x << " " << y0 << " " << z0;
      }
  EXPECT_GT(details, 12);
}

// The construction set on one thread and on several, bit for bit; and with what was kept of it, after a change and its undo.
TEST(DrawSpeed1, TheSetIsTheSameInTurnsAndThroughAChange) {
  House h;
  const Document& d = h.m.document();
  const std::string model = serializeDocument(d);
  const auto alone = [&](int threads) {
    const Shared shared(threads);
    return made(d, newDrawingSetCache());
  };
  const std::string one = alone(1);
  EXPECT_NE(one.find("断面詳細図"), std::string::npos) << one;
  EXPECT_NE(one.find("展開図"), std::string::npos);
  EXPECT_TRUE(alone(3) == one);
  EXPECT_EQ(serializeDocument(d), model) << "the model's shapes are not changed by drawing them";
  const auto cache = newDrawingSetCache();
  {
    const Shared shared(3);
    EXPECT_TRUE(made(d, cache) == one);
  }
  h.ok("place_openings", {{"host", h.southWall()}, {"face_normal", {0, -1, 0}}, {"at", {5460, 0, 2050}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
  const std::string after = alone(1);
  EXPECT_TRUE(after != one);
  {
    const Shared shared(3);
    EXPECT_TRUE(made(d, cache) == after);
  }
  h.ok("undo");
  const Shared shared(3);
  EXPECT_TRUE(made(d, cache) == one);
}
