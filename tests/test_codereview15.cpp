// Lane codereview15 (docs/lanes/codereview15.md): where the twelve branches of base514 meet, each on a small model where the code
// before it gave another answer. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct CodeReview15 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string foundation;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void frame() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    foundation = ok("generate_foundation", {{"inputs", {{"type", "strip"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  double top() {
    for (const Object& o : m.document().objects())
      if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) return json::parse(it->second).at("top_z").get<double>();
    return 0;
  }
  std::string pipe(const char* system, json points, json more = json::object()) {
    json a{{"system", system}, {"points", points}};
    a.update(more);
    return ok("set_pipe_run", a).value("id", std::string());
  }
  std::vector<PipeClash> stems() {
    std::vector<PipeClash> out;
    for (PipeClash& c : pipeClashes(m.document()))
      if (c.kind == "stem") out.push_back(std::move(c));
    return out;
  }
  std::string review() {
    for (const auto& r : mepReview(m.document()))
      if (has(r.item, "当たり")) return r.state + "|" + r.details;
    return {};
  }
  void walls() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}});
  }
};
}  // namespace

// ---- the pipes and the foundation: 「配管と構造の当たり」 and 「基礎を貫くスリーブ」 are of one and the same place

// The stem's row says which sleeve it is and what of it is still open; given both, it is no more told as to be decided. It is not
// told as allowed either: that is the structure's designer's.
TEST_F(CodeReview15, AStemsClashAndItsSleeveSayOneThing) {
  frame();
  const double z = top() - 200;
  const std::string drain = pipe("drain", {{1365, -600, z}, {1365, 900, z}}, {{"size", "100φ"}});
  auto hits = stems();
  ASSERT_EQ(hits.size(), 1u);
  ASSERT_EQ(pipeSleeves(m.document()).sleeves.size(), 1u);
  EXPECT_TRUE(has(hits[0].decide, "S1")) << hits[0].decide;
  EXPECT_TRUE(has(hits[0].decide, "径と補強筋")) << hits[0].decide;
  EXPECT_TRUE(has(review(), "要確認|")) << review();

  ok("set_pipe_run", {{"id", drain}, {"sleeve", "150φ"}});
  EXPECT_TRUE(has(stems()[0].decide, "150φ") && has(stems()[0].decide, "の補強筋を決めて")) << stems()[0].decide;
  EXPECT_FALSE(has(stems()[0].decide, "径と補強筋")) << stems()[0].decide;

  ok("set_pipe_run", {{"id", drain}, {"sleeve_bars", "斜め 4-D13"}});
  const std::string given = stems()[0].decide;
  EXPECT_TRUE(has(given, "S1") && has(given, "150φ") && has(given, "斜め 4-D13")) << given;
  EXPECT_FALSE(has(given, "未入力")) << given;
  EXPECT_TRUE(has(given, "構造の設計者")) << given;
  EXPECT_TRUE(has(pipeClashTable(m.document()).rows.at(0).back(), "斜め 4-D13"));
  // What is still to be decided is counted apart from what is given; never told as a pass.
  EXPECT_TRUE(has(review(), "スリーブを入力済み 1")) << review();
  EXPECT_FALSE(has(review(), "合格") || has(review(), "適合")) << review();
  EXPECT_EQ(ok("list_pipe_runs").at("clashes").at(0).at("sleeve"), "S1");
}

// 「着工前に確かめる事」: what is near a sleeve names the sheet its row is on, and a sleeve not yet decided is one line there, not one
// of each table.
TEST_F(CodeReview15, BeforeTheWorkEachSleeveIsToldOnceWithItsSheet) {
  frame();
  const double z = top() - 200;
  pipe("water", {{910, -600, z}, {910, 700, z}}, {{"size", "20A"}});  // under a column
  const draw::Table sleeves = pipeSleeveTable(m.document()), clashes = pipeClashTable(m.document());
  ASSERT_EQ(sleeves.rows.size(), 1u);
  ASSERT_FALSE(clashes.rows.empty());
  std::vector<WorkPaper> papers(2);
  papers[0].number = "S-11", papers[0].name = sleeves.title, papers[0].tables = {&sleeves};
  papers[1].number = "M-06", papers[1].name = clashes.title, papers[1].tables = {&clashes};
  int near = 0, open = 0;
  for (const auto& r : beforeWorkTable(papers, siteFits(m.document())).rows) {
    // (the line's own open end, 「どこから → どこへ」, is another thing)
    if (!has(r[1], "柱の真下") && !(r[0] == "未入力" && (has(r[1], "スリーブ") || has(r[1], "決める事")))) continue;
    ++(r[0] == "未入力" ? open : near);
    EXPECT_EQ(r[3], "S-11") << r[1];
  }
  EXPECT_EQ(near, 1);
  EXPECT_EQ(open, 1);
}

// A line that ends in the stem is no sleeve: both say to take it out of the concrete.
TEST_F(CodeReview15, ALineThatEndsInTheStemIsNotToldToHaveASleeve) {
  frame();
  const double z = top() - 200;
  pipe("drain", {{1365, -600, z}, {1365, 0, z}}, {{"size", "100φ"}});
  ASSERT_TRUE(pipeSleeves(m.document()).sleeves.empty());
  ASSERT_EQ(pipeSleeves(m.document()).inside.size(), 1u);
  const auto hits = stems();
  ASSERT_EQ(hits.size(), 1u);
  EXPECT_FALSE(has(hits[0].decide, "スリーブの位置")) << hits[0].decide;
  EXPECT_TRUE(has(hits[0].decide, "コンクリートの外へ")) << hits[0].decide;
}

// Hiding the foundation (to look at the frame) leaves the sleeves in the table: the structure's clashes told them all along.
TEST_F(CodeReview15, TheSleevesAreToldWithTheFoundationHidden) {
  frame();
  const double z = top() - 200;
  pipe("drain", {{1365, -600, z}, {1365, 900, z}}, {{"size", "100φ"}});
  pipe("water", {{910, -600, z}, {910, 700, z}}, {{"size", "20A"}});
  const auto rows = pipeSleeveTable(m.document()).rows;
  ASSERT_EQ(rows.size(), 2u);
  ok("set_visible", {{"ids", {foundation}}, {"visible", false}});
  EXPECT_EQ(stems().size(), 2u);
  EXPECT_EQ(pipeSleeveTable(m.document()).rows, rows);
}

// ---- the small things of a wall (fitout1) and the edge of the stair's opening (workset2)

// A paper holder is no guard: with one put in the middle of the open edge, the place was told no more (both halves are short).
TEST_F(CodeReview15, APaperHolderIsNoGuardAtTheStairsEdge) {
  ASSERT_TRUE(loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_n.sbr"));
  const auto edge = [&] {
    std::string out;
    for (const SiteFit& f : siteFits(m.document()))
      if (f.kind == "stair_edge_open") out += f.text + "\n";
    return out;
  };
  const std::string before = edge();
  gp_Pnt at;
  for (const SiteFit& f : siteFits(m.document()))
    if (f.kind == "stair_edge_open") at = f.at;
  ASSERT_FALSE(before.empty());
  doc::FurnishingInput in;
  in.kind = "paper_holder", in.position = at, in.front = gp_Dir(1, 0, 0);
  const auto made = placeFurnishing(m, in);
  ASSERT_TRUE(made) << made.error();
  EXPECT_EQ(edge(), before);
  // A guard put there is one.
  ok("delete", {{"ids", {*made}}});
  in = {};
  in.kind = "guard", in.position = at, in.front = gp_Dir(1, 0, 0);
  const auto guard = placeFurnishing(m, in);
  ASSERT_TRUE(guard) << guard.error();
  EXPECT_NE(edge(), before);
}

// ---- the application's sheets

// How a bar is bent is the work's: the construction set asks for it, the application's sheet says it is not shown (and is not one
// 「未完」 more for it). The cover, which the law asks for, is asked for on both.
TEST_F(CodeReview15, HowTheBarsAreBentIsAskedForOnTheConstructionSetOnly) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto notes = [&](const json& rebar, bool works) {
    json in{{"type", "strip"}, {"frame", f.at("frame")}, {"rebar", rebar}};
    if (!foundation.empty()) ok("delete", {{"ids", {foundation}}});
    foundation = ok("generate_foundation", {{"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    std::string missing, all;
    const auto view = foundationDetailView(m.document(), works);
    if (!view) return std::pair{missing, all};
    for (const std::string& n : view->calculationNotes) (has(n, "未入力：") ? missing : all) += n + "\n";
    return std::pair{missing, all};
  };
  json rebar{{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}}, {"vertical", {{"bar", "D10"}, {"pitch", 300}, {"hook", true}}}};
  EXPECT_TRUE(has(notes(rebar, true).first, "かぶり") && has(notes(rebar, true).first, "曲げの内法"));
  EXPECT_TRUE(has(notes(rebar, false).first, "かぶり"));
  EXPECT_FALSE(has(notes(rebar, false).first, "曲げの内法")) << notes(rebar, false).first;
  EXPECT_TRUE(has(notes(rebar, false).second, "曲げの内法")) << notes(rebar, false).second;
}

// ---- a door's parts

// The frame set by its depth and its ちり: the 沓摺 is in it (its leaf over it), not where the middle of the wall is.
TEST_F(CodeReview15, TheThresholdIsInTheFrame) {
  walls();
  ok("place_openings", {{"at", {1800, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  std::string host;
  for (const auto& o : openingSchedule(m.document()).rows) host = o.host;
  ASSERT_FALSE(host.empty());
  ok("set_opening_fittings", {{"host", host}, {"openings", {1}},
                              {"fitting", {{"type", "swing_single"}, {"frame_depth", 90}, {"reveal", 10}, {"threshold", "kutsuzuri"}, {"threshold_height", 20}, {"threshold_width", 90}}}});
  std::optional<double> sill, jamb;
  for (const auto& s : draw::fittingSolids(m.document())) {
    Bnd_Box b;
    BRepBndLib::AddOptimal(s.shape, b, false, false);
    const double middle = (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
    if (s.part != std::string("frame")) continue;
    if (b.CornerMax().Z() < 100) sill = middle;
    else if (b.CornerMin().Z() < 100) jamb = middle;
  }
  ASSERT_TRUE(sill && jamb);
  EXPECT_NEAR(*sill, *jamb, 0.5);
}

// ---- what is asked for and cannot be made is told

TEST_F(CodeReview15, NoWaterHeaterNoReheatPipeAndToldSo) {
  walls();
  ok("place_fixture", {{"product", "lidea-1616"}, {"position", {1800, 1800, 0}}, {"front", {0, -1}}});
  const std::string bath = fixturesIn(m.document()).front().id;
  ok("set_fixture_plumbing", {{"id", bath}, {"reheat_outlet", {{"side_mm", 300}, {"back_mm", 200}, {"height_mm", 350}}}});
  const json told = ok("propose_pipe_routes", {{"systems", {"reheat"}}});
  EXPECT_TRUE(has(told.at("notes").dump(), "給湯器が無いので、追焚き")) << told.at("notes").dump();
}

// A camera on the outer wall (lane fitout1) is on the construction set's elevation (lane elevparts1) as the light beside it is.
TEST_F(CodeReview15, ACameraOutsideIsOnTheElevation) {
  walls();
  ok("place_openings", {{"at", {1800, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 1200}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  ok("place_device", {{"kind", "wall_light"}, {"position", {5200, -100, 2100}}, {"front", {0, -1}}});
  ok("place_device", {{"kind", "security_camera"}, {"position", {4000, -100, 2300}}, {"front", {0, -1}}});
  draw::ViewSpec spec = draw::elevationView(m.document(), 0);
  spec.paperScale = 100, spec.heightDims = true, spec.outerParts = true;
  const auto v = draw::makeView(m.document(), spec);
  ASSERT_TRUE(v) << v.error();
  std::string all;
  for (const auto& i : v->items) all += i.text + "\n";
  for (const auto& b : v->bracingMarks) all += b.text + "\n";
  EXPECT_TRUE(has(all, "外部の灯り")) << all;
  EXPECT_TRUE(has(all, "防犯カメラ")) << all;
}

// ---- the mirror

// A plan mirrored: the drawers are at the other end of the cabinet, the laying starts from the other corner and a slanted one
// runs the other way. Twice is as it was.
TEST_F(CodeReview15, TheMirrorTurnsTheDrawersAndTheLaying) {
  walls();
  const std::string room = Modeler::roomsIn(m.document()).front().id;
  ok("set_room_finish", {{"id", room}, {"floor", "フローリング t12"}, {"floor_direction", "45"}, {"floor_start", "bottom_left"}, {"ceiling", "杉板張り t10"}, {"ceiling_direction", "x"}, {"ceiling_start", "top_right"}});
  const std::string kitchen = ok("place_furnishing", {{"kind", "kitchen"}, {"position", {2000, 3400, 0}}, {"doors", 2}, {"drawers", 3}, {"drawer_side", "left"}}).at("id");
  const auto drawers = [&] { return json::parse(m.document().find(kitchen)->attributes.at("furnishing")).value("drawer_side", std::string()); };
  const auto finish = [&] { return roomFinishOf(*m.document().find(room)); };
  const auto before = m.document().worldBounds(*m.document().find(kitchen));
  const auto mirror = [&](json normal) { ok("mirror", {{"ids", {room, kitchen}}, {"point", {3185, 1820, 0}}, {"normal", normal}}); };
  mirror({1, 0, 0});
  EXPECT_EQ(drawers(), "right");
  EXPECT_EQ(finish().floorDirection, "135");
  EXPECT_EQ(finish().floorStart, "bottom_right");
  EXPECT_EQ(finish().ceilingDirection, "x");
  EXPECT_EQ(finish().ceilingStart, "top_left");
  mirror({1, 0, 0});
  EXPECT_EQ(drawers(), "left");
  EXPECT_EQ(finish().floorDirection, "45");
  EXPECT_EQ(finish().floorStart, "bottom_left");
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(kitchen)).CornerMin().X(), before.CornerMin().X(), 0.5);
  mirror({0, 1, 0});  // up and down
  EXPECT_EQ(finish().floorStart, "top_left");
  EXPECT_EQ(finish().floorDirection, "135");
  mirror({1, 1, 0});  // across a slant: x becomes y
  EXPECT_EQ(finish().ceilingDirection, "y");
}

// ---- saved, read, copied, undone

TEST_F(CodeReview15, WhatTheBranchesAddedIsKept) {
  walls();
  const std::string room = Modeler::roomsIn(m.document()).front().id;
  ok("set_room_finish", {{"id", room}, {"floor", "フローリング t12"}, {"floor_direction", "y"}, {"floor_start", "center"}, {"ceiling_direction", "135"}, {"ceiling_start", "top_left"}});
  ok("place_openings", {{"at", {1800, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  std::string host;
  for (const auto& o : openingSchedule(m.document()).rows) host = o.host;
  ok("set_opening_fittings", {{"host", host}, {"openings", {1}},
                              {"fitting", {{"type", "swing_single"}, {"frame_material", "スプルス"}, {"undercut", 10}, {"threshold", "kutsuzuri"}, {"threshold_height", 20}, {"threshold_width", 90},
                                           {"casing", "yes"}, {"casing_width", 60}, {"casing_thickness", 12}}}});
  ok("place_furnishing", {{"kind", "kitchen"}, {"position", {2000, 3400, 0}}, {"drawers", 3}, {"drawer_side", "left"}, {"shelf_type", "movable"}, {"tiers", 1}});
  ok("place_fixture", {{"product", "lidea-1616"}, {"position", {4800, 1800, 0}}, {"front", {0, -1}}});
  ok("set_fixture_plumbing", {{"id", fixturesIn(m.document()).front().id}, {"reheat_outlet", {{"side_mm", 300}, {"back_mm", 200}, {"height_mm", 350}}}});
  pipe("reheat", {{0, 0, -200}, {900, 0, -200}}, {{"size", "13A"}, {"sleeve", "50φ"}, {"sleeve_bars", "斜め 4-D13"}});
  ok("place_device", {{"kind", "floor_outlet"}, {"position", {2000, 1800, 0}}});
  const auto attributes = [](const Document& d) {
    std::map<std::string, std::map<std::string, std::string>> all;
    for (const Object& o : d.objects()) all[o.id] = {o.attributes.begin(), o.attributes.end()};
    return all;
  };
  const auto was = attributes(m.document());
  const std::string path = testing::TempDir() + "codereview15.sbr";
  ASSERT_TRUE(saveDocument(m.document(), path));
  Document back;
  ASSERT_TRUE(loadDocument(back, path));
  EXPECT_EQ(attributes(back), was);
  // A copy of it all has every one of the words, whatever its ids.
  std::vector<ObjectId> ids;
  for (const Object& o : m.document().objects())
    if (o.parent.empty()) ids.push_back(o.id);
  const auto count = [&](const char* key) {
    std::map<std::string, int> n;
    for (const Object& o : m.document().objects())
      if (const auto it = o.attributes.find(key); it != o.attributes.end() && !it->second.empty()) ++n[it->second];
    return n;
  };
  std::map<std::string, std::map<std::string, int>> one;
  for (const char* key : {"room_finish", "furnishing", "fixture_reheat", "pipe_sleeve", "pipe_sleeve_bars"}) {
    one[key] = count(key);
    EXPECT_FALSE(one[key].empty()) << key;
  }
  ok("copy_array", {{"ids", ids}, {"count", 1}, {"vector", {20000, 0, 0}}});
  for (const auto& [key, words] : one) {
    int total = 0, before = 0;
    for (const auto& [w, n] : count(key.c_str())) total += n;
    for (const auto& [w, n] : words) before += n;
    EXPECT_EQ(total, 2 * before) << key;
  }
  int doors = 0;
  for (const auto& o : openingSchedule(m.document()).rows) doors += has(o.edges, "スプルス") && has(o.edges, "60");
  EXPECT_EQ(doors, 2);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(attributes(m.document()), was);
}
