// Lane fuzz2 (docs/lanes/fuzz2.md): what the reading of the commands found, each in its fewest steps. Most were accepted and
// wrong in themselves (a copy that still belongs to the original, an object made again without its paint), which the checks
// of tools/fuzz/Sequence.h (undo, save, refusal) cannot see.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "TestHelpers.h"
#include "../tools/fuzz/Sequence.h"
#include "../tools/fuzz/Symbols.h"
#include "sbr/BearingWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/geom/Measure.h"

namespace {
using nlohmann::json;
using Sequence = sbr::fuzz::Run;  // (testing::Test has a Run of its own)
using sbr::fuzz::Step;

const std::string kFuzz = std::string(SBR_SOURCE_DIR) + "/tools/fuzz/";

std::string folder(const std::string& name) {
  const auto place = std::filesystem::temp_directory_path() / ("sbr_fuzz2_" + name);
  std::filesystem::remove_all(place);
  std::filesystem::create_directories(place);
  return place.u8string();
}

std::string all(const std::vector<sbr::fuzz::Find>& finds) {
  std::string out;
  for (const auto& f : finds) out += sbr::fuzz::findLine(f) + "\n";
  return out;
}

std::string smallHouse() {  // the small house of tools/fuzz/small_house.jsonl, saved
  static const std::string path = [] {
    const std::string place = folder("house_" + std::to_string(std::random_device{}()));
    Sequence run(place);
    for (const Step& s : sbr::fuzz::readSteps(kFuzz + "small_house.jsonl")) EXPECT_TRUE(run.take(s) || s.command == "make_ceilings") << s.command << ": " << run.lastAnswer();
    EXPECT_EQ(all(run.finds()), "");
    const std::string file = place + "/house.sbr";
    EXPECT_TRUE(run.modeler().save(file).ok());
    return file;
  }();
  return path;
}

// The steps on the small house (or the empty model), so many of them accepted, with nothing found.
void clean(const std::string& name, bool house, const std::vector<Step>& steps, int accepted, bool finish = false) {
  Sequence run(folder(name));
  if (house) ASSERT_TRUE(run.open(smallHouse()).ok());
  std::string refused;
  for (const Step& s : steps)
    if (!run.take(s)) refused += s.command + ": " + run.lastAnswer() + "\n";
  EXPECT_EQ(run.accepted(), accepted) << refused;
  if (finish) run.finish(false);
  EXPECT_EQ(all(run.finds()), "");
}

struct Asked {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", std::move(args)}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, std::move(args));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string box(double x) {
    return ok("create_box", {{"origin", {x, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}}).value("id", std::string());
  }
};
json step(const std::string& command, json args) { return json{{"command", command}, {"args", std::move(args)}}; }

sbr::doc::Object thing(Sequence& run, const std::string& kind, std::size_t n) {
  return *run.modeler().document().find(sbr::fuzz::idsOf(run.modeler(), kind).at(n));
}
Bnd_Box boxOf(Sequence& run, const std::string& kind, std::size_t n) { return run.modeler().document().worldBounds(thing(run, kind, n)); }
json levelsOf(std::initializer_list<json> list) { return json{{"levels", json::array_t(list)}}; }

json asked(sbr::api::CommandApi& api, const std::string& command, const json& args) {
  return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
}
json accepted(sbr::api::CommandApi& api, const std::string& command, const json& args) {
  const json r = asked(api, command, args);
  EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
  return r.value("result", json::object());
}
std::vector<std::string> kindIds(const sbr::doc::Modeler& m, const std::string& kind) {
  std::vector<std::string> out;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind) out.push_back(o.id);
  return out;
}
double topOf(const sbr::doc::Modeler& m, const std::string& id) { return m.document().worldBounds(*m.document().find(id)).CornerMax().Z(); }

struct Openings2 {  // a 5460 x 120 x 2700 wall along y = 0, its south face at y = -60
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  std::string wall;
  json call(const std::string& c, const json& a = json::object()) { return json::parse(api.execute(json{{"command", c}, {"args", a}}.dump())); }
  json ok(const std::string& c, const json& a = json::object()) {
    const json r = call(c, a);
    EXPECT_TRUE(r.value("ok", false)) << c << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  Openings2() { wall = ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"thickness", 120}, {"height", 2700}}).at("ids")[0]; }
  void window(double x = 2730, double width = 1650, double height = 1100, double sill = 800) {
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {x, -60, sill + height / 2}}, {"width", width}, {"height", height}, {"sill", sill}});
  }
  const sbr::doc::Object* ofKind(const std::string& kind, const std::string& otherThan = {}) {
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind && o.id != otherThan) return &o;
    return nullptr;
  }
};

struct Fz {  // plain commands, for what the generic checks of Sequence.h cannot see (wrong but consistent states)
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  double volume(const std::string& id) { return sbr::geom::volume(m.document().find(id)->shape); }
};

}  // namespace

// ---- batch, undo, history ----

// After more than 500 edits, undoing to the end says "saved": the rest is thrown away without asking
TEST(Fuzz2, UndoneToTheLimitIsNotSaved) {
  Asked a;
  const std::string id = a.box(0);
  for (int i = 0; i < 500; ++i) ASSERT_TRUE(a.m.rename(id, "n" + std::to_string(i)));
  int undone = 0;
  while (a.m.undo()) ++undone;
  EXPECT_EQ(undone, 500);  // 501 steps, the box's own dropped
  ASSERT_EQ(a.m.document().objects().size(), 1u);
  EXPECT_FALSE(a.m.history().isClean());
  EXPECT_FALSE(a.run("new_document").value("ok", true));
  EXPECT_EQ(a.m.document().objects().size(), 1u);
}

TEST(Fuzz2, NothingChangedAtTheLimitLeavesNoStep) {
  Asked a;
  const std::string id = a.box(0);
  for (int i = 0; i < 499; ++i) ASSERT_TRUE(a.m.rename(id, "n" + std::to_string(i)));
  ASSERT_EQ(a.m.history().undoCount(), 500u);
  const auto revision = a.m.history().revision();
  a.ok("rename", {{"id", id}, {"name", "n498"}});  // the name it has
  EXPECT_EQ(a.m.history().revision(), revision);
  ASSERT_TRUE(a.m.undo());
  EXPECT_EQ(a.m.document().find(id)->name, "n497");
}

// Undo of a batch that changes objects and then deletes them puts them back in another order
TEST(Fuzz2, ChangedThenDeletedInOneBatchComesBackInOrder) {
  Asked a;
  const std::string one = a.box(0), two = a.box(2000);
  a.box(4000);
  const std::string before = sbr::doc::serializeDocument(a.m.document());
  a.ok("batch", {{"commands", {step("set_tag", {{"id", one}, {"tag", "T"}}), step("set_tag", {{"id", two}, {"tag", "T"}}),
                               step("delete", {{"ids", {one, two}}})}}});
  ASSERT_EQ(a.m.document().objects().size(), 1u);
  ASSERT_TRUE(a.m.undo());
  ASSERT_EQ(a.m.document().objects().size(), 3u);
  EXPECT_EQ(a.m.document().objects()[0].id, one);
  EXPECT_EQ(a.m.document().objects()[1].id, two);
  EXPECT_EQ(sbr::doc::serializeDocument(a.m.document()), before);
}

// add_bearing_wall in a preview uses the trial kept from an earlier copy: old answer, and a pointer into a model that
// is gone
TEST(Fuzz2, TheTrialOfAnEarlierCopyIsNotUsed) {
  Asked a;
  a.ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", a.m.history().revision()}});
  const auto calculation = [&](const std::string& wallId) {
    const auto floor = [](const std::string& id) {
      return json{{"id", id}, {"name", id + "階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                  {"walls_complete", true}, {"plan", {{"x", {0, 5460}}, {"y", {0, 3640}}}}};
    };
    const json wall = {{"id", wallId}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {910, 0}},
                       {"height_mm", 2700}, {"verified", true}};
    a.ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                              {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                              {"floors", json::array({floor("1"), floor("2")})}, {"walls", json::array({wall})}}}});
  };
  std::optional<sbr::doc::Modeler> copy;
  const auto asked = [&] {
    copy.reset();
    copy.emplace();
    copy->copyFrom(a.m);
    return sbr::construction::addBearingWall(*copy, {{"from", "X4/Y2"}, {"to", "X4/Y3"}, {"storey", 1}, {"kind", "brace_45x90"}, {"verified", true}});
  };
  calculation("a");
  EXPECT_EQ(asked().value("id", std::string()), "bw1");
  calculation("bw7");  // as many objects as before; the next free number is 8 now
  EXPECT_EQ(asked().value("id", std::string()), "bw8");
}

// In a loose batch, one "$N" to a refused step throws the whole batch away
TEST(Fuzz2, AReferenceToARefusedStepRefusesThatStepAlone) {
  Asked a;
  const json done = a.ok("batch", {{"atomic", false},
                                   {"commands", {step("rename", {{"id", "none"}, {"name", "x"}}), step("set_tag", {{"id", "$1.id"}, {"tag", "T"}}),
                                                 step("set_tag", {{"id", "$99999999999999999999999.id"}, {"tag", "T"}}),
                                                 step("create_box", {{"origin", {0, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}})}}});
  ASSERT_EQ(done.value("results", json::array()).size(), 4u);
  EXPECT_FALSE(done["results"][1].value("ok", true));
  EXPECT_FALSE(done["results"][2].value("ok", true));
  EXPECT_EQ(done["results"][2].value("error", std::string()).find("stoul"), std::string::npos);
  EXPECT_TRUE(done["results"][3].value("ok", false));
  EXPECT_EQ(a.m.document().objects().size(), 1u);
}

// A refused move or rotate with keep_joins: false leaves the joints of walls switched off for the session
TEST(Fuzz2, ARefusedMoveLeavesTheJointsSwitchAsItWas) {
  Asked a;
  const std::string id = a.box(0);
  ASSERT_TRUE(a.m.keepWallJoins());
  EXPECT_FALSE(a.run("move", {{"ids", {id}}, {"keep_joins", false}}).value("ok", true));
  EXPECT_TRUE(a.m.keepWallJoins());
  a.m.setKeepWallJoins(true);
  EXPECT_FALSE(a.run("rotate", {{"ids", 5}, {"axis_origin", {0, 0, 0}}, {"angle", 90}, {"keep_joins", false}}).value("ok", true));
  EXPECT_TRUE(a.m.keepWallJoins());
}

// Saving inside a loose batch, then undo: the model counts as saved though the file is another
TEST(Fuzz2, SavedInsideABatchThenUndoneIsNotSaved) {
  Asked a;
  a.box(0);
  const std::string file = folder("saved_in_batch") + "/a.sbr";
  a.ok("batch", {{"atomic", false},
                 {"commands", {step("create_box", {{"origin", {2000, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}}),
                               step("save", {{"path", file}})}}});
  ASSERT_EQ(a.m.document().objects().size(), 2u);
  ASSERT_TRUE(a.m.undo());
  ASSERT_EQ(a.m.document().objects().size(), 1u);  // the file has two
  EXPECT_FALSE(a.m.history().isClean());
  EXPECT_FALSE(a.run("new_document").value("ok", true));
}

// preview and propose refuse a command that carries the expected_revision its own preview gave
TEST(Fuzz2, APreviewTakesTheRevisionItsModelHas) {
  Asked a;
  a.box(50000);
  json args = {{"inputs", {{"x_bays", 8}, {"y_bays", 4}}}};
  const json shown = a.ok("generate_frame", args);
  args.update(shown.at("apply"));  // preview: false, expected_revision
  ASSERT_NE(args.at("expected_revision"), 0);
  const json tried = a.ok("preview", {{"commands", json::array({step("generate_frame", args)})}});
  EXPECT_TRUE(tried.value("would_succeed", false)) << tried.value("error", std::string());
  EXPECT_TRUE(a.run("batch", {{"commands", json::array({step("generate_frame", args)})}}).value("ok", false));
}

// get_changes with a sequence from before a restart says "nothing changed"
TEST(Fuzz2, ASequenceNotReachedYetIsReadAgain) {
  Asked a;
  a.box(0);
  const json now = a.ok("query_objects", {{"limit", 1}});
  EXPECT_FALSE(a.ok("get_changes", {{"since", now.at("sequence")}}).value("full", true));
  EXPECT_TRUE(a.ok("get_changes", {{"since", 999999}}).value("full", false));
}

// ---- walls ----

// A copied wall still belongs to the roof and the sill of the original
TEST(Fuzz2, ACopiedWallBelongsToTheCopiedRoof) {
  Sequence run(folder("copied_roof"));
  const std::vector<Step> steps = {
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2400}}},
      {"create_roof", {{"outline", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}}, {"kind", "gable"}, {"height", 2400}}},
      {"fit_walls_to_roof", {{"roof", "@roof:0"}, {"walls", json::array({"@wall:0"})}}},
      {"copy_array", {{"ids", json::array({"@wall:0", "@roof:0"})}, {"vector", {20000, 0, 0}}, {"count", 1}}},
      {"move", {{"ids", json::array({"@wall:1"})}, {"vector", {10, 0, 0}}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_EQ(thing(run, "wall", 1).attributes.at("top_roof"), thing(run, "roof", 1).id);
  EXPECT_NEAR(boxOf(run, "wall", 1).CornerMax().Z(), boxOf(run, "wall", 0).CornerMax().Z(), 0.01);
  EXPECT_EQ(all(run.finds()), "");
}

TEST(Fuzz2, AWallCopiedOffItsSillHasNoSkirt) {
  Sequence run(folder("copied_skirt"));
  const std::vector<Step> steps = {
      {"create_box", {{"origin", {0, -52.5, 350}}, {"width", 4000}, {"depth", 105}, {"height", 150}}},
      {"set_attribute", {{"ids", json::array({"@Solid:0"})}, {"key", "kind"}, {"value", "sill"}}},
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", 500}}},
      {"copy_array", {{"ids", json::array({"@wall:0"})}, {"vector", {0, 0, 3000}}, {"count", 1}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMin().Z(), 350, 0.01);   // the original: down past its sill
  EXPECT_NEAR(boxOf(run, "wall", 1).CornerMin().Z(), 3500, 0.01);  // the copy: from its foot (3350 before)
  EXPECT_EQ(all(run.finds()), "");
}

// attach_to_levels lifts a wall by the height of its skirt, and takes the roof's cut along with a fitted wall
TEST(Fuzz2, AttachedToTheLevelItStandsOnAWallStays) {
  Sequence run(folder("attach_skirt"));
  const std::vector<Step> steps = {
      {"set_levels", levelsOf({json{{"name", "1FL"}, {"elevation", 500}}})},
      {"create_box", {{"origin", {0, -52.5, 350}}, {"width", 4000}, {"depth", 105}, {"height", 150}}},
      {"set_attribute", {{"ids", json::array({"@Solid:0"})}, {"key", "kind"}, {"value", "sill"}}},
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", 500}}},
      {"attach_to_levels", {{"ids", json::array({"@wall:0"})}, {"base", "1FL"}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_TRUE(thing(run, "wall", 0).attributes.count("sill_skirt"));
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMin().Z(), 350, 0.01);
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMax().Z(), 2900, 0.01);  // 3050 before
  EXPECT_EQ(all(run.finds()), "");
}

TEST(Fuzz2, AWallPutOnAnotherLevelStaysUnderItsRoof) {
  Sequence run(folder("attach_roof"));
  const std::vector<Step> steps = {
      {"set_levels", levelsOf({json{{"name", "1FL"}, {"elevation", 0}}, json{{"name", "M"}, {"elevation", 300}}})},
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2400}}},
      {"create_roof", {{"outline", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}}, {"kind", "gable"}, {"height", 2400}}},
      {"fit_walls_to_roof", {{"roof", "@roof:0"}, {"walls", json::array({"@wall:0"})}}},
      {"attach_to_levels", {{"ids", json::array({"@wall:0"})}, {"base", "M"}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMin().Z(), 300, 0.01);
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMax().Z(), 2424, 0.01);  // under the roof (0.4 x 60); 2724 before
  EXPECT_EQ(all(run.finds()), "");
}

// copy_storey: copied columns stay tied to the levels of the storey they came from
TEST(Fuzz2, CopiedColumnsAreOnTheLevelsOfTheirStorey) {
  Sequence run(folder("copied_columns"));
  const std::vector<Step> steps = {
      {"set_levels", levelsOf({json{{"name", "1FL"}, {"elevation", 0}}, json{{"name", "2FL"}, {"elevation", 3000}}, json{{"name", "3FL"}, {"elevation", 6000}}})},
      {"create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", json::array({3640})}, {"y_spacings", json::array({2730})}}},
      {"place_members_on_grid", {{"grid", "@Group:0"}, {"columns", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}}}, {"base_level", "1FL"}, {"top_level", "2FL"}}},
      {"copy_storey", {{"from", "1FL"}, {"to", "2FL"}}},
      {"set_levels", levelsOf({json{{"id", "@level:0"}, {"name", "1FL"}, {"elevation", 0}}, json{{"id", "@level:1"}, {"name", "2FL"}, {"elevation", 3000}},
                               json{{"id", "@level:2"}, {"name", "3FL"}, {"elevation", 6500}}})}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  ASSERT_EQ(sbr::fuzz::idsOf(run.modeler(), "column").size(), 8u);
  double top = 0;
  for (std::size_t i = 0; i < 8; ++i) top = std::max(top, boxOf(run, "column", i).CornerMax().Z());
  EXPECT_NEAR(top, 6500, 0.01);  // 6000 before
  EXPECT_EQ(all(run.finds()), "");
}

// What follows a wall or a slab does not go with it when levels move it, and jumps later
TEST(Fuzz2, WhatFollowsAWallGoesWithItsLevel) {
  Sequence run(folder("follow_level"));
  const std::vector<Step> steps = {
      {"set_levels", levelsOf({json{{"name", "1FL"}, {"elevation", 0}}})},
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2400}}},
      {"create_box", {{"origin", {1000, 60, 900}}, {"width", 600}, {"depth", 300}, {"height", 400}}},
      {"set_follow", {{"ids", json::array({"@Solid:0"})}, {"host", "@wall:0"}}},
      {"set_levels", levelsOf({json{{"id", "@level:0"}, {"name", "1FL"}, {"elevation", 300}}})}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMin().Z(), 300, 0.01);
  EXPECT_NEAR(boxOf(run, "Solid", 0).CornerMin().Z(), 1200, 0.01);  // 900 before
  EXPECT_EQ(all(run.finds()), "");
}

// set_wall_type leaves the old build-up's skirt under the wall
TEST(Fuzz2, TheSkirtGoesWithTheWallsBuildUp) {
  Sequence run(folder("type_skirt"));
  const std::vector<Step> steps = {
      {"create_box", {{"origin", {0, -52.5, 350}}, {"width", 4000}, {"depth", 105}, {"height", 150}}},
      {"set_attribute", {{"ids", json::array({"@Solid:0"})}, {"key", "kind"}, {"value", "sill"}}},
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", 500}}},
      {"set_wall_type", {{"ids", json::array({"@wall:0"})}, {"type", "exterior_lath_mortar"}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  // Core half 52.5 + 9 + 18 + 12 + 20 = 111.5 to the outer face, the 水切り 20 beyond it (115.5 before: the siding's).
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMax().Y(), 131.5, 0.01);
  ASSERT_TRUE(run.take({"set_wall_type", {{"ids", json::array({"@wall:0"})}, {"type", "interior_board"}}})) << run.lastAnswer();
  EXPECT_FALSE(thing(run, "wall", 0).attributes.count("sill_skirt"));
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMin().Z(), 500, 0.01);
  EXPECT_EQ(all(run.finds()), "");
}

// fit_walls_to_roof leaves the mitred corners at the old height; the next command on anything changes the walls
TEST(Fuzz2, WallsFittedToARoofHaveTheirCornersAtOnce) {
  Sequence run(folder("fit_corners"));
  const std::vector<Step> steps = {
      {"create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 3000}}}, {"thickness", 120}, {"height", 2400}}},
      {"create_roof", {{"outline", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}}, {"kind", "gable"}, {"height", 2400}}},
      {"fit_walls_to_roof", {{"roof", "@roof:0"}, {"walls", json::array({"@wall:0", "@wall:1"})}}},
      {"create_box", {{"origin", {9000, 0, 0}}, {"width", 600}, {"depth", 600}, {"height", 900}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  const std::string first = thing(run, "wall", 0).attributes.at("corner_mitre_made"), second = thing(run, "wall", 1).attributes.at("corner_mitre_made");
  ASSERT_TRUE(run.take({"move", {{"ids", json::array({"@Solid:0"})}, {"vector", {100, 0, 0}}}})) << run.lastAnswer();
  EXPECT_EQ(thing(run, "wall", 0).attributes.at("corner_mitre_made"), first);
  EXPECT_EQ(thing(run, "wall", 1).attributes.at("corner_mitre_made"), second);
  EXPECT_EQ(all(run.finds()), "");
}

// A wall released from a roof has lost its upper level, and a height given while it was fitted is thrown away
TEST(Fuzz2, AWallReleasedFromItsRoofIsOnItsLevelAgain) {
  Sequence run(folder("release_level"));
  const std::vector<Step> steps = {
      {"set_levels", levelsOf({json{{"name", "1FL"}, {"elevation", 0}}, json{{"name", "2FL"}, {"elevation", 2400}}})},
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2400}}},
      {"create_roof", {{"outline", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}}, {"kind", "gable"}, {"height", 2400}}},
      {"fit_walls_to_roof", {{"roof", "@roof:0"}, {"walls", json::array({"@wall:0"})}}},
      {"release_walls_from_roof", {{"walls", json::array({"@wall:0"})}}},
      {"set_levels", levelsOf({json{{"id", "@level:0"}, {"name", "1FL"}, {"elevation", 0}}, json{{"id", "@level:1"}, {"name", "2FL"}, {"elevation", 2700}}})}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMax().Z(), 2700, 0.01);  // 2400 before
  EXPECT_EQ(all(run.finds()), "");
}

TEST(Fuzz2, AHeightGivenToAFittedWallIsKeptForItsRelease) {
  Sequence run(folder("release_height"));
  const std::vector<Step> steps = {
      {"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2400}}},
      {"create_roof", {{"outline", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}}, {"kind", "gable"}, {"height", 2400}}},
      {"fit_walls_to_roof", {{"roof", "@roof:0"}, {"walls", json::array({"@wall:0"})}}},
      {"change_member", {{"id", "@wall:0"}, {"height", 2600}}},
      {"release_walls_from_roof", {{"walls", json::array({"@wall:0"})}}}};
  for (const Step& s : steps) ASSERT_TRUE(run.take(s)) << s.command << ": " << run.lastAnswer();
  EXPECT_NEAR(boxOf(run, "wall", 0).CornerMax().Z(), 2600, 0.01);  // 2400 before
  EXPECT_EQ(all(run.finds()), "");
}

// set_wall_type changes a locked wall
TEST(Fuzz2, ALockedWallKeepsItsBuildUp) {
  clean("locked_type", false, {{"create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2400}}},
                               {"set_locked", {{"ids", json::array({"@wall:0"})}, {"locked", true}}},
                               {"set_wall_type", {{"ids", json::array({"@wall:0"})}, {"type", "interior_board"}}}},  // (refused)
        2);
}

// ---- roofs, canopies, ceilings ----

// A ceiling made again loses its insulation (and its colour, tag): just moving a wall is enough
TEST(Fuzz2, ACeilingMadeAgainKeepsItsInsulation) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  accepted(api, "set_levels", {{"levels", json::array({{{"name", "1FL"}, {"elevation", 0}}})}});
  accepted(api, "create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}});
  const std::string room = accepted(api, "create_room", {{"at", {3000, 2000}}, {"name", "居間"}}).at("id");
  accepted(api, "set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  accepted(api, "make_ceilings", json::object());
  ASSERT_EQ(kindIds(m, "ceiling").size(), 1u);
  accepted(api, "set_insulation", {{"ids", json::array({kindIds(m, "ceiling").front()})}, {"material", "グラスウール"}, {"thickness_mm", 155},
                                   {"conductivity", 0.038}, {"source", "カタログ"}});
  const std::string given = m.document().find(kindIds(m, "ceiling").front())->attributes.at("insulation");
  accepted(api, "set_room_finish", {{"id", room}, {"ceiling_height", 2500}});  // the board follows
  ASSERT_EQ(kindIds(m, "ceiling").size(), 1u);
  const auto* followed = m.document().find(kindIds(m, "ceiling").front());
  EXPECT_NEAR(topOf(m, followed->id), 2510, 0.1);
  ASSERT_TRUE(followed->attributes.count("insulation"));
  EXPECT_EQ(followed->attributes.at("insulation"), given);
  accepted(api, "make_ceilings", json::object());  // and asked for again
  ASSERT_EQ(kindIds(m, "ceiling").size(), 1u);
  EXPECT_TRUE(m.document().find(kindIds(m, "ceiling").front())->attributes.count("insulation"));
}

// Walls copied together with their roof stay tied to the original roof: change that roof and the copy's walls shoot
// up to its ridge, uncut
TEST(Fuzz2, WallsCopiedWithTheirRoofStandUpToTheCopy) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  accepted(api, "create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}});
  const std::string roof = accepted(api, "create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}}).at("id");
  accepted(api, "fit_walls_to_roof", {{"roof", roof}});
  const std::vector<std::string> walls = kindIds(m, "wall");
  ASSERT_EQ(walls.size(), 4u);
  json all = json::array({roof});
  for (const auto& w : walls) all.push_back(w);
  accepted(api, "copy_array", {{"ids", all}, {"vector", {20000, 0, 0}}});
  std::string copiedRoof;
  for (const auto& id : kindIds(m, "roof")) if (id != roof) copiedRoof = id;
  ASSERT_FALSE(copiedRoof.empty());
  const auto highest = [&] {  // of the copied walls
    double z = 0;
    for (const auto& id : kindIds(m, "wall"))
      if (std::find(walls.begin(), walls.end(), id) == walls.end()) z = std::max(z, topOf(m, id));
    return z;
  };
  ASSERT_EQ(kindIds(m, "wall").size(), 8u);
  const double before = highest();
  accepted(api, "change_roof", {{"id", roof}, {"pitch", 8}});
  EXPECT_NEAR(highest(), before, 0.1);  // the copy is a house of its own
  accepted(api, "change_roof", {{"id", copiedRoof}, {"pitch", 8}});
  EXPECT_GT(highest(), before + 700);   // its gable walls go up with it (800 at the ridge)
}

// change_canopy on a copied canopy takes it away and puts a second one on the original wall
TEST(Fuzz2, ACopiedCanopyIsChangedOnItsOwnWall) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  accepted(api, "create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}});
  const std::string wall = kindIds(m, "wall").front();
  accepted(api, "place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {3000, 0, 1500}}, {"width", 900}, {"height", 1100}, {"sill", 900}});
  const std::string canopy = accepted(api, "make_canopy", {{"host", wall}, {"opening", 1}}).at("id");
  accepted(api, "copy_array", {{"ids", json::array({wall, canopy})}, {"vector", {20000, 0, 0}}});
  std::string copy;
  for (const auto& id : kindIds(m, "canopy")) if (id != canopy) copy = id;
  ASSERT_FALSE(copy.empty());
  const std::string now = accepted(api, "change_canopy", {{"id", copy}, {"depth", 900}}).at("id");
  EXPECT_GT(m.document().worldBounds(*m.document().find(now)).CornerMin().X(), 20000);
  EXPECT_EQ(kindIds(m, "canopy").size(), 2u);
}

// change_canopy cuts a porch off from its canopy, and drops the canopy's material and tag
TEST(Fuzz2, APorchKeepsItsCanopyWhenTheCanopyIsChanged) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  accepted(api, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  const json walls = accepted(api, "create_wall", {{"points", {{0, 0}, {0, 3640}, {5460, 3640}, {5460, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  const std::string south = walls.at("ids")[3];
  accepted(api, "place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2730, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  accepted(api, "make_porch", {{"host", south}, {"opening", 1}, {"canopy", {{"depth", 1000}}}});
  const json before = accepted(api, "porches", json::object()).at("porches").at(0);
  ASSERT_TRUE(before.at("problems").empty()) << before.dump();
  const std::string canopy = before.at("canopy");
  ASSERT_FALSE(canopy.empty());
  accepted(api, "set_tag", {{"id", canopy}, {"tag", "庇"}});
  const std::string now = accepted(api, "change_canopy", {{"id", canopy}, {"depth", 1200}}).at("id");
  const json after = accepted(api, "porches", json::object()).at("porches").at(0);
  EXPECT_TRUE(after.at("problems").empty()) << after.at("problems").dump();
  EXPECT_EQ(after.at("canopy"), now);
  EXPECT_EQ(m.document().find(now)->layer, "庇");
}

// set_roof_type on a second roof undoes set_roof_rafter_layer on the first
TEST(Fuzz2, ARoofGivenTheSameBuildUpLeavesTheOthersRafters) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  const auto roof = [&](double x) {
    return accepted(api, "create_roof", {{"outline", {{x, 0}, {x + 6000, 0}, {x + 6000, 4000}, {x, 4000}}}, {"kind", "gable"}, {"height", 2700}}).at("id").get<std::string>();
  };
  const std::string a = roof(0), b = roof(20000);
  accepted(api, "set_roof_type", {{"ids", json::array({a})}, {"type", "metal_standing_seam"}});
  accepted(api, "set_roof_rafter_layer", {{"ids", json::array({a})}, {"depth", 75}});
  EXPECT_NEAR(accepted(api, "roof_info", {{"id", a}}).at("thickness").get<double>(), 88.4, 1e-6);
  accepted(api, "set_roof_type", {{"ids", json::array({b})}, {"type", "metal_standing_seam"}});
  EXPECT_NEAR(accepted(api, "roof_info", {{"id", a}}).at("thickness").get<double>(), 88.4, 1e-6);
  EXPECT_NEAR(accepted(api, "roof_info", {{"id", b}}).at("thickness").get<double>(), 88.4, 1e-6);
}

// A skylight on a locked roof can be moved or removed: the hole stays where it was
TEST(Fuzz2, ASkylightOfALockedRoofStaysInItsOpening) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  const std::string roof = accepted(api, "create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 2700}}).at("id");
  const std::string light = accepted(api, "add_roof_part", {{"kind", "skylight"}, {"roof", roof}, {"at", {4000, 1200}}, {"width", 800}, {"length", 1000}}).at("parts").at(0).at("id");
  accepted(api, "set_locked", {{"ids", json::array({roof})}, {"locked", true}});
  EXPECT_FALSE(asked(api, "change_roof_part", {{"id", light}, {"at", {2500, 1200}}}).value("ok", true));
  EXPECT_FALSE(asked(api, "remove_roof_part", {{"id", light}}).value("ok", true));
  EXPECT_TRUE(m.document().find(light));
  accepted(api, "set_locked", {{"ids", json::array({roof})}, {"locked", false}});
  accepted(api, "remove_roof_part", {{"id", light}});
  EXPECT_FALSE(m.document().find(roof)->attributes.count("roof_openings"));
}

// A skylight says it is counted for a room that does not exist
TEST(Fuzz2, ASkylightIsNotSaidToCountForNoRoom) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  const std::string roof = accepted(api, "create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 2700}}).at("id");
  const json part = accepted(api, "add_roof_part", {{"kind", "skylight"}, {"roof", roof}, {"at", {4000, 1200}}, {"room", "no-such-room"}, {"daylight_factor", 1.0}}).at("parts").at(0);
  EXPECT_NE(part.at("daylight").get<std::string>().find("数えていない"), std::string::npos) << part.at("daylight");
}

// ---- openings ----

// set_opening_size / change_opening_type / set_opening_sash make an opening larger than its wall
TEST(Fuzz2, AnOpeningDoesNotGrowOutOfItsWall) {
  Openings2 t;
  t.window();
  const auto steps = t.m.history().undoCount();
  EXPECT_FALSE(t.call("set_opening_size", {{"host", t.wall}, {"height", 3000}}).value("ok", true));
  EXPECT_FALSE(t.call("set_opening_size", {{"host", t.wall}, {"width", 6000}}).value("ok", true));
  EXPECT_EQ(t.m.history().undoCount(), steps);
  EXPECT_NEAR(t.m.openings(t.wall)->front().height, 1100, 1e-6);
  t.ok("set_opening_size", {{"host", t.wall}, {"height", 1800}});  // up to 2600: fits
}

// A canopy or bay window copied with its wall still belongs to the first wall; changing the copy throws it back there
TEST(Fuzz2, ACanopyCopiedWithItsWallBelongsToTheCopy) {
  Openings2 t;
  t.window();
  const std::string first = t.ok("make_canopy", {{"host", t.wall}, {"opening", 1}}).at("id");
  t.ok("copy_array", {{"ids", {t.wall, first}}, {"vector", {0, 5000, 0}}});
  const auto* second = t.ofKind("canopy", first);
  ASSERT_TRUE(second);
  EXPECT_NE(second->attributes.at("host"), t.wall);
  const std::string changed = t.ok("change_canopy", {{"id", second->id}, {"depth", 800}}).at("id");
  const auto box = sbr::geom::exactBounds(t.m.document().worldShape(*t.m.document().find(changed)));
  EXPECT_NEAR(box.CornerMax().Y(), 5000 - 60, 1.0);  // before: -60, at the first wall
  EXPECT_NEAR(box.CornerMin().Y(), 5000 - 60 - 800, 1.0);
}

// Moving or resizing a window resets its canopy: name, material and tag lost
TEST(Fuzz2, ACanopyKeepsItsNameAndPaintWhenItsWindowMoves) {
  Openings2 t;
  t.window();
  const std::string canopy = t.ok("make_canopy", {{"host", t.wall}, {"opening", 1}}).at("id");
  t.ok("rename", {{"id", canopy}, {"name", "玄関庇"}});
  t.ok("paint", {{"ids", {canopy}}, {"color", "#aa3322"}});
  const std::string material = t.m.document().find(canopy)->material;
  ASSERT_FALSE(material.empty());
  t.ok("move_opening", {{"host", t.wall}, {"opening", 1}, {"by", {300, 0, 0}}});
  const auto* now = t.ofKind("canopy");
  ASSERT_TRUE(now);
  EXPECT_EQ(now->name, "玄関庇");
  EXPECT_EQ(now->material, material);
}

// The lean-to roof of a trapezoid or triangle bay window has the wrong slope and height, with the default values
TEST(Fuzz2, ATrapezoidBaysRoofIsAsHighAsItSays) {
  Openings2 t;
  t.window();
  for (const char* shape : {"trapezoid", "triangle"}) {
    const json made = t.ok("make_bay_window", {{"host", t.wall}, {"opening", 1}, {"shape", shape}});
    const double top = made.at("bay_window").at("top_z").get<double>();
    EXPECT_NEAR(top, 800 + 1100 + 40 + 150, 1e-6);
    const auto* bay = t.ofKind("baywindow");
    ASSERT_TRUE(bay);
    EXPECT_NEAR(sbr::geom::exactBounds(t.m.document().worldShape(*bay)).CornerMax().Z(), top, 1.0) << shape;
    t.ok("undo");
  }
}

// A mark kept by fix_opening_marks stops being "fixed" when the opening gets a product
TEST(Fuzz2, AFixedMarkStaysFixedWhenTheProductChanges) {
  Openings2 t;
  t.window();
  t.ok("set_opening_fittings", {{"host", t.wall}, {"fitting", {{"type", "window"}}}});
  EXPECT_EQ(t.ok("fix_opening_marks").at("changed"), 1);
  EXPECT_EQ(t.ok("change_opening_type", {{"mark", "AW1"}, {"product", "P-1"}}).at("changed"), 1);
  json row = t.ok("opening_schedule").at("openings")[0];
  EXPECT_TRUE(row.at("fixed").get<bool>());
  EXPECT_EQ(row.at("product"), "P-1");
  t.ok("set_opening_mark", {{"host", t.wall}, {"product", "P-2"}});
  row = t.ok("opening_schedule").at("openings")[0];
  EXPECT_TRUE(row.at("fixed").get<bool>());
  EXPECT_EQ(row.at("product"), "P-2");
  EXPECT_EQ(t.ok("fix_opening_marks", {{"release", true}}).at("changed"), 1);
  row = t.ok("opening_schedule").at("openings")[0];
  EXPECT_FALSE(row.at("own_mark").get<bool>());
  EXPECT_EQ(row.at("product"), "P-2");
}

// Fitting types ignore the hand of a 折れ戸 ("fold") and overwrite it when defined again
TEST(Fuzz2, AFoldingDoorKeepsItsOwnJambUnderAType) {
  Openings2 t;
  t.window(2730, 1650, 2000, 0);
  const auto fold = [&] { return t.ok("list_openings", {{"ids", {t.wall}}}).at("hosts")[0].at("openings")[0].at("fitting").at("fold").get<std::string>(); };
  t.ok("define_fitting_type", {{"name", "収納折れ戸"}, {"fitting", {{"type", "folding"}, {"leaf", 30}}}});
  t.ok("set_opening_fittings", {{"host", t.wall}, {"fitting", {{"type_name", "収納折れ戸"}, {"fold", "right"}}}});
  EXPECT_EQ(fold(), "right");
  EXPECT_EQ(t.ok("define_fitting_type", {{"name", "収納折れ戸"}, {"fitting", {{"type", "folding"}, {"leaf", 40}}}}).at("changed"), 1);
  EXPECT_EQ(fold(), "right");
}

// The catalog product of the former window still decides daylight and 排煙 after another fitting is given
TEST(Fuzz2, AFormerProductDoesNotDecideForAnotherFitting) {
  Openings2 t;
  json fix;
  const json catalog = t.ok("sash_catalog", {{"common", true}});
  for (const auto& c : catalog.at("common"))
    if (!c.contains("refused") && c.at("label").get<std::string>().find("FIX") != std::string::npos) { fix = c; break; }
  if (fix.is_null()) GTEST_SKIP() << "no FIX among the usual windows";
  t.ok("place_openings", {{"host", t.wall}, {"face_normal", {0, -1, 0}}, {"at", {2730, -60, 1700}}, {"sill", fix.at("sill")}, {"sash", fix.at("sash")}});
  ASSERT_EQ(sbr::doc::openingSchedule(t.m.document()).rows.size(), 1u);
  EXPECT_EQ(sbr::doc::openingSchedule(t.m.document()).rows[0].sashWay.rfind("FIX", 0), 0u);
  t.ok("set_opening_fittings", {{"host", t.wall}, {"openings", {1}}, {"fitting", {{"type", "sliding_double"}}}});
  EXPECT_EQ(sbr::doc::openingSchedule(t.m.document()).rows[0].sashWay, "");
}

// ---- stairs, floors, balconies ----

// The automatic number of risers has no upper limit: a stair that never finishes, or runs out of memory
TEST(Fuzz2, AnAutomaticStairHasNoMoreRisersThanAGivenOne) {
  Fz f;
  const json r = f.call("create_stair", {{"path", {{0, 0}, {3000, 0}}}, {"rise", 2000000}, {"style", "boards"}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_TRUE(f.m.document().objects().empty());
  const json s = f.call("create_stair", {{"path", {{0, 0}, {1000, 0}}}, {"shape", "spiral"}, {"rise", 2000000}, {"style", "boards"}});
  EXPECT_FALSE(s.value("ok", true));
  EXPECT_TRUE(f.m.document().objects().empty());
}

// A floor copied together with its stair (or earth-floor room) stays tied to the original
TEST(Fuzz2, AFloorCopiedWithItsStairIsOpenForTheCopy) {
  Fz f;
  const std::string slab = f.ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 2800}, {"thickness", 200}}).at("id");
  const std::string stair = f.ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"open_floor", true}}).at("id");
  const double open = f.volume(slab);
  f.ok("copy_array", {{"ids", {slab, stair}}, {"vector", {20000, 0, 0}}});
  std::string slab2, stair2;
  for (const auto& o : f.m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end()) continue;
    if (kind->second == "slab" && o.id != slab) slab2 = o.id;
    if (kind->second == "stair" && o.id != stair) stair2 = o.id;
  }
  ASSERT_FALSE(slab2.empty());
  ASSERT_FALSE(stair2.empty());
  EXPECT_EQ(f.ok("stair_info", {{"id", stair2}}).at("opened_slabs"), json::array({slab2}));
  EXPECT_EQ(f.ok("stair_info", {{"id", stair}}).at("opened_slabs"), json::array({slab}));
  f.ok("delete", {{"ids", {stair}}});
  EXPECT_NEAR(f.volume(slab2), open, 10.0);              // its own stair is still there
  EXPECT_NEAR(f.volume(slab), 6000.0 * 4000 * 200, 10.0);  // the original closes
}

// A room with an earth floor deleted: the hole in the floor stays and cannot be closed any more
TEST(Fuzz2, ARoomDeletedClosesTheFloorOpenedForItsEarthFloor) {
  Fz f;
  f.ok("create_wall", {{"points", {{0, 0}, {2730, 0}, {2730, 2730}, {0, 2730}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", 600}});
  // wider than the room, so that a part of it is left
  const std::string slab = f.ok("create_slab", {{"outline", {{-1000, -1000}, {6000, -1000}, {6000, 4000}, {-1000, 4000}}}, {"top", 600}, {"thickness", 24}}).at("id");
  const double whole = f.volume(slab);
  const std::string room = f.ok("create_room", {{"at", {1365, 1365}}, {"base", 600}, {"name", "玄関"}}).at("id");
  const json made = f.ok("make_earth_floor", {{"room", room}, {"floor_offset", -180}, {"doors", false}, {"frame", false}, {"foundation", false}, {"step", false}});
  ASSERT_EQ(made.at("floors_opened").size(), 1u);
  const double open = f.volume(slab);
  ASSERT_LT(open, whole - 1e6);
  f.ok("delete", {{"ids", {room}}});
  EXPECT_NEAR(f.volume(slab), whole, 10.0);
  ASSERT_TRUE(f.m.undo());
  EXPECT_NEAR(f.volume(slab), open, 10.0);
}

// A balcony copied with its storey still belongs to the wall below: change_balcony puts it back on the lower storey
TEST(Fuzz2, ABalconyCopiedWithItsStoreyIsOnItsOwnWall) {
  Fz f;
  f.ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2800}}, {{"name", "3FL"}, {"elevation", 5600}}}}});
  const std::string wall = f.ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 0}}).at("ids").at(0);
  f.ok("create_balcony", {{"host", wall}, {"along", 2730}, {"side", -1}});
  const json copied = f.ok("copy_storey", {{"from", "1FL"}, {"to", "2FL"}});
  std::string wall2, balcony2;
  for (const json& id : copied.at("ids")) {
    const auto* o = f.m.document().find(id.get<std::string>());
    ASSERT_NE(o, nullptr);
    if (o->attributes.at("kind") == "wall") wall2 = o->id;
    if (o->attributes.at("kind") == "balcony") balcony2 = o->id;
  }
  ASSERT_FALSE(wall2.empty());
  ASSERT_FALSE(balcony2.empty());
  const json info = f.ok("balcony_info", {{"id", balcony2}});
  EXPECT_EQ(info.at("host"), wall2);
  EXPECT_NEAR(info.at("top").get<double>(), 2800, 1e-6);
  const json changed = f.ok("change_balcony", {{"id", balcony2}, {"depth", 1200}});
  EXPECT_NEAR(changed.at("top").get<double>(), 2800, 1e-6);
}

// change_balcony / change_porch (and moving the balcony's wall) lose its material, and more
TEST(Fuzz2, ABalconyMadeAgainKeepsItsMaterialAndTag) {
  Fz f;
  const std::string wall = f.ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 0}}).at("ids").at(0);
  std::string id = f.ok("create_balcony", {{"host", wall}, {"along", 2730}, {"side", -1}}).at("id");
  f.ok("create_material", {{"name", "杉"}, {"color", {0.8, 0.6, 0.4}}});
  f.ok("assign_material", {{"ids", {id}}, {"material", "杉"}});
  f.ok("set_tag", {{"id", id}, {"tag", "外部"}});
  const std::string material = f.m.document().find(id)->material;
  ASSERT_FALSE(material.empty());
  id = f.ok("change_balcony", {{"id", id}, {"depth", 1200}}).at("id");
  const auto* o = f.m.document().find(id);
  ASSERT_NE(o, nullptr);
  EXPECT_EQ(o->material, material);
  EXPECT_EQ(o->layer, "外部");
}

// open_floor_for_stair with a smaller headroom on a floor already open: accepted and stored, but the opening stays as
// it was
TEST(Fuzz2, ASmallerHeadroomMakesTheOpeningSmaller) {
  Fz f;
  const std::string slab = f.ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 2800}, {"thickness", 200}}).at("id");
  const std::string stair = f.ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"open_floor", true}}).at("id");
  const double tread = 210.0 * 800;
  ASSERT_NEAR(f.volume(slab), (6000.0 * 4000 - 10 * tread) * 200, 10.0);
  f.ok("open_floor_for_stair", {{"stair", stair}, {"headroom", 1000}});
  EXPECT_NEAR(f.volume(slab), (6000.0 * 4000 - 5 * tread) * 200, 10.0);
}

// A level renamed: the attic storages lose their storey
TEST(Fuzz2, AnAtticStorageGoesWithItsLevelsNewName) {
  Fz f;
  f.ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2800}}}}});
  f.ok("set_attic_storages", {{"items", json::array({{{"name", "ロフト"}, {"level", "2FL"}, {"outline", {{0, 0}, {2730, 0}, {2730, 1820}, {0, 1820}}},
                                                       {"floor_z", 5400}, {"h_max", 1400}, {"h_avg", 1200}}})}});
  json levels = json::array();
  for (const auto& l : f.m.levels()) levels.push_back({{"id", l.id}, {"name", l.name == "2FL" ? "2階" : l.name}, {"elevation", l.elevation}});
  f.ok("set_levels", {{"levels", levels}});
  const json read = f.ok("attic_storages");
  ASSERT_EQ(read.at("items").size(), 1u);
  EXPECT_EQ(read.at("items")[0].at("level"), "2階");
  ASSERT_TRUE(f.m.undo());
  EXPECT_EQ(f.ok("attic_storages").at("items")[0].at("level"), "2FL");
}

// ---- frame and foundation ----

// set_column_joints with a short `at` reads outside the array (crash)
TEST(Fuzz2, AColumnJointAtAShortPointIsRefusedInWords) {
  for (const json& place : {json::array(), json::array({910}), json::array({"a", "b"})}) {
    sbr::doc::Modeler m;
    sbr::api::CommandApi api(m);
    const json item = {{"at", place}, {"floor", "1"}, {"end", "both"}, {"mark", "(い)"}};
    const json r = json::parse(api.execute(json{{"command", "set_column_joints"}, {"args", {{"items", json::array({item})}}}}.dump()));
    EXPECT_FALSE(r.value("ok", true));
    EXPECT_NE(r.dump().find("[x, y]"), std::string::npos) << r.dump();
    EXPECT_EQ(m.history().undoCount(), 0u);
  }
}

// `lean_to_cm_m2: null` (unknown) is allowed by the input check but breaks the wall quantity
TEST(Fuzz2, AnUnknownLeanToValueStaysUnknown) {
  json storey = {{"id", "1"}, {"name", "1FL"}, {"area_m2", 10}, {"weight_kn", 20}, {"wind_x_m2", 5}, {"wind_y_m2", 5},
                 {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 2730}}}}, {"lean_to_cm_m2", nullptr}};
  json inputs = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "仮の値"},
                 {"floors", json::array({storey})}};
  json sourced = inputs;
  sourced["floors"][0]["lean_to_cm_m2"] = 11;
  sourced["floors"][0]["lean_to_source"] = nullptr;
  clean("lean_to_null", true, {{"set_wall_calculation", {{"inputs", inputs}}}, {"set_wall_calculation", {{"inputs", sourced}}}}, 2);
}

// set_floor_post_products accepts a negative `load_kn` and drops it without a word
TEST(Fuzz2, ANegativeFloorPostLoadIsRefused) {
  const auto product = [](double load) {
    return json{{"products", json::array({json{{"name", "束A"}, {"adjust_min_mm", 300}, {"adjust_max_mm", 450}, {"load_kn", load}, {"source", "カタログ"}}})}};
  };
  clean("post_load", false, {{"set_floor_post_products", product(-5)}, {"set_floor_post_products", product(12)}}, 1);
}

// ---- edits, components, paint ----

// set_parameter leaves an opening outside its wall
TEST(Fuzz2, AWallMadeShorterByItsParameterKeepsItsOpeningInside) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto call = [&](const char* name, const json& args) { return json::parse(api.execute(json{{"command", name}, {"args", args}}.dump())); };
  const json walls = call("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 150}, {"height", 2700}, {"mitre", false}});
  ASSERT_TRUE(walls.value("ok", false)) << walls.dump();
  const std::string wall = walls["result"]["ids"][0];
  const json placed = call("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {5000, 0, 1450}}, {"width", 900}, {"height", 1100}, {"sill", 900}});
  ASSERT_TRUE(placed.value("ok", false)) << placed.dump();
  const json seen = call("get_object", {{"id", wall}});
  std::string key;
  for (const json& p : seen["result"]["parameters"])
    if (p["value"].get<double>() == 6000) key = p["key"];
  ASSERT_FALSE(key.empty()) << seen.dump();
  const json shorter = call("set_parameter", {{"id", wall}, {"key", key}, {"value", 3000}});
  EXPECT_FALSE(shorter.value("ok", true)) << shorter.dump();
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(wall)).CornerMax().X(), 6000, 1e-3);
  // Still long enough for the opening (4550..5450): taken.
  const json enough = call("set_parameter", {{"id", wall}, {"key", key}, {"value", 5600}});
  EXPECT_TRUE(enough.value("ok", false)) << enough.dump();
}

// A new level takes the id of a removed one, and old walls hang on to it
TEST(Fuzz2, ANewLevelIsNotTheOneTakenAway) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto call = [&](const char* name, const json& args) {
    const json r = json::parse(api.execute(json{{"command", name}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
    return r.value("result", json::object());
  };
  const auto level = [](const std::string& id, const std::string& name, double z) {
    json l = {{"name", name}, {"elevation", z}};
    if (!id.empty()) l["id"] = id;
    return l;
  };
  call("set_levels", {{"levels", json::array({level("", "1FL", 0), level("", "2FL", 3000)})}});
  ASSERT_EQ(m.levels().size(), 2u);
  const std::string first = m.levels()[0].id, second = m.levels()[1].id;
  const std::string wall = call("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 150}, {"height", 3000}, {"mitre", false}})["ids"][0];
  call("attach_to_levels", {{"ids", json::array({wall})}, {"base", first}, {"top", second}});
  call("set_levels", {{"levels", json::array({level(first, "1FL", 0)})}});
  call("set_levels", {{"levels", json::array({level(first, "1FL", 0), level("", "PH", 5000)})}});
  ASSERT_EQ(m.levels().size(), 2u);
  const std::string added = m.levels()[1].id;
  EXPECT_NE(added, second);
  call("set_levels", {{"levels", json::array({level(first, "1FL", 0), level(added, "PH", 6000)})}});
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(wall)).CornerMax().Z(), 3000, 1e-3);
}

// Scaling a grid moves its lines but not the grid itself
TEST(Fuzz2, AGridAndItsLinesStayTheSameWhenScaled) {
  for (const bool oneWay : {false, true}) {
    sbr::doc::Modeler m;
    sbr::api::CommandApi api(m);
    const auto call = [&](const char* name, const json& args) { return json::parse(api.execute(json{{"command", name}, {"args", args}}.dump())); };
    const json made = call("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", json::array({1000})}, {"y_spacings", json::array({1000})}});
    ASSERT_TRUE(made.value("ok", false)) << made.dump();
    const std::string grid = made["result"]["grid"], line = made["result"]["lines"]["X2"];
    json args = {{"ids", json::array({grid})}, {"center", {0, 0, 0}}};
    if (oneWay) args["factors"] = {2, 1, 1};
    else args["factor"] = 2;
    call("scale", args);  // refused, or the grid goes with its lines
    ASSERT_NE(m.gridSpec(grid), nullptr);
    const auto* drawn = std::get_if<sbr::doc::GuideLine>(&m.document().find(line)->recipe.base);
    ASSERT_NE(drawn, nullptr);
    EXPECT_NEAR(m.gridSpec(grid)->x.back().offset, drawn->point.X(), 1e-6);
  }
}

// Exploding a scaled component puts the paint on another face
TEST(Fuzz2, AScaledComponentTakenApartKeepsItsPaintOnTheSameFace) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto call = [&](const char* name, const json& args) {
    const json r = json::parse(api.execute(json{{"command", name}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
    return r.value("result", json::object());
  };
  const std::string low = call("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}})["id"];
  const std::string high = call("create_box", {{"origin", {1000, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 2000}})["id"];
  const std::string step = call("boolean", {{"operation", "union"}, {"ids", json::array({low, high})}})["id"];
  call("create_material", {{"name", "red"}, {"color", {1, 0, 0}}});
  const json top = {{"normal", {0, 0, 1}}, {"near", {1500, 500, 2000}}};
  call("paint_faces", {{"id", step}, {"faces", json::array({top})}, {"material", "red"}});
  const std::string placed = call("make_component", {{"ids", json::array({step})}})["id"];
  call("scale", {{"ids", json::array({placed})}, {"center", {0, 0, 0}}, {"factor", 2}});
  const std::string piece = call("explode", {{"id", placed}})["ids"][0];
  const json upper = {{"normal", {0, 0, 1}}, {"near", {3000, 1000, 4000}}}, lower = {{"normal", {0, 0, 1}}, {"near", {1000, 1000, 2000}}};
  EXPECT_EQ(call("material_at", {{"id", piece}, {"face", upper}})["source"], "face");
  EXPECT_NE(call("material_at", {{"id", piece}, {"face", lower}})["source"], "face");
}

// Parts of a component stop following each other after explode
TEST(Fuzz2, PartsOfAComponentStillFollowOnceTakenApart) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto call = [&](const char* name, const json& args) {
    const json r = json::parse(api.execute(json{{"command", name}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
    return r.value("result", json::object());
  };
  const std::string host = call("create_box", {{"origin", {0, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}, {"name", "host"}})["id"];
  const std::string rider = call("create_box", {{"origin", {3000, 0, 0}}, {"width", 500}, {"depth", 500}, {"height", 500}, {"name", "rider"}})["id"];
  call("set_follow", {{"ids", json::array({rider})}, {"host", host}});
  const std::string both = call("make_component", {{"ids", json::array({host, rider})}})["id"];
  std::string newHost, newRider;
  const json parts = call("explode", {{"id", both}});  // kept: a loop over a temporary's member would dangle
  for (const json& id : parts["ids"])
    (m.document().find(id.get<std::string>())->name == "host" ? newHost : newRider) = id.get<std::string>();
  ASSERT_FALSE(newHost.empty());
  ASSERT_FALSE(newRider.empty());
  EXPECT_EQ(m.followState(newRider), sbr::doc::Modeler::FollowState::Active);
  call("move", {{"ids", json::array({newHost})}, {"vector", {0, 1000, 0}}});
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(newRider)).CornerMin().Y(), 1000, 1e-3);
}

// Ungroup and explode lose the colour painted on the group or component
TEST(Fuzz2, WhatAContainerWasPaintedStaysOnItsParts) {
  for (const bool component : {false, true}) {
    sbr::doc::Modeler m;
    sbr::api::CommandApi api(m);
    const auto call = [&](const char* name, const json& args) {
      const json r = json::parse(api.execute(json{{"command", name}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
      return r.value("result", json::object());
    };
    const std::string box = call("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}})["id"];
    const std::string whole = call(component ? "make_component" : "group", {{"ids", json::array({box})}})["id"];
    call("paint", {{"ids", json::array({whole})}, {"color", {1, 0, 0}}});
    const std::string part = call("explode", {{"id", whole}})["ids"][0];  // (a group: the same as ungroup)
    const auto shown = m.document().displayColor(*m.document().find(part));
    EXPECT_NEAR(shown.r, 1.0, 1e-9);
    EXPECT_NEAR(shown.g, 0.0, 1e-9);
    EXPECT_NEAR(shown.b, 0.0, 1e-9);
  }
}

// Painting red gives blue once the red material was edited
TEST(Fuzz2, PaintingAColourGivesThatColour) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto call = [&](const char* name, const json& args) {
    const json r = json::parse(api.execute(json{{"command", name}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
    return r.value("result", json::object());
  };
  const std::string one = call("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}})["id"];
  call("paint", {{"ids", json::array({one})}, {"color", {1, 0, 0}}});
  const std::string red = m.document().find(one)->material;
  call("update_material", {{"material", red}, {"color", {0, 0, 1}}});
  const std::string two = call("create_box", {{"origin", {3000, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}})["id"];
  call("paint", {{"ids", json::array({two})}, {"color", {1, 0, 0}}});
  const auto first = m.document().displayColor(*m.document().find(one)), second = m.document().displayColor(*m.document().find(two));
  EXPECT_NEAR(first.b, 1.0, 1e-9);  // the edited one keeps its new colour
  EXPECT_NEAR(second.r, 1.0, 1e-9);
  EXPECT_NEAR(second.b, 0.0, 1e-9);
}

// boolean uses up a locked solid
TEST(Fuzz2, ALockedSolidIsNotUsedUpByABoolean) {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api(m);
  const auto call = [&](const char* name, const json& args) { return json::parse(api.execute(json{{"command", name}, {"args", args}}.dump())); };
  const std::string one = call("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}})["result"]["id"];
  const std::string two = call("create_box", {{"origin", {500, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 1000}})["result"]["id"];
  ASSERT_TRUE(call("set_locked", {{"ids", json::array({one})}, {"locked", true}}).value("ok", false));
  const json joined = call("boolean", {{"operation", "union"}, {"ids", json::array({one, two})}});
  EXPECT_FALSE(joined.value("ok", true)) << joined.dump();
  EXPECT_NE(joined.dump().find("locked"), std::string::npos) << joined.dump();
  EXPECT_NE(m.document().find(one), nullptr);
  EXPECT_NE(m.document().find(two), nullptr);
}

// ---- files ----

namespace fuzz2_files {
using namespace sbr;
using namespace sbr::doc;

// A painted object forgets its own colour: after saving and opening, taking the material away leaves the material's
// colour
TEST(Fuzz2, AnObjectsOwnColourIsNotItsMaterials) {
  Modeler m;
  const auto id = m.createRectangle(geom::SketchPlane::ground(), 1000, 1000, "Slab");
  ASSERT_TRUE(id.ok());
  const auto red = m.createMaterial("red", Color{0.9, 0.1, 0.1});
  ASSERT_TRUE(red.ok());
  ASSERT_TRUE(m.assignMaterial({*id}, *red).ok());
  const std::string path = folder("own_colour") + "/a.sbr";
  ASSERT_TRUE(m.save(path).ok());
  Modeler back;
  ASSERT_TRUE(back.load(path).ok());
  EXPECT_EQ(back.document().displayColor(*back.document().find(*id)), (Color{0.9, 0.1, 0.1}));
  ASSERT_TRUE(back.assignMaterial({*id}, "").ok());
  EXPECT_EQ(back.document().displayColor(*back.document().find(*id)), Color{});
}

// The 300th Boolean one after another is accepted, and from then on nothing can be saved
TEST(Fuzz2, WhatIsAcceptedCanBeSaved) {
  Modeler m;
  const auto made = [&](const char* name, double x) {
    const auto id = m.createRectangle(geom::SketchPlane::fromNormal(gp_Pnt(x, 0, 0), gp::DZ()), 1000, 1000, name);
    EXPECT_TRUE(id.ok());
    EXPECT_TRUE(m.extrude(*id, 1000).ok());
    return *id;
  };
  const ObjectId a = made("A", 0), other = made("B", 500);
  Object deep = *m.document().find(a);
  const auto part = std::make_shared<const Recipe>(deep.recipe);
  for (int i = 0; i < 299; ++i) {  // as joined to the same box 299 times: 300 deep, the most a file holds
    BooleanFeature b;
    b.operands.push_back(BooleanOperand{std::make_shared<const Recipe>(deep.recipe), gp_Trsf(), "in", {}});
    b.operands.push_back(BooleanOperand{part, gp_Trsf(), "part", {}});
    Recipe next;
    next.base = b;
    deep.recipe = next;
  }
  m.document().replace(deep);
  const std::string path = folder("deep") + "/a.sbr";
  ASSERT_TRUE(m.save(path).ok());
  const auto joined = m.boolean(BooleanKind::Union, {a, other});
  const Status saved = m.save(path);
  EXPECT_TRUE(saved.ok()) << saved.message();
  EXPECT_FALSE(joined.ok());
}

// A save that fails at the last step pushes the older versions out
TEST(Fuzz2, AFileThatCannotBeReplacedKeepsItsOlderVersions) {
  namespace fs = std::filesystem;
  Modeler m;
  ASSERT_TRUE(m.createRectangle(geom::SketchPlane::ground(), 500, 500, "Slab").ok());
  const std::string path = folder("replace") + "/a.sbr";
  fs::create_directories(fs::u8path(path + "/in"));
  for (int k = 1; k <= 3; ++k) std::ofstream(fs::u8path(backupPath(path, k))) << "version " << k;
  for (int n = 0; n < 3; ++n) EXPECT_FALSE(m.save(path, 3).ok());
  for (int k = 1; k <= 3; ++k) {
    std::ifstream in(fs::u8path(backupPath(path, k)));
    std::string text;
    std::getline(in, text);
    EXPECT_EQ(text, "version " + std::to_string(k));
  }
  EXPECT_TRUE(sbr::test::halfWritten(path).empty());
}

// Abnormal numbers in a file (camera without an up direction, colour 5, section without a direction) are accepted;
// the screen then throws, and a double-clicked file ends the program (camera: certain; colour: likely)
TEST(Fuzz2, AbnormalViewsAndColoursInAFileAreSetRight) {
  Modeler m;
  ASSERT_TRUE(m.createRectangle(geom::SketchPlane::ground(), 500, 500, "Slab").ok());
  json file = json::parse(serializeDocument(m.document()));
  file["camera"]["up"] = {0, 0, 0};
  file["objects"][0]["color"] = {5, -1, 0.5};
  json section = json::object();
  section["name"] = "S";
  section["origin"] = {0, 0, 0};
  section["normal"] = {0, 0, 0};
  file["sections"] = json::array();
  file["sections"].push_back(section);
  Document back;
  std::vector<std::string> warnings;
  ASSERT_TRUE(deserializeDocument(file.dump(), back, &warnings).ok());
  const auto& up = back.settings().camera.up;
  EXPECT_GT(std::hypot(up[0], up[1], up[2]), 0.5);
  EXPECT_EQ(back.objects().front().color, (Color{1.0, 0.0, 0.5}));
  EXPECT_TRUE(back.settings().sections.empty());
  EXPECT_FALSE(warnings.empty());
}

// A damaged, empty or newer file is refused in the JSON library's words
TEST(Fuzz2, ABrokenFileIsRefusedInWordsOfItsOwn) {
  Modeler m;
  ASSERT_TRUE(m.createRectangle(geom::SketchPlane::ground(), 500, 500, "Slab").ok());
  const json whole = json::parse(serializeDocument(m.document()));
  json missing = whole, kind = whole, newer = whole;
  missing.erase("objects");
  kind["objects"][0]["name"] = 5;
  newer["version"] = 99;
  const std::string text = whole.dump();
  for (const std::string& broken : {std::string(), std::string("[]"), std::string("\xFF\xFE\x01"), text.substr(0, text.size() / 2),
                                    missing.dump(), kind.dump()}) {
    Document back;
    const Status s = deserializeDocument(broken, back);
    ASSERT_FALSE(s.ok()) << broken.substr(0, 40);
    for (const char* inside : {"json", "parse", "value()", "type must be", "key '"})
      EXPECT_EQ(s.message().find(inside), std::string::npos) << s.message();
  }
  Document back;
  const Status s = deserializeDocument(newer.dump(), back);
  ASSERT_FALSE(s.ok());
  EXPECT_NE(s.message().find("新しい版"), std::string::npos) << s.message();
}

// What a newer build wrote is dropped without a word at the next save
TEST(Fuzz2, WhatThisVersionCannotReadIsSaid) {
  Modeler m;
  ASSERT_TRUE(m.createRectangle(geom::SketchPlane::ground(), 500, 500, "Slab").ok());
  json file = json::parse(serializeDocument(m.document()));
  std::vector<std::string> warnings;
  Document back;
  ASSERT_TRUE(deserializeDocument(file.dump(), back, &warnings).ok());
  EXPECT_TRUE(warnings.empty());
  file["plumbing2"] = "{\"a\":1}";
  ASSERT_TRUE(deserializeDocument(file.dump(), back, &warnings).ok());
  ASSERT_EQ(warnings.size(), 1u);
  EXPECT_NE(warnings.front().find("plumbing2"), std::string::npos);
}

}  // namespace fuzz2_files
