// Lane perfdrawings (docs/lanes/perfdrawings.md): the app's one drawing set cache (sharedDrawingSetCache) gives the set
// as made afresh: after a change of the model, with the height study's road slant / study given (now kept by their
// figures), with each spec in its own place (the AI's and the window's sets do not throw each other's views away); and
// the set last made is there to show (keptDrawingSet) with whether it is still the model's.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

// Everything a set's sheets carry, as text (two sets are the same when this is).
std::string textOf(const DrawingSet& set) {
  std::ostringstream o;
  o.precision(17);
  for (std::size_t i = 0; i < set.sheets.size(); ++i) {
    const draw::Sheet& s = set.sheets[i];
    o << "#" << set.numbers[i] << "|" << set.names[i] << "|" << s.paper << "|" << s.scale << "|" << s.paperWidth << "x"
      << s.paperHeight << "|" << s.title << "|" << s.overflows << "\n";
    for (const auto& n : s.notes) o << "note " << n << "\n";
    for (const draw::Item& it : s.items) {
      o << static_cast<int>(it.kind) << " " << static_cast<int>(it.pen) << " " << it.closed << " " << it.text << " " << it.height
        << " " << it.angle << " " << it.hAlign << it.vAlign << " " << it.labelKey << " " << it.labelLine << it.byHand << " "
        << it.rgb << " " << it.width << " " << it.dash << " " << it.legend << " " << it.aside << " " << it.centre.X() << ","
        << it.centre.Y() << " " << it.radius << " " << it.start << " " << it.sweep << " " << it.imageWidth << "x" << it.imageHeight;
      for (const auto& p : it.points) o << " " << p.X() << "," << p.Y();
      for (const auto& h : it.holes) o << " h" << h.size();
      o << "\n";
    }
  }
  for (const auto& n : set.notes) o << "set note " << n << "\n";
  return o.str();
}

struct SharedDrawingSet : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"thickness", 105}, {"height", 2800}, {"base", 500}});
    ok("create_room", {{"at", {1800, 2700}}, {"base", 500}, {"name", "居間"}});
    ok("create_room", {{"at", {5400, 2700}}, {"base", 500}, {"name", "寝室"}});
  }
  // The set made with the app's cache, checked against the set made afresh (no cache).
  void expectAsAfresh(const DrawingSetSpec& given, const char* when) {
    DrawingSetSpec cached = given;
    cached.cache = sharedDrawingSetCache();
    DrawingSetSpec afresh = given;
    afresh.cache = nullptr;
    afresh.nothingKept = true;
    const auto a = drawingSet(m.document(), cached);
    const auto b = drawingSet(m.document(), afresh);
    ASSERT_TRUE(a) << a.error();
    ASSERT_TRUE(b) << b.error();
    EXPECT_FALSE(a->sheets.empty());
    EXPECT_EQ(textOf(*a), textOf(*b)) << when;
    const auto kept = keptDrawingSet(sharedDrawingSetCache(), m.document(), cached);
    ASSERT_TRUE(kept.set) << when;
    EXPECT_TRUE(kept.current) << when;
    EXPECT_EQ(textOf(*kept.set), textOf(*b)) << when;
  }
};

TEST_F(SharedDrawingSet, IsTheSetMadeAfreshThroughChanges) {
  DrawingSetSpec spec;
  spec.title.date = "2026-12-11";
  expectAsAfresh(spec, "first");
  expectAsAfresh(spec, "again, nothing changed");
  // The model changed: the set kept is the old one until made again.
  const std::string wall = m.document().objects().front().id;
  ok("move", {{"ids", {wall}}, {"vector", {0, -300, 0}}});
  const auto old = keptDrawingSet(sharedDrawingSetCache(), m.document(), [&] {
    DrawingSetSpec s = spec;
    s.cache = sharedDrawingSetCache();
    return s;
  }());
  ASSERT_TRUE(old.set);
  EXPECT_FALSE(old.current);
  expectAsAfresh(spec, "after a wall moved");
  // A word moved by hand: only the papers change.
  ok("undo");
  expectAsAfresh(spec, "after undo");
}

// Lane trialwalk1: another file's set is not shown as this model's old one.
TEST_F(SharedDrawingSet, AnotherFilesSetIsNotGiven) {
  DrawingSetSpec spec;
  spec.title.date = "2026-12-11";
  spec.cache = sharedDrawingSetCache();
  ASSERT_TRUE(drawingSet(m.document(), spec));
  EXPECT_TRUE(keptDrawingSet(sharedDrawingSetCache(), m.document(), spec).set);
  Modeler other;
  EXPECT_FALSE(keptDrawingSet(sharedDrawingSetCache(), other.document(), spec).set) << "a new file";
  api::CommandApi otherApi{other};
  const json made = json::parse(otherApi.execute(
      json{{"command", "create_wall"}, {"args", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2800}}}}.dump()));
  ASSERT_TRUE(made.value("ok", false)) << made.dump();
  EXPECT_FALSE(keptDrawingSet(sharedDrawingSetCache(), other.document(), spec).set) << "another house";
}

TEST_F(SharedDrawingSet, EachSpecKeepsItsOwnAndTheHeightStudyIsKeyed) {
  DrawingSetSpec a;
  a.title.date = "2026-12-11";
  DrawingSetSpec b = a;
  b.tablesWithPlan = true;
  expectAsAfresh(a, "spec a");
  expectAsAfresh(b, "spec b");
  DrawingSetSpec cachedA = a;
  cachedA.cache = sharedDrawingSetCache();
  EXPECT_TRUE(keptDrawingSet(sharedDrawingSetCache(), m.document(), cachedA).current) << "a kept while b was made";
  // The height study's road slant and study (the app's live height study): kept by their figures.
  DrawingSetSpec h = a;
  h.roadSlant = draw::ViewSpec::RoadSlant{0.0, 1.25, 6000.0, 500.0, 20000.0};
  HeightLimitStudy study;
  study.road = HeightLimitStudy::Road{0.0, 1.25, {}};
  h.heightStudy = study;
  expectAsAfresh(h, "with the road slant");
  expectAsAfresh(h, "with the road slant, again");
  DrawingSetSpec cachedH = h;
  cachedH.cache = sharedDrawingSetCache();
  cachedH.roadSlant->slope = 1.5;
  const auto other = keptDrawingSet(sharedDrawingSetCache(), m.document(), cachedH);
  EXPECT_FALSE(other.set && other.current) << "another slope is another set";
  h.roadSlant->slope = 1.5;
  expectAsAfresh(h, "another slope");
}

}  // namespace
