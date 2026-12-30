// Lane codereview14 (docs/lanes/codereview14.md): the defects found in what base495 to base513 added, each on a small model
// where the code before it gave another answer. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "sbr/WallSupport.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct CodeReview14 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json step(const std::string& command, json args) { return json{{"command", command}, {"args", args}}; }
  static std::string kind(const Object& o) {
    const auto it = o.attributes.find("kind");
    return it == o.attributes.end() ? std::string() : it->second;
  }
  // One storey and the floor over it, with its frame.
  void house(json inputs = {{"roof", "gable"}}) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 624}}, {{"name", "2FL"}, {"elevation", 3524}}, {{"name", "RFL"}, {"elevation", 6324}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {3640, 3640}}, {"y_spacings", {3640}}});
    for (const double z : {624.0, 3524.0})
      ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"base", z}, {"height", 2800}});
    ok("generate_frame", {{"from_walls", true}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
};
}  // namespace

// ---- the tables

// The floor's boards are the frame's, shown or not: hiding the frame must not turn the table's row into 「構成 未入力」.
TEST_F(CodeReview14, TheFloorsBoardsAreToldWithTheFrameHidden) {
  house();
  std::optional<Bnd_Box> board;
  std::string frame;
  for (const Object& o : m.document().objects()) {
    if (kind(o) == "floor_sheathing" && !board) board = m.document().worldBounds(o);
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (group && !group->constructionFrame.empty()) frame = o.id;
  }
  ASSERT_TRUE(board && !frame.empty());
  const double top = board->CornerMax().Z(), thick = top - board->CornerMin().Z();
  ok("create_slab", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}})}, {"top", top}, {"thickness", thick}});
  const auto words = [&] {
    std::string all;
    for (const auto& r : buildUpTable(m.document()).rows)
      if (r[1] == "床の構造") all += r[2];
    return all;
  };
  const std::string shown = words();
  ASSERT_TRUE(has(shown, "床下地合板（架構）")) << shown;
  ok("set_visible", {{"ids", {frame}}, {"visible", false}});
  EXPECT_EQ(words(), shown);
}

// Two floors as thick as each other, of other boards: two rows, never one that tells the 2FL's as the 1FL's.
TEST_F(CodeReview14, TwoFloorsOfOtherBoardsAreTwoRows) {
  house({{"roof", "gable"}, {"sections", {{"floor_sheathing", "PLYWOOD-24"}}}});
  std::vector<std::pair<double, double>> boards;  // foot and top
  for (const Object& o : m.document().objects())
    if (kind(o) == "floor_sheathing") {
      const Bnd_Box b = m.document().worldBounds(o);
      boards.emplace_back(b.CornerMin().Z(), b.CornerMax().Z());
    }
  ASSERT_FALSE(boards.empty());
  const auto low = *std::min_element(boards.begin(), boards.end()), high = *std::max_element(boards.begin(), boards.end());
  ASSERT_GT(high.first - low.first, 1000);
  const auto slab = [&](double foot, double top) {
    ok("create_slab", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}})}, {"top", top}, {"thickness", top - foot}});
  };
  const auto rows = [&] {
    std::vector<std::string> all;
    for (const auto& r : buildUpTable(m.document()).rows)
      if (r[1] == "床の構造") all.push_back(r[2]);
    return all;
  };
  // Both 24 thick: the thinner boards with a finish of 12 up to the FL, the thicker alone.
  ASSERT_NEAR(low.second - low.first, 12, 0.5);
  ASSERT_NEAR(high.second - high.first, 24, 0.5);
  const double t = 24;
  slab(low.first, low.first + t);
  const auto one = rows();
  slab(high.first, high.first + t);
  const auto two = rows();
  ASSERT_EQ(one.size(), 1u);
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  slab(high.first, high.first + t);
  const auto other = rows();
  ASSERT_EQ(other.size(), 1u);
  ASSERT_NE(one[0], other[0]) << "the model must tell the two apart";
  EXPECT_EQ(two, (std::vector<std::string>{one[0], other[0]}));
}

// The pipes through the foundation: one that bends just over the stem's line is told, one that goes under it all is not.
TEST_F(CodeReview14, ThePipesThroughTheStemAreToldByWhereTheyGo) {
  house();
  std::string frame;
  for (const Object& o : m.document().objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (group && !group->constructionFrame.empty()) frame = o.id;
  }
  ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "strip"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double foot = 0;
  for (const Object& o : m.document().objects())
    if (kind(o).rfind("foundation_", 0) == 0 && !o.shape.IsNull()) foot = std::min(foot, m.document().worldBounds(o).CornerMin().Z());
  ASSERT_LT(foot, 0);
  const auto told = [&](json points) {
    ok("set_pipe_run", {{"system", "drain"}, {"size", "VU100"}, {"points", points}});
    auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
    spec.paperScale = 50, spec.workInFull = true;
    const auto v = draw::makeView(m.document(), spec);
    std::string note;
    if (v)
      for (const std::string& n : v->calculationNotes)
        if (n.rfind("配管が基礎の立上りを貫通する所：", 0) == 0) note = n;
    EXPECT_TRUE(m.undo());
    return note;
  };
  const std::string straight = told({{1000, 1000, 300}, {1000, -1500, 250}});
  ASSERT_TRUE(has(straight, "VU100")) << straight;
  EXPECT_EQ(told({{1000, 1000, 300}, {1000, 0, 280}, {1000, -1500, 250}}), straight);
  EXPECT_EQ(told({{1000, 1000, foot - 300}, {1000, -1500, foot - 350}}), "");
}

// ---- the command layer

// A step's own short answer names what it left out; the batch's short answer must not lose those names.
TEST_F(CodeReview14, AShortBatchKeepsTheNamesOfWhatAStepLeftOut) {
  house();
  const json alone = ok("check_structure", {{"brief", true}});
  ASSERT_FALSE(alone["left_out"].empty()) << alone.dump().substr(0, 900);
  const json batch = ok("batch", {{"brief", true}, {"commands", {step("check_structure", json::object())}}});
  const std::string left = batch["results"][0]["result"].value("left_out", json::array()).dump();
  for (const json& name : alone["left_out"]) EXPECT_TRUE(has(left, name.get<std::string>())) << name << " / " << left;
}

// ---- openings

// A catalog's door chosen by its type's name with the hinge's side given: the side given, not the one it had.
TEST_F(CodeReview14, AHandGivenWithATypesNameIsTaken) {
  constexpr const char* kInterior = "lixil-interior-rashissa-door-standard-hata-07720";
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {5000, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
  for (const double x : {1200.0, 3600.0})
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {x, 0, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", wall}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}}});
  ok("set_opening_sash", {{"host", wall}, {"index", 1}, {"product", kInterior}});
  const std::string type = ok("opening_sashes", {{"host", wall}})["openings"][0]["label"];
  ok("change_opening_type", {{"only", {{"host", wall}, {"opening", 2}}}, {"fitting", {{"type_name", type}, {"hinge", "right"}}}});
  const auto list = m.openings(wall);
  ASSERT_TRUE(list);
  const json all = json::parse(m.document().find(wall)->attributes.at("opening_fittings"));
  for (const auto& o : *list)
    if (o.index == 2) EXPECT_EQ(all.at(o.id).value("hinge", std::string()), "right") << all.dump();
}

// An opening for a stair is none of the ordinary marks', though it is as large as one of them.
TEST_F(CodeReview14, AStairsOpeningTakesNoOrdinaryMark) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2940}}}}});
  ok("create_wall", {{"points", {{-100, -2000}, {4000, -2000}, {4000, 2130}, {-100, 2130}, {-100, -2000}}}, {"type", "exterior_siding"}, {"height", 2700}});
  const std::string wall = ok("create_wall", {{"points", {{0, 65}, {2600, 65}}}, {"type", "interior_board"}, {"height", 2700}})["ids"][0];
  ok("create_stair", {{"path", {{2145, 520}, {390, 520}, {390, -390}, {2145, -390}}}, {"base", 0}, {"rise", 2940}, {"width", 780}, {"risers", 14}, {"turns", "landing"}});
  ok("place_openings", {{"host", wall}, {"at", {1900, 200, 300}}, {"width", 780}, {"height", 1470}, {"sill", 100}});
  ok("place_openings", {{"host", wall}, {"at", {390, 200, 1330}}, {"width", 780}, {"height", 1470}, {"sill", 1230}});
  const auto all = openingSchedule(m.document());
  int stairs = 0, plain = 0;
  for (const auto& r : all.rows) (r.forStair ? stairs : plain) += 1;
  ASSERT_EQ(stairs, 1);
  ASSERT_EQ(plain, 1);
  for (const auto& r : all.rows) EXPECT_EQ(r.mark.empty(), r.forStair) << r.mark;
  ok("change_opening_type", {{"mark", "O1"}, {"width", 700}});
  for (const auto& r : openingSchedule(m.document()).rows) EXPECT_NEAR(r.width, r.forStair ? 780 : 700, 0.5);
}

// The frame's depth and its ちり given: the glass and the leaf stand in the frame, not where the middle of the wall is.
TEST_F(CodeReview14, TheGlassAndTheLeafStandInTheFrame) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}})["ids"];
  std::string host;
  for (const auto& id : walls)
    if (host.empty() && run("place_openings", {{"host", id}, {"at", {1820, 0, 1400}}, {"width", 800}, {"height", 1000}, {"sill", 900}}).value("ok", false)) host = id;
  ASSERT_FALSE(host.empty());
  for (const char* type : {"window", "sliding_double", "swing_single", "swing_double", "projected", "double_hung", "fixed", "awning"}) {
    SCOPED_TRACE(type);
    if (!run("set_opening_fittings", {{"host", host}, {"openings", {1}}, {"fitting", {{"type", type}, {"frame_depth", 90}, {"reveal", 10}}}}).value("ok", false)) continue;
    double f0 = 1e9, f1 = -1e9, g0 = 1e9, g1 = -1e9;
    for (const auto& s : draw::fittingSolids(m.document())) {
      if (s.part != std::string("frame") && s.part != std::string("glass") && s.part != std::string("leaf") && s.part != std::string("sash")) continue;
      Bnd_Box b;
      BRepBndLib::AddOptimal(s.shape, b, false, false);
      double& lo = s.part == std::string("frame") ? f0 : g0;
      double& hi = s.part == std::string("frame") ? f1 : g1;
      lo = std::min(lo, b.CornerMin().Y()), hi = std::max(hi, b.CornerMax().Y());
    }
    ASSERT_NEAR(f1 - f0, 90, 0.5);
    EXPECT_GE(g0, f0 - 0.5);
    EXPECT_LE(g1, f1 + 0.5);
  }
}

// ---- the pipes

struct CodeReview14Pipes : CodeReview14 {
  std::string low, high;
  std::string fixture(double x, double y, double z) {
    std::vector<std::string> before;
    for (const auto& f : fixturesIn(m.document())) before.push_back(f.id);
    ok("place_fixture", {{"product", "pf-6464"}, {"position", {x, y, z}}, {"front", {0, -1}}});
    for (const auto& f : fixturesIn(m.document()))
      if (std::find(before.begin(), before.end(), f.id) == before.end()) return f.id;
    ADD_FAILURE() << "no fixture";
    return {};
  }
  void storeys() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-900, 1500}}}}}, {"source", "架空"}});
  }
  std::string pipe(const char* system, json points) { return ok("set_pipe_run", {{"system", system}, {"points", points}}).value("id", std::string()); }
  PipeRun of(const std::string& id) {
    for (const PipeRun& r : pipeRunsIn(m.document()))
      if (r.id == id) return r;
    ADD_FAILURE() << "no run " << id;
    return {};
  }
};

// One fixture over another: a pipe joins the one of its own storey.
TEST_F(CodeReview14Pipes, APipeJoinsTheFixtureOfItsOwnStorey) {
  storeys();
  low = fixture(1000, 3000, 0), high = fixture(1000, 3000, 2900);
  ok("set_fixture_plumbing", {{"id", high}, {"drain", {{"side_mm", -200}, {"back_mm", 150}}}});
  const std::string run = pipe("drain", {{1000, 3000, 0}, {1000, 3000, -300}, {1000, 1500, -300}, {-900, 1500, -300}});
  EXPECT_EQ(of(run).from, low);
  EXPECT_NEAR(of(run).points.front().Z(), 0, 0.5);
  // Under the upper floor: still the upper one's.
  const std::string upper = pipe("drain", {{1000, 3000, 2750}, {1000, 1500, 2750}, {-300, 1500, 2750}});
  EXPECT_EQ(of(upper).from, high);
  // Copied up alone, it is not the lower fixture's any more.
  ok("delete", {{"ids", {upper}}});
  const auto had = pipeRunsIn(m.document()).size();
  ok("copy_array", {{"ids", {run}}, {"vector", {0, 0, 2900}}, {"count", 1}});
  ASSERT_EQ(pipeRunsIn(m.document()).size(), had + 1);
  for (const PipeRun& r : pipeRunsIn(m.document()))
    if (r.id != run) EXPECT_EQ(r.from, high);
}

// The height a person gave the end of a drain (a wall outlet's) stays: the place given for the drain is one on plan.
TEST_F(CodeReview14Pipes, ADrainsEndKeepsTheHeightDrawn) {
  storeys();
  low = fixture(1000, 3000, 0);
  ok("set_fixture_plumbing", {{"id", low}, {"drain", {{"side_mm", -200}, {"back_mm", 0}}}});
  const std::string run = pipe("drain", {{800, 3320, 450}, {800, 3320, -300}, {800, 1500, -300}, {-900, 1500, -300}});
  EXPECT_EQ(of(run).from, low);
  EXPECT_NEAR(of(run).points.front().Z(), 450, 0.5);
}

// A pipe with no length in plan, and one whose fixture comes to its other end: neither stays joined to a fixture that is elsewhere.
TEST_F(CodeReview14Pipes, NoPipeIsLeftJoinedToAFixtureThatWentAway) {
  storeys();
  low = fixture(1000, 3000, 0);
  const std::string upright = pipe("water", {{1000, 3000, -300}, {1000, 3000, 0}});
  const std::string level = pipe("drain", {{1000, 3000, -300}, {-900, 3000, -300}});
  ASSERT_EQ(of(level).from, low);
  ASSERT_TRUE(of(upright).from == low || of(upright).to == low);
  const auto undo = m.history().undoCount();
  ok("move", {{"ids", {low}}, {"vector", {-1900, 0, 0}}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  EXPECT_NEAR(of(upright).points.front().X(), -900, 0.5) << "it goes along whole";
  EXPECT_NE(of(level).from, low) << "it can no longer reach: joined to nothing, and told";
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(of(level).from, low);
  EXPECT_NEAR(of(upright).points.front().X(), 1000, 0.5);
}

// A plan with its pipes is mirrored, the copy's pipes joined to the copy's fixtures.
TEST_F(CodeReview14Pipes, AFixtureAndItsPipeAreMirrored) {
  storeys();
  low = fixture(1000, 3000, 0);
  const std::string run = pipe("drain", {{1000, 3000, -300}, {1000, 1500, -300}, {-900, 1500, -300}});
  ok("mirror", {{"ids", {low, run}}, {"point", {3000, 0, 0}}, {"normal", {1, 0, 0}}, {"copy", true}});
  std::string copied;
  for (const auto& f : fixturesIn(m.document()))
    if (f.id != low) copied = f.id;
  ASSERT_FALSE(copied.empty());
  int found = 0;
  for (const PipeRun& r : pipeRunsIn(m.document()))
    if (r.id != run) {
      ++found;
      EXPECT_EQ(r.from, copied);
      EXPECT_NEAR(r.points.front().X(), 5000, 0.5);
      EXPECT_NEAR(r.points.back().X(), 6900, 0.5);
    }
  EXPECT_EQ(found, 1);
  EXPECT_EQ(of(run).from, low);
}

// Made a component and exploded: the pipe is the fixture's still.
TEST_F(CodeReview14Pipes, AnExplodedComponentsPipeIsJoinedToItsFixture) {
  storeys();
  low = fixture(1000, 3000, 0);
  const std::string run = pipe("drain", {{1000, 3000, -300}, {1000, 1500, -300}, {-900, 1500, -300}});
  const json made = ok("make_component", {{"ids", {low, run}}, {"name", "水まわり"}});
  ok("explode", {{"id", made.contains("id") ? made["id"] : made.at("instance")}});
  ASSERT_EQ(fixturesIn(m.document()).size(), 1u);
  ASSERT_EQ(pipeRunsIn(m.document()).size(), 1u);
  EXPECT_EQ(pipeRunsIn(m.document()).front().from, fixturesIn(m.document()).front().id);
}

// The cold and the hot pipe both come up at the tap: neither gets a second ○ beside it.
TEST_F(CodeReview14Pipes, TwoRisersAtOneTapAreDrawnOnce) {
  storeys();
  for (const double z : {0.0, 2900.0}) {
    ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", z}});
    ok("create_room", {{"at", {1800, 1000}}, {"name", "洗面室"}, {"base", z}});
  }
  high = fixture(1000, 3000, 2900);
  ok("set_fixture_plumbing", {{"id", high}, {"hot", "yes"}, {"tap", {{"side_mm", 100}, {"back_mm", 0}, {"height_mm", 850}}}, {"drain", {{"side_mm", -200}, {"back_mm", 150}}}});
  ok("place_device", {{"kind", "water_meter"}, {"position", {-900, -900, 0}}});
  ok("place_device", {{"kind", "water_heater"}, {"position", {-900, 3000, 0}}});
  ok("apply_pipe_routes", {{"systems", {"water", "hot_water"}}});
  for (const double scale : {50.0, 100.0}) {
    SCOPED_TRACE(scale);
    draw::ViewSpec spec = draw::planView(2900 + 1100);
    spec.depth = 1500, spec.mep = true, spec.paperScale = scale;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    int down = 0;
    for (const auto& mark : view->bracingMarks) {
      down += has(mark.text, "下の階へ");
      EXPECT_FALSE(has(mark.text, "立上り")) << mark.text;
    }
    EXPECT_EQ(down, 1);
  }
}

// And two a little apart, neither under the other's word.
TEST_F(CodeReview14Pipes, TwoRisersSideBySideAreToldOnce) {
  storeys();
  for (const double z : {0.0, 2900.0}) ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", z}});
  high = fixture(1000, 3000, 2900);
  pipe("water", {{1260, 2720, -300}, {1260, 2720, 3700}});
  pipe("hot_water", {{1260, 2870, -300}, {1260, 2870, 3700}});
  for (const PipeRun& r : pipeRunsIn(m.document())) ASSERT_TRUE(r.from == high || r.to == high);
  draw::ViewSpec spec = draw::planView(2900 + 1100);
  spec.depth = 1500, spec.mep = true, spec.paperScale = 50;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int down = 0;
  for (const auto& mark : view->bracingMarks) {
    down += has(mark.text, "下の階へ");
    EXPECT_FALSE(has(mark.text, "立上り")) << mark.text;
  }
  EXPECT_EQ(down, 1);
}

// ---- the works outside

struct CodeReview14Outside : CodeReview14 {
  void SetUp() override {
    ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    const auto site = m.createPolygon({gp_Pnt(-3000, -6000, -500), gp_Pnt(13000, -6000, -500), gp_Pnt(13000, 9000, -500), gp_Pnt(-3000, 9000, -500)}, "敷地");
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(SiteBoundary{*site, "架空の測量図"}));
  }
};

// The top and the foot of a retaining wall are no slope of the ground: 「1/0」 stood there.
TEST_F(CodeReview14Outside, AStepOfTheGroundIsNoSlope) {
  ok("set_exterior_works", {{"works", json::array()}, {"none", {"paving"}}, {"heights", {{{"at", {8000, -5000}}, {"height_mm", 0}}, {{"at", {8400, -5000}}, {"height_mm", -1000}}}}});
  const auto made = draw::makeView(m.document(), exteriorPlanSpec());
  ASSERT_TRUE(made) << made.error();
  for (const auto& b : made->bracingMarks) EXPECT_NE(b.text, "1/0");
}

// A fence on a block wall whose own height is not given: 未入力, never 「フェンス 0」.
TEST_F(CodeReview14Outside, AFenceWithoutItsHeightIsToldAsNotGiven) {
  ok("set_site_fences", {{"fences", {{{"points", {{-2900, -5000}, {-2900, 8000}}}, {"structure", "cb_fence"}, {"status", "new"}, {"wall_height_mm", 800}, {"thickness_mm", 120}}}}});
  std::string said;
  for (const auto& s : exteriorSectionSheets(m.document())) {
    for (const auto& i : s.view.items)
      if (i.kind == draw::Item::Kind::Text) said += i.text;
    for (const auto& d : s.view.dimensions) said += ";" + d.text;
  }
  ASSERT_TRUE(has(said, "800")) << said;
  EXPECT_FALSE(has(said, "フェンス 0")) << said;
  EXPECT_TRUE(has(said, "フェンスの高さ")) << said;
}

// ---- the walls that count

struct CodeReview14Walls : CodeReview14 {
  json quantity() { return ok("check_wall_quantity"); }
  static json wall(const json& report, const std::string& id) {
    for (const auto& w : report.at("walls"))
      if (w.at("id") == id) return w;
    ADD_FAILURE() << "no wall " << id;
    return json::object();
  }
  int braces() const {
    int n = 0;
    for (const Object& o : m.document().objects()) n += kind(o) == "brace";
    return n;
  }
  void SetUp() override { ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"}}); }
};

// A small window high in the wall of a 筋かい and a 準耐力壁: the 準耐力壁 is off, the 筋かい passes under the window and counts.
// Taking the 準耐力壁 out must leave the other's 筋かい in the frame.
TEST_F(CodeReview14Walls, TakingASemiBearingWallOutLeavesTheBraceBesideIt) {
  const int stood = braces();
  ok("place_openings", {{"at", {250, 7280, 5900}}, {"width", 300}, {"height", 300}, {"sill", 2200}});
  const json before = quantity();
  ASSERT_EQ(before.value("walls_off", json::array()).size(), 1u) << before.value("walls_off", json::array()).dump();
  const std::string off = before["walls_off"][0]["id"];
  ASSERT_EQ(off, "s42");
  ASSERT_TRUE(wall(before, "w41").at("reasons").empty()) << wall(before, "w41").dump();
  const json seen = ok("fit_bearing_walls", {{"preview", true}});
  ok("fit_bearing_walls", {{"preview", false}, {"expected_revision", seen.at("revision")}});
  const json after = quantity();
  EXPECT_EQ(braces(), stood);
  EXPECT_TRUE(wall(after, "w41").at("reasons").empty()) << wall(after, "w41").at("reasons").dump();
  EXPECT_FALSE(after.contains("walls_off"));
}

// What the screen marks as off is what the calculation leaves out, and no other.
TEST_F(CodeReview14Walls, TheScreenMarksTheWallsTheCalculationLeavesOut) {
  const auto same = [&] {
    std::vector<std::string> told;
    for (const auto& w : quantity().value("walls_off", json::array())) told.push_back(w.at("text"));
    EXPECT_EQ(construction::bearingWallsOff(m.document()), told);
    return told.size();
  };
  EXPECT_EQ(same(), 0u);
  ok("place_openings", {{"at", {250, 7280, 5900}}, {"width", 300}, {"height", 300}, {"sill", 2200}});
  EXPECT_EQ(same(), 1u);
  ASSERT_TRUE(m.undo());
  ok("place_openings", {{"at", {455, 7280, 5900}}, {"width", 600}, {"height", 900}, {"sill", 900}});  // through the brace too
  EXPECT_EQ(same(), 2u);
}

// ---- the beams

struct CodeReview14Beams : CodeReview14 {
  std::vector<std::string> girders;
  std::string column;
  std::string member(const char* role, json a, json b, double width, double depth) {
    json args = {{"role", role}, {"start", a}, {"end", b}, {"section", {{"kind", "rectangle"}, {"width", width}, {"depth", depth}}}, {"material_class", "timber"}};
    if (std::string(role) != "column") args["anchor"] = {{"across", "center"}, {"up", "top"}};
    return ok("create_member", args).value("id", std::string());
  }
  // Two girders of 3,640, a column under the middle of each, 200 mm short: they hold only by a 受け金物.
  void model(double load) {
    girders.clear();
    for (const double y : {0.0, 1820.0}) {
      for (const double x : {0.0, 3640.0}) member("column", {x, y, 540}, {x, y, 2760}, 120, 120);
      girders.push_back(member("girder", {0, y, 3000}, {3640, y, 3000}, 120, 240));
    }
    column = member("column", {1820, 0, 540}, {1820, 0, 2560}, 120, 120);
    ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 1820}, {0, 1820}}}, {"top", 3000}, {"thickness", 24}});
    inputs(load);
  }
  void inputs(double load) {
    const auto value = [](double v) { return json{{"n_m2", v}, {"source", "計算テストの仮の値"}}; };
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", "計算テストの仮の値"}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", value(200)}, {"floor", value(load)}, {"floor_upper", value(load)}, {"floor_beam_upper", value(100)}}}});
  }
  void seat(double kn) {
    ok("set_frame_joints", {{"ids", {column}}, {"spec", "beam_seat_hardware"}, {"product", "架空の受け金物 U"}, {"source", "計算テストの仮の値"}, {"capacity_kn", kn}});
  }
  json beam(std::size_t which) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(girders[which])) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no girder";
    return json::object();
  }
};

// The 受け金物 is one column's. Its copy has none until a person gives it one: a support nobody gave halves the beam's span.
TEST_F(CodeReview14Beams, TheHardwareOfOneColumnIsNotItsCopys) {
  model(400);
  ok("set_attribute", {{"ids", {column}}, {"key", "frame_key"}, {"value", "column/9/9/1"}});  // (as the frame marks its own)
  seat(100);
  ASSERT_NEAR(beam(0).at("max_span_mm").get<double>(), 1820, 1) << beam(0).dump();
  ASSERT_NEAR(beam(1).at("max_span_mm").get<double>(), 3640, 1);
  ok("copy_array", {{"ids", {column}}, {"vector", {0, 1820, 0}}, {"count", 1}});
  const auto held = [&](std::size_t i) { return beam(i).contains("seats") && !beam(i).at("seats").empty(); };
  EXPECT_FALSE(held(1)) << beam(1).dump();
  // Whose it is cannot be told by the number they share: none is counted, and that is said; given again to one, it is that one's.
  EXPECT_FALSE(held(0));
  EXPECT_TRUE(has(json::parse(allBeamChecks(m.document())).at("assumptions").dump(), "同じ番号の柱"));
  seat(100);
  EXPECT_TRUE(held(0)) << beam(0).dump();
  EXPECT_FALSE(held(1)) << beam(1).dump();
  // The copy taken away: it is still that column's; and given again, or taken off, it is so once.
  std::vector<ObjectId> copies;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second == "column/9/9/1" && o.id != column) copies.push_back(o.id);
  ASSERT_EQ(copies.size(), 1u);
  ok("delete", {{"ids", copies}});
  EXPECT_TRUE(held(0)) << beam(0).dump();
  ok("set_frame_joints", {{"ids", {column}}, {"spec", ""}});
  EXPECT_FALSE(held(0)) << beam(0).dump();
}

// Both the 受け金物 and the beam itself are over: both are told. The larger hardware alone would not do.
TEST_F(CodeReview14Beams, ABeamOverItselfIsToldBesideItsHardware) {
  model(20000);
  seat(1000);
  const json alone = beam(0);
  ASSERT_EQ(alone.at("status"), "over") << alone.dump();
  ASSERT_TRUE(has(alone.at("fix"), "せいを")) << alone.dump();
  seat(1);
  const json both = beam(0);
  EXPECT_TRUE(has(both.at("fix"), "受け金物")) << both.dump();
  EXPECT_TRUE(has(both.at("fix"), "せいを")) << both.at("fix");
}

// Two girders cross over one column with a 受け金物: what it carries is the two together, not each on its own.
TEST_F(CodeReview14Beams, TheHardwareCarriesBothBeamsOverIt) {
  for (const double x : {0.0, 1820.0, 3640.0})
    for (const double y : {0.0, 1820.0, 3640.0})
      if (x != 1820 || y != 1820) member("column", {x, y, 540}, {x, y, 2760}, 120, 120);
  girders = {member("girder", {0, 1820, 3000}, {3640, 1820, 3000}, 120, 240), member("girder", {1820, 0, 3000}, {1820, 3640, 3000}, 120, 240)};
  for (const double v : {0.0, 3640.0}) member("girder", {0, v, 3000}, {3640, v, 3000}, 120, 240), member("girder", {v, 0, 3000}, {v, 3640, 3000}, 120, 240);
  column = member("column", {1820, 1820, 540}, {1820, 1820, 2560}, 120, 120);
  ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}}}, {"top", 3000}, {"thickness", 24}});
  inputs(400);
  seat(1000);
  double each[2] = {0, 0}, all = 0;
  for (const std::size_t i : {0, 1}) {
    const json b = beam(i);
    ASSERT_EQ(b.at("seats").size(), 1u) << b.dump();
    each[i] = b.at("seats")[0].value("own_force_kn", b.at("seats")[0].at("force_kn").get<double>());
    all += each[i];
  }
  ASSERT_GT(std::min(each[0], each[1]), 0.1) << each[0] << " " << each[1];
  seat((all + std::max(each[0], each[1])) / 2);
  EXPECT_EQ(beam(0).at("status"), "over") << beam(0).dump();
  EXPECT_EQ(beam(1).at("status"), "over") << beam(1).dump();
  seat(all * 1.02);
  EXPECT_EQ(beam(0).at("status"), "within") << beam(0).dump();
}
