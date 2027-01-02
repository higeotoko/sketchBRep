// Lane detailrest2 (docs/lanes/detailrest2.md): the construction set's rest: the pipes from the taps and drains, the openings a
// stair goes through, the earth of a place dug down, the 塀 and the 門 cut, the ground's fall, the walls' finishes. Small houses, none an example; every figure is a test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/FoundationDeepWork.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFence.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct DetailRest2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::string words(const doc::DrawingSet& of, const std::string& name) {
    std::string out;
    for (std::size_t i = 0; i < of.names.size(); ++i)
      if (has(of.names[i], name))
        for (const Item& t : of.sheets[i].items)
          if (t.kind == Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};

// ---- 1. the pipes' feet
struct DetailRest2Pipes : DetailRest2 {
  std::string pan, meter;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {3640}}, {"y_spacings", {3640}}});
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {1800, 1000}}, {"name", "洗面室"}});
    ok("place_fixture", {{"product", "pf-6464"}, {"position", {1000, 3000, 0}}, {"front", {0, -1}}});
    pan = doc::fixturesIn(m.document()).front().id;
    ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-900, 1500}}}}}, {"source", "架空"}});
    meter = ok("place_device", {{"kind", "water_meter"}, {"position", {-900, -900, 0}}}).value("id", std::string());
  }
  void outlets() {  // the tap at (1100, 3320) 1200 up, the drain at (800, 3170): RefCompare5A's figures
    ok("set_fixture_plumbing", {{"id", pan}, {"tap", {{"side_mm", 100}, {"back_mm", 0}, {"height_mm", 1200}}}, {"drain", {{"side_mm", -200}, {"back_mm", 150}}}});
  }
  json runOf(const std::string& system) {
    const json runs = ok("list_pipe_runs")["runs"];
    for (const json& r : runs)
      if (r["system"] == system) return r;
    ADD_FAILURE() << "no run: " << system;
    return {};
  }
  static void at(const json& p, double x, double y, double z) {
    EXPECT_NEAR(p[0].get<double>(), x, 0.5);
    EXPECT_NEAR(p[1].get<double>(), y, 0.5);
    EXPECT_NEAR(p[2].get<double>(), z, 0.5);
  }
  static void square(const json& points) {
    for (std::size_t i = 1; i < points.size(); ++i) {
      int moved = 0;
      for (int k = 0; k < 3; ++k) moved += std::abs(points[i][k].get<double>() - points[i - 1][k].get<double>()) > 0.5;
      EXPECT_EQ(moved, 1) << points.dump();
    }
  }
};

// ---- 2. an opening a stair goes through
struct DetailRest2Stair : DetailRest2 {
  std::string wall, stair;
  // A stair that turns back about a wall between its flights (y 0 to 130), the landing at the west end.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2940}}}}});
    ok("create_wall", {{"points", {{-100, -2000}, {4000, -2000}, {4000, 2130}, {-100, 2130}, {-100, -2000}}}, {"type", "exterior_siding"}, {"height", 2700}});
    wall = ok("create_wall", {{"points", {{0, 65}, {2600, 65}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids").at(0);
    stair = ok("create_stair", {{"path", {{2145, 520}, {390, 520}, {390, -390}, {2145, -390}}}, {"base", 0}, {"rise", 2940}, {"width", 780}, {"risers", 14}, {"turns", "landing"}}).at("id");
  }
  void open(double sill, double height) {
    ok("place_openings", {{"host", wall}, {"at", {390, 200, sill + 100}}, {"width", 780}, {"height", height}, {"sill", sill}});
  }
  std::vector<std::string> marks() {
    std::vector<std::string> out;
    for (const auto& t : doc::openingSchedule(m.document()).types) out.push_back(t.mark);
    return out;
  }
};
}  // namespace

TEST_F(DetailRest2Pipes, TheProposalGoesFromTheTapAndTheDrain) {
  house();
  ok("apply_pipe_routes");
  at(runOf("drain")["points"].front(), 1000, 3000, 0);  // no place given: the middle, as before
  at(runOf("water")["points"].back(), 1000, 3000, 0);
  ASSERT_TRUE(m.undo());
  outlets();
  const json told = ok("propose_pipe_routes")["runs"];
  ok("apply_pipe_routes");
  const json drain = runOf("drain"), water = runOf("water");
  at(drain["points"].front(), 800, 3170, 0);
  at(water["points"].back(), 1100, 3320, 1200);
  square(drain["points"]);
  square(water["points"]);
  for (const json& r : told)  // proposed as it is drawn
    if (r["system"] == "drain") EXPECT_EQ(r["points"], drain["points"]);
}

TEST_F(DetailRest2Pipes, TheRunsThereGoWithThePlaceGivenAndBack) {
  house();
  ok("apply_pipe_routes");
  const json before = runOf("water")["points"];
  const int undo = m.history().undoCount();
  outlets();
  EXPECT_EQ(m.history().undoCount(), undo + 1);  // with the place itself
  json water = runOf("water"), drain = runOf("drain");
  at(water["points"].back(), 1100, 3320, 1200);
  at(water["points"].front(), before.front()[0], before.front()[1], before.front()[2]);  // the meter's end stays
  at(drain["points"].front(), 800, 3170, 0);
  square(water["points"]);
  square(drain["points"]);
  EXPECT_TRUE(water["proposed"].get<bool>());
  ok("set_fixture_plumbing", {{"id", pan}, {"tap", {{"side_mm", 0}}}});  // moved again
  at(runOf("water")["points"].back(), 1000, 3320, 1200);
  ok("set_fixture_plumbing", {{"id", pan}, {"tap", nullptr}});  // taken away: the middle again
  EXPECT_EQ(runOf("water")["points"], before);
  at(runOf("drain")["points"].front(), 800, 3170, 0);
}

TEST_F(DetailRest2Pipes, ARunDrawnToTheFixtureEndsAtItsTap) {
  house();
  outlets();
  // Drawn level under the floor to the fixture's middle: to the drain, the level kept; the far end where it was drawn.
  ok("set_pipe_run", {{"system", "drain"}, {"points", {{1000, 3000, -300}, {1000, 1500, -300}, {-900, 1500, -300}}}});
  json drain = runOf("drain");
  EXPECT_EQ(drain["from"], pan);
  at(drain["points"].front(), 800, 3170, -300);
  at(drain["points"].back(), -900, 1500, -300);
  square(drain["points"]);
  // One the person ends elsewhere on it stays theirs when the place is changed.
  ok("set_pipe_run", {{"id", drain["id"]}, {"points", {{950, 2900, -300}, {950, 1500, -300}, {-900, 1500, -300}}}});
  ok("set_fixture_plumbing", {{"id", pan}, {"drain", {{"side_mm", 0}}}});
  at(runOf("drain")["points"].front(), 950, 2900, -300);
}

TEST_F(DetailRest2Pipes, TheTapsAndThePipesAreInOnePlaceOnEverySheet) {
  house();
  outlets();
  ok("apply_pipe_routes");
  const auto view = [&](bool full) {
    draw::ViewSpec spec = draw::planView(1100);
    spec.depth = 1500, spec.mep = true, spec.paperScale = 50;
    spec.workInFull = full;
    const auto made = draw::makeView(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : draw::View{};
  };
  // The drain's own mark, and an end of a pipe, at (800, 3170); the tap's at (1100, 3320).
  const auto near = [](const draw::View& v, double x, double y) {
    int n = 0;
    for (const Item& i : v.items)
      for (const auto& p : i.points) n += std::hypot(p.X() - x, p.Y() - y) < 1.5;
    return n;
  };
  for (const bool full : {false, true}) {
    const auto v = view(full);
    EXPECT_GT(near(v, 800, 3170), 0) << full;
    EXPECT_GT(near(v, 1100, 3320), 0) << full;
  }
}

// ---- the pipes go with the fixture
TEST_F(DetailRest2Pipes, ThePipesGoWithTheFixtureMoved) {
  house();
  outlets();
  ok("apply_pipe_routes");
  const json water = runOf("water")["points"], drain = runOf("drain")["points"];
  const int undo = m.history().undoCount();
  ok("move", {{"ids", {pan}}, {"vector", {500, -700, 0}}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  at(runOf("drain")["points"].front(), 1300, 2470, 0);
  at(runOf("water")["points"].back(), 1600, 2620, 1200);
  EXPECT_EQ(runOf("water")["points"].front(), water.front());  // the meter's end stays
  EXPECT_EQ(runOf("drain")["points"].back(), drain.back());
  square(runOf("water")["points"]);
  square(runOf("drain")["points"]);
  EXPECT_TRUE(runOf("water")["proposed"].get<bool>());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(runOf("water")["points"], water);
  EXPECT_EQ(runOf("drain")["points"], drain);
  ASSERT_TRUE(m.redo());
  at(runOf("drain")["points"].front(), 1300, 2470, 0);
  // Turned a quarter about its middle: the drain was 200 to its left and 170 behind.
  ASSERT_TRUE(m.undo());
  ok("change_fixture", {{"id", pan}, {"front", {1, 0}}});
  const auto now = doc::fixturePlumbing(m.document()).front();
  at(runOf("drain")["points"].front(), now.drainEnd().X(), now.drainEnd().Y(), 0);
  at(runOf("water")["points"].back(), now.tapEnd().X(), now.tapEnd().Y(), 1200);
  EXPECT_GT(std::hypot(now.drainEnd().X() - 800, now.drainEnd().Y() - 3170), 100);
  square(runOf("drain")["points"]);
  ASSERT_TRUE(m.undo());
  // Moved with its pipes: once, not twice.
  const std::string run = runOf("drain")["id"];
  ok("move", {{"ids", {pan, run}}, {"vector", {300, 0, 0}}});
  at(runOf("drain")["points"].front(), 1100, 3170, 0);
  at(runOf("drain")["points"].back(), drain.back()[0].get<double>() + 300, drain.back()[1], drain.back()[2]);
}

TEST_F(DetailRest2Pipes, AFixtureInAGroupTakesItsPipesAndAnEndElsewhereStays) {
  house();
  ok("apply_pipe_routes");  // no place given: from the middle
  const auto other = ok("place_fixture", {{"product", "pf-6464"}, {"position", {2500, 3000, 0}}, {"front", {0, -1}}});
  (void)other;
  std::vector<std::string> ids;
  for (const auto& f : doc::fixturesIn(m.document())) ids.push_back(f.id);
  ASSERT_EQ(ids.size(), 2u);
  const std::string group = *m.group(ids);
  ok("move", {{"ids", {group}}, {"vector", {0, -400, 0}}});
  at(runOf("drain")["points"].front(), 1000, 2600, 0);
  at(runOf("water")["points"].back(), 1000, 2600, 0);
  // An end the person put elsewhere on the fixture stays there.
  ok("set_pipe_run", {{"id", runOf("drain")["id"]}, {"points", {{900, 2500, -300}, {900, 1500, -300}, {-900, 1500, -300}}}});
  ok("move", {{"ids", {group}}, {"vector", {0, 200, 0}}});
  at(runOf("drain")["points"].front(), 900, 2500, -300);
  at(runOf("water")["points"].back(), 1000, 2800, 0);
  // The other end, at the meter, goes with the meter.
  ok("move", {{"ids", {meter}}, {"vector", {-300, 0, 0}}});
  EXPECT_NEAR(runOf("water")["points"].front()[0].get<double>(), -1200, 0.5);
  square(runOf("water")["points"]);
}

TEST_F(DetailRest2Pipes, ACopyHasItsOwnPipes) {
  house();
  outlets();
  ok("apply_pipe_routes");
  const std::string run = runOf("drain")["id"];
  ok("copy_array", {{"ids", {pan, run}}, {"vector", {1500, 0, 0}}, {"count", 1}});
  std::string copied;
  for (const auto& f : doc::fixturesIn(m.document()))
    if (f.id != pan) copied = f.id;
  ASSERT_FALSE(copied.empty());
  const auto of = [&](const std::string& fixture) {
    for (const doc::PipeRun& r : doc::pipeRunsIn(m.document()))
      if (r.system == "drain" && r.from == fixture) return r;
    ADD_FAILURE() << fixture;
    return doc::PipeRun{};
  };
  EXPECT_EQ(of(pan).id, run);
  EXPECT_NEAR(of(copied).points.front().X(), 2300, 0.5);
  EXPECT_TRUE(of(copied).to.empty());  // 1500 off the ます it went to
  ok("move", {{"ids", {copied}}, {"vector", {100, 0, 0}}});
  EXPECT_NEAR(of(copied).points.front().X(), 2400, 0.5);
  EXPECT_NEAR(of(pan).points.front().X(), 800, 0.5);
  // The fixture alone: the pipes stay the first one's.
  ok("copy_array", {{"ids", {pan}}, {"vector", {0, -1500, 0}}, {"count", 1}});
  EXPECT_EQ(of(pan).id, run);
  EXPECT_NEAR(of(pan).points.front().Y(), 3170, 0.5);
}

TEST_F(DetailRest2Pipes, AFixtureErasedTellsOfThePipesLeft) {
  house();
  ok("apply_pipe_routes");
  const json before = runOf("water");
  const int undo = m.history().undoCount();
  const json r = run("delete", {{"ids", {pan}}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_TRUE(has(r.dump(), "2 本残っています")) << r.dump();
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  EXPECT_EQ(runOf("water")["to"], "");
  EXPECT_EQ(runOf("water")["points"], before["points"]);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(runOf("water"), before);
  // Erased with its pipes: nothing is left to tell of.
  EXPECT_FALSE(has(run("delete", {{"ids", {pan, before["id"], runOf("drain")["id"]}}}).dump(), "残っています"));
}

TEST_F(DetailRest2Stair, AnOpeningForTheLandingHasNoMark) {
  house();
  ok("place_openings", {{"host", wall}, {"at", {1900, 200, 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});  // a way through
  EXPECT_EQ(marks(), (std::vector<std::string>{"O1"}));
  open(1230, 1470);  // the wall stops under the landing (its top at 1470)
  EXPECT_EQ(marks(), (std::vector<std::string>{"O1"}));
  const auto rows = doc::openingSchedule(m.document()).rows;
  ASSERT_EQ(rows.size(), 2u);  // still an opening of the wall for the other checks
  EXPECT_EQ(std::count_if(rows.begin(), rows.end(), [](const auto& r) { return r.forStair && r.mark.empty(); }), 1);
  json told = ok("opening_schedule", {{"include_csv", true}});
  EXPECT_EQ(told["openings"].size(), 1u);
  ASSERT_EQ(told["for_stair"].size(), 1u);
  EXPECT_FALSE(has(told["csv"].get<std::string>(), "1230"));
  // Given a mark, it is an ordinary one.
  ok("set_opening_mark", {{"host", wall}, {"openings", {told["for_stair"][0]["id"]}}, {"mark", "O9"}});
  EXPECT_EQ(marks().size(), 2u);
}

TEST_F(DetailRest2Stair, AnOpeningNotOverAStairStays) {
  house();
  open(1230, 1470);
  EXPECT_TRUE(marks().empty());
  ok("delete", {{"ids", {stair}}});
  EXPECT_EQ(marks().size(), 1u);  // no stair there: an ordinary hole
}

// ---- 3. the places dug down: what the window counts while typed is what the inputs give
TEST_F(DetailRest2, TheEarthBeforeItIsAppliedIsTheEarthAfter) {
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {4, 0}}, {"to", {4, 4}}}})}}},
                                       {"preview", false}, {"expected_revision", m.history().revision()}});
  const json outline = json::array({{3640, 0}, {5460, 0}, {5460, 3640}, {3640, 3640}});
  const std::string plan = ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}, {"deep_zones", json::array({{{"outline", outline}, {"depth", 600}}})}}},
                                                      {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  EXPECT_FALSE(doc::deepEarth(m.document(), plan).digM3);  // nothing given
  const json work = {{"work_space_mm", 300}, {"bank", 0.5}};
  const auto typed = doc::deepEarthWith(m.document(), plan, work);
  ASSERT_TRUE(typed.digM3 && typed.backfillM3);
  EXPECT_FALSE(doc::deepEarth(m.document(), plan).digM3);  // and still nothing kept
  const auto wider = doc::deepEarthWith(m.document(), plan, {{"work_space_mm", 600}, {"bank", 0.5}});
  ASSERT_TRUE(wider.digM3);
  EXPECT_GT(*wider.digM3, *typed.digM3 + 0.1);
  EXPECT_NEAR(wider.surplusM3, typed.surplusM3, 1e-9);  // only what goes back
  ok("generate_foundation", {{"replace", plan}, {"inputs", {{"deep_work", work}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto kept = doc::deepEarth(m.document(), plan);
  ASSERT_TRUE(kept.digM3);
  EXPECT_NEAR(*kept.digM3, *typed.digM3, 1e-6);
  EXPECT_EQ(doc::deepEarthLine(kept), doc::deepEarthLine(typed));
}

// ---- 4. the 外構
struct DetailRest2Outside : DetailRest2 {
  void house() {
    ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
    ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
    const auto site = m.createPolygon({gp_Pnt(-3000, -6000, -500), gp_Pnt(13000, -6000, -500), gp_Pnt(13000, 9000, -500), gp_Pnt(-3000, 9000, -500)}, "敷地");
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
  }
  static json wall(double x) {
    return {{"points", {{x, -5000}, {x, 8000}}}, {"structure", "reinforced_cb"}, {"status", "new"}, {"wall_height_mm", 1200}, {"thickness_mm", 120}};
  }
  std::string fall(json heights) {
    ok("set_exterior_works", {{"works", json::array()}, {"heights", heights}, {"none", {"paving"}}});
    std::string out;
    const auto made = draw::makeView(m.document(), doc::exteriorPlanSpec());
    EXPECT_TRUE(made) << made.error();
    if (!made) return out;
    for (const auto& b : made->bracingMarks)
      if (b.text.rfind("1/", 0) == 0) out += b.text + ";";
    return out;
  }
};
TEST_F(DetailRest2Outside, TheSectionsAreOfTheSizesGivenAlone) {
  house();
  EXPECT_TRUE(doc::exteriorSectionSheets(m.document()).empty());
  json full = wall(-2900), old = wall(12900), low = wall(12000);
  full["footing_depth_mm"] = 350, full["embedment_mm"] = 300, full["bar_diameter_mm"] = 10, full["bar_spacing_mm"] = 400;
  old["status"] = "existing", old["wall_height_mm"] = 900;
  json bare = old;
  bare.erase("thickness_mm");
  low.erase("thickness_mm");
  ok("set_site_fences", {{"fences", {full, old, low, wall(12500), wall(11500), bare}}});
  ok("set_exterior_works", {{"works", {{{"kind", "gate"}, {"points", {{2000, -5800}, {3200, -5800}}}, {"height_mm", 1100}},
                                       {{"kind", "gate_post"}, {"points", {{3300, -5800}, {4500, -5800}}}, {"thickness_mm", 150}},
                                       {{"kind", "gate_post"}, {"points", {{5300, -5800}, {6500, -5800}}}, {"thickness_mm", 150}, {"height_mm", 1400}}}}});
  const auto sheets = doc::exteriorSectionSheets(m.document());
  ASSERT_FALSE(sheets.empty());
  draw::View all = sheets[0].view;
  for (std::size_t k = 1; k < sheets.size(); ++k) {
    const draw::View& v = sheets[k].view;
    all.items.insert(all.items.end(), v.items.begin(), v.items.end());
    all.dimensions.insert(all.dimensions.end(), v.dimensions.begin(), v.dimensions.end());
    all.objects += v.objects;
  }
  EXPECT_EQ(sheets[0].scale, 20.0);
  EXPECT_EQ(all.objects, 6);  // 塀1, 塀2 (既存), 塀3, 塀4・塀5 (one drawing), the 門扉, the 門柱 with its height
  std::string said, sizes, notes;
  for (const Item& i : all.items)
    if (i.kind == Item::Kind::Text) said += i.text + "\n";
  for (const auto& d : all.dimensions) sizes += d.text + ";";
  for (const auto& n : all.calculationNotes) notes += n + "\n";
  EXPECT_TRUE(has(said, "塀1　")) << said;
  EXPECT_TRUE(has(said, "塀4・塀5　")) << said;
  EXPECT_TRUE(has(said, "塀2　補強CB造（既存）")) << said;
  EXPECT_FALSE(has(said + notes, "塀6")) << said;  // existing without its thickness: neither drawn nor asked for
  int thin = 0;
  for (const Item& i : all.items) thin += i.pen == draw::Pen::Visible && std::abs(i.width - 0.18) < 1e-9;
  EXPECT_EQ(thin, 3);  // its two faces and its top
  EXPECT_TRUE(has(said, "径 10＠400")) << said;
  EXPECT_TRUE(has(said, "基礎の幅")) << said;  // never drawn by a usual width
  EXPECT_TRUE(has(said, "未入力：厚さ")) << said;
  EXPECT_TRUE(has(sizes, "1,200;") && has(sizes, "1,100;") && has(sizes, "1,400;")) << sizes;
  // A value with no room on its line is led out, level with the middle of what it measures: the 300 under the ground.
  double under = 1e9;
  for (const Item& i : all.items)
    if (i.kind == Item::Kind::Text && i.text == "根入れ 300") under = i.points.front().Y();
  EXPECT_TRUE(has(sizes, "丈 350;") && has(said, "120\n")) << said;
  EXPECT_LT(under, 1e8);
  for (const auto& d : all.dimensions)
    if (d.text.empty() && std::abs(std::abs(d.a.Y() - d.b.Y()) - 300) < 0.1) EXPECT_NEAR((d.a.Y() + d.b.Y()) / 2, under, 0.1);
  for (const Item& i : all.items)
    if (i.kind == Item::Kind::Text)
      for (const char* first : {"・", "、", "）", "＠"}) EXPECT_NE(i.text.rfind(first, 0), 0u) << i.text;
  EXPECT_TRUE(has(notes, "描いていない物")) << notes;  // the 門柱 without its height
  // On the construction set after the 外構図, never on the permit's.
  EXPECT_TRUE(has(words(set("construction"), "塀・門の断面図"), "塀4・塀5"));
  EXPECT_TRUE(words(set("submit"), "塀・門の断面図").empty());
}
// The inputs that were 「未入力」 with nowhere to give them.
TEST_F(DetailRest2Outside, TheFootingsWidthTheButtressAndThePostsFooting) {
  house();
  json full = wall(-2900);
  full["footing_depth_mm"] = 350, full["embedment_mm"] = 300, full["buttress_spacing_mm"] = 3400, full["buttress_projection_mm"] = 240;
  const json post = {{"kind", "gate_post"}, {"points", {{3300, -5800}, {4500, -5800}}}, {"thickness_mm", 150}, {"height_mm", 1400}};
  const auto said = [&] {
    std::string out;
    for (const auto& s : doc::exteriorSectionSheets(m.document())) {
      for (const Item& i : s.view.items)
        if (i.kind == Item::Kind::Text) out += i.text;  // (as one: a line may be broken anywhere)
      for (const auto& d : s.view.dimensions) out += ";" + d.text;
    }
    return out;
  };
  const auto rows = [&] {
    std::string out;
    for (const auto& r : doc::exteriorTable(m.document()).rows) out += r.back() + "\n";
    return out;
  };
  ok("set_site_fences", {{"fences", {full}}});
  ok("set_exterior_works", {{"works", {post}}});
  EXPECT_TRUE(has(said(), "基礎の幅（端は")) << said();
  EXPECT_TRUE(has(said(), "控壁の高さ")) << said();
  EXPECT_TRUE(has(said(), "未入力：基礎・鉄筋・中の構造")) << said();
  full["footing_width_mm"] = 400, full["buttress_height_mm"] = 1000;
  json given = post;
  given["footing_width_mm"] = 450, given["footing_depth_mm"] = 200, given["embedment_mm"] = 350, given["bar_diameter_mm"] = 13, given["bar_spacing_mm"] = 200;
  const json fences = ok("set_site_fences", {{"fences", {full}}});
  EXPECT_EQ(fences["fences"][0]["footing_width_mm"], 400);
  ok("set_exterior_works", {{"works", {given}}});
  EXPECT_FALSE(has(said(), "基礎の幅")) << said();
  EXPECT_TRUE(has(said(), "高さ 1,000")) << said();
  EXPECT_TRUE(has(said(), "400") && has(said(), "450") && has(said(), "径 13＠200") && has(said(), "未入力：中の構造")) << said();
  EXPECT_TRUE(has(rows(), "基礎の幅 400") && has(rows(), "控壁の高さ 1,000") && has(rows(), "基礎の幅 450") && has(rows(), "鉄筋 径 13＠200")) << rows();
  std::string spec;
  for (const auto& r : doc::fenceSpecificationRows(m.document())) spec += r[2] + "\n";
  EXPECT_TRUE(has(spec, "・幅 400") && has(spec, "・高さ 1,000")) << spec;
  // Refused in words.
  full["footing_width_mm"] = 100;
  EXPECT_FALSE(run("set_site_fences", {{"fences", {full}}}).value("ok", true));
  EXPECT_FALSE(run("set_exterior_works", {{"works", {{{"kind", "gate"}, {"points", {{0, 0}, {900, 0}}}, {"footing_width_mm", 300}}}}}).value("ok", true));
}
TEST_F(DetailRest2Outside, TheGroundFallsBetweenTheHeightsGiven) {
  house();
  const auto at = [](double x, double y, double h, bool existing = false) {
    json j = {{"at", {x, y}}, {"height_mm", h}};
    if (existing) j["existing"] = true;
    return j;
  };
  EXPECT_EQ(fall({at(-2000, -5000, -450), at(-2000, 5000, -550)}), "1/100;");  // 100 in 10 m, once for the two
  EXPECT_EQ(fall({at(-2000, -5000, -450), at(-2000, 5000, -450)}), "");         // level
  EXPECT_EQ(fall({at(-2000, 2000, -450), at(10000, 2000, -550)}), "");          // the house between them
  EXPECT_EQ(fall({at(-2000, -5000, -450), at(-2000, 5000, -550, true)}), "");   // 計画高 and 現況: no ground between them
}

// ---- 5. the walls' finishes by their symbols
TEST_F(DetailRest2, TheWallsFinishHasOneSymbolOnEverySheet) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2700}});
  ok("create_room", {{"at", {1800, 1800}}, {"name", "居間"}});
  ok("create_room", {{"at", {5400, 1800}}, {"name", "寝室"}});
  for (const auto& r : doc::roomSchedule(m.document()).rows)
    ok("set_room_finish", {{"id", r.id}, {"floor", "フローリング"}, {"wall", r.name == "居間" ? "ビニルクロス" : "珪藻土"}, {"wall_base", "せっこうボード 12.5"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
  const auto ups = doc::buildUps(m.document());
  ASSERT_EQ(ups.wallOf.size(), 2u);
  const auto works = set("construction");
  const std::string table = words(works, "部位の構成表"), finishes = words(works, "仕上げ表"), faces = words(works, "展開図"), plan = words(works, "平面詳細図");
  for (const char* code : {"WF1", "WF2"}) {
    EXPECT_TRUE(has(table, code)) << table;
    EXPECT_TRUE(has(finishes, std::string(code) + " ")) << finishes;
    EXPECT_TRUE(has(faces, std::string("仕上 ") + code)) << faces;  // lane plainplan1: in the room's heading, once (they were ○ scattered over the faces)
    EXPECT_TRUE(has(plan, code)) << plan;
  }
  EXPECT_TRUE(has(table, "壁の仕上げ"));
  EXPECT_FALSE(has(words(set("submit"), "仕上げ表"), "WF"));  // the permit's as it was
}

// ---- 6. a door's frame and leaf cut at its jambs, by the sizes given
TEST_F(DetailRest2, TheJambsHaveTheFrameAndTheLeafOfTheModel) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  const std::string wall = ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids").at(0);
  ok("create_room", {{"at", {1800, 1800}}, {"name", "居間"}});
  ok("create_room", {{"at", {5400, 1800}}, {"name", "寝室"}});
  ok("place_openings", {{"host", wall}, {"at", {3640, 1800, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
  const auto door = [&]() -> std::optional<doc::PartialDetail> {
    for (auto& d : doc::partialDetails(m.document()))
      if (has(d.name, "室内の戸")) return d;
    return std::nullopt;
  };
  const auto fit = [&](json f) { ok("set_opening_fittings", {{"host", wall}, {"openings", {1}}, {"fitting", f}}); };
  fit({{"type", "swing_single"}});
  auto d = door();
  ASSERT_TRUE(d);
  const auto note = [&] {
    std::string out;
    for (const auto& n : d->view.calculationNotes) out += n + "\n";
    return out;
  };
  EXPECT_FALSE(has(note(), "未入力")) << note();
  EXPECT_TRUE(has(note(), "標準の納まりで描いた所")) << note();
  fit({{"type", "swing_single"}, {"frame", 24}, {"leaf", 36}});
  d = door();
  ASSERT_TRUE(d);
  // Beside each jamb the frame's 24 through the wall, and the leaf 36 thick (the plan: u along the wall, v through it).
  // (What stands before a part hides its outline there: the edges by their line and what they span in all.)
  const auto pairs = [&](bool upright, double apart, double lo, double hi) {
    std::vector<std::array<double, 3>> edges;  // where, from, to
    const auto edge = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
      const double at = upright ? p.X() : p.Y(), other = upright ? q.X() : q.Y(), a = upright ? p.Y() : p.X(), b = upright ? q.Y() : q.X();
      if (std::abs(at - other) > 0.01) return;
      for (auto& e : edges)
        if (std::abs(e[0] - at) < 0.01) {
          e[1] = std::min({e[1], a, b}), e[2] = std::max({e[2], a, b});
          return;
        }
      edges.push_back({at, std::min(a, b), std::max(a, b)});
    };
    for (const Item& i : d->view.items) {
      if ((i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) || i.pen != draw::Pen::Cut) continue;
      for (std::size_t k = 1; k < i.points.size(); ++k) edge(i.points[k - 1], i.points[k]);
      if (i.closed && i.points.size() > 2) edge(i.points.back(), i.points.front());
    }
    int n = 0;
    for (const auto& p : edges)
      for (const auto& q : edges)
        n += std::abs(q[0] - p[0] - apart) < 0.1 && p[2] - p[1] > lo && p[2] - p[1] < hi && q[2] - q[1] > lo && q[2] - q[1] < hi;
    return n;
  };
  EXPECT_GE(pairs(true, 24, 100, 1e9), 2);
  EXPECT_GE(pairs(false, 36, 50, 1e9), 1);
  // The frame's depth and its ちり, once given: drawn that deep, and said.
  const auto cell = [&] {
    for (const auto& r : d->table.rows)
      if (has(r[0], "見込み・ちり")) return r[1];
    return std::string();
  };
  EXPECT_EQ(cell(), "材 標準・見付 24・見込み 標準・ちり 標準");
  fit({{"type", "swing_single"}, {"frame", 24}, {"leaf", 36}, {"frame_depth", 160}, {"reveal", 10}});
  d = door();
  ASSERT_TRUE(d);
  EXPECT_EQ(cell(), "材 標準・見付 24・見込み 160・ちり 10");
  EXPECT_FALSE(has(note(), "枠の見込みは壁の厚さで描いた")) << note();
  EXPECT_GE(pairs(true, 24, 159.9, 1e9), 2);
  EXPECT_FALSE(run("set_opening_fittings", {{"host", wall}, {"openings", {1}}, {"fitting", {{"type", "swing_single"}, {"frame_depth", 3}}}}).value("ok", true));
}
