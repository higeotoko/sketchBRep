// Lane smalltools (docs/lanes/smalltools.md): the interference check (check_interference) and the selection helpers
// (similar objects, the selection inverted, selections kept under a name) of the core and its commands.
#include <filesystem>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/Interference.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SelectionTools.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;

namespace {
struct SmallTools : testing::Test {
  doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, json args) {
    json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
  std::string box(double x, double y, double z, double w, double d, double h, const std::string& name = "box") {
    return ok("create_box", {{"origin", {x, y, z}}, {"width", w}, {"depth", d}, {"height", h}, {"name", name}})["id"];
  }
  void attribute(const std::string& id, const std::string& key, const std::string& value) {
    ok("set_attribute", {{"ids", {id}}, {"key", key}, {"value", value}});
  }
  static std::set<std::string> idSet(const json& list) {
    std::set<std::string> out;
    for (const json& id : list) out.insert(id.get<std::string>());
    return out;
  }
};
}  // namespace

// Two solids sharing 100×100×100: one clash with its volume, centre and box. Touching ones are not clashes.
TEST_F(SmallTools, InterferenceFindsTheSharedVolume) {
  const std::string a = box(0, 0, 0, 1000, 1000, 1000, "A");
  const std::string b = box(900, 900, 900, 500, 500, 500, "B");
  box(2000, 0, 0, 500, 500, 500, "far");
  box(1000, 0, 0, 300, 300, 300, "touching A");
  const json r = ok("check_interference");
  ASSERT_EQ(r["count"], 1) << r.dump();
  const json& c = r["clashes"][0];
  EXPECT_EQ(idSet(json::array({c["a"], c["b"]})), (std::set<std::string>{a, b}));
  EXPECT_NEAR(c["volume_mm3"].get<double>(), 1e6, 1);
  EXPECT_NEAR(c["center"][0].get<double>(), 950, 1);
  EXPECT_NEAR(c["bounds"]["min"][2].get<double>(), 900, 1e-6);
  EXPECT_NEAR(c["bounds"]["max"][2].get<double>(), 1000, 1e-6);
  EXPECT_EQ(c["a_kind"], "Solid");
  EXPECT_EQ(r["scope"], "model");
  EXPECT_EQ(r["checked_objects"], 4);
  // min_volume: a smaller overlap than asked is a touch.
  const json small = ok("check_interference", {{"min_volume", 2e6}});
  EXPECT_EQ(small["count"], 0);
  EXPECT_EQ(small["pairs"]["below_min_volume"], 1);
}

// A non-convex solid (a box with a corner cut away) goes through the Boolean; the cut corner is empty.
TEST_F(SmallTools, InterferenceOfANonConvexSolidUsesTheBoolean) {
  const std::string body = box(0, 0, 0, 1000, 1000, 1000, "L");
  const std::string cut = box(500, 500, -10, 600, 600, 1100, "cut");
  const std::string l = ok("boolean", {{"operation", "subtract"}, {"ids", {body, cut}}})["id"];
  box(700, 700, 100, 200, 200, 200, "in the notch");
  const std::string hit = box(100, 100, 900, 200, 200, 200, "on top");
  const json r = ok("check_interference");
  ASSERT_EQ(r["count"], 1) << r.dump();
  EXPECT_EQ(r["clashes"][0]["method"], "boolean");
  EXPECT_EQ(idSet(json::array({r["clashes"][0]["a"], r["clashes"][0]["b"]})), (std::set<std::string>{l, hit}));
  EXPECT_NEAR(r["clashes"][0]["volume_mm3"].get<double>(), 200 * 200 * 100, 1);
  EXPECT_EQ(r["time_limit"]["pairs_not_checked"], 0);

  // Lane fuzz1: out of time, the pairs not looked at are said, not taken as clear.
  box(100, 600, 900, 200, 200, 200, "on top too");
  const json out = ok("check_interference", {{"time_limit_s", 1e-9}});
  EXPECT_EQ(out["count"], 1) << out.dump();
  EXPECT_EQ(out["time_limit"]["pairs_not_checked"], 2);  // (the other box and the one in the notch)
  EXPECT_FALSE(out["time_limit"]["message"].get<std::string>().empty());
}

// Timber frame members against each other are COM-01's; the allowance table leaves out the pairs drawn on purpose;
// a frame member against something not in the table is a clash.
TEST_F(SmallTools, InterferenceLeavesFramePairsToCom01AndAllowedPairsOut) {
  const std::string post = box(0, 0, 0, 105, 105, 3000, "柱");
  const std::string beam = box(-500, 0, 2800, 1500, 105, 240, "梁");
  for (const auto& id : {post, beam}) attribute(id, "material_class", "timber");
  attribute(post, "kind", "column");
  attribute(beam, "kind", "floor_beam");
  const std::string wall = box(-1000, -20, 0, 3000, 145, 3000, "壁");
  attribute(wall, "kind", "wall");
  const std::string bolt = box(40, 40, -200, 20, 20, 400, "アンカーボルト");
  attribute(bolt, "material_class", "steel");
  attribute(bolt, "kind", "anchor_bolt");
  const std::string stem = box(-1000, -50, -400, 3000, 150, 400, "立上り");
  attribute(stem, "kind", "foundation_stem");
  attribute(stem, "material_class", "rc");
  const std::string duct = box(-300, -300, 2850, 900, 700, 100, "ダクト");
  attribute(duct, "kind", "device");
  const json r = ok("check_interference");
  EXPECT_EQ(r["pairs"]["covered_by_com01"], 1) << r.dump();
  std::map<std::string, long long> allowed;
  for (const json& row : r["allowed"]) {
    allowed[row["id"]] = row["pairs"];
    EXPECT_FALSE(row["reason"].get<std::string>().empty());
  }
  EXPECT_EQ(allowed["AL-02"], 1);  // bolt × foundation
  EXPECT_EQ(allowed["AL-01"], 1);  // bolt × post
  EXPECT_EQ(allowed["AL-04"], 2);  // post, beam × wall
  // The duct cuts through the post, the beam and the wall: three clashes, none of them a frame pair.
  std::set<std::set<std::string>> pairs;
  for (const json& c : r["clashes"]) pairs.insert({c["a"].get<std::string>(), c["b"].get<std::string>()});
  EXPECT_EQ(pairs, (std::set<std::set<std::string>>{{duct, post}, {duct, beam}, {duct, wall}})) << r.dump();
  // display_only frame pieces are not checked at all.
  attribute(duct, "display_only", "true");
  const json after = ok("check_interference");
  EXPECT_EQ(after["count"], 0);
  EXPECT_EQ(after["skipped"]["display_only"], 1);
}

// The scope: among the objects given, one object against the rest, hidden objects, groups by what is in them.
TEST_F(SmallTools, InterferenceScope) {
  const std::string a = box(0, 0, 0, 1000, 1000, 1000, "A");
  const std::string b = box(800, 0, 0, 1000, 1000, 1000, "B");
  const std::string c = box(1600, 0, 0, 1000, 1000, 1000, "C");
  EXPECT_EQ(ok("check_interference")["count"], 2);
  const json one = ok("check_interference", {{"ids", {a}}});
  EXPECT_EQ(one["scope"], "selection_against_model");
  EXPECT_EQ(one["count"], 1);
  const json among = ok("check_interference", {{"ids", {a, c}}});
  EXPECT_EQ(among["scope"], "selection");
  EXPECT_EQ(among["count"], 0);
  EXPECT_EQ(ok("check_interference", {{"ids", {a, c}}, {"against", "model"}})["count"], 2);
  const std::string group = ok("group", {{"ids", {a, b}}})["id"];
  EXPECT_EQ(ok("check_interference", {{"ids", {group}}})["count"], 1);
  ok("hide", {{"ids", {b}}});
  const json hidden = ok("check_interference");
  EXPECT_EQ(hidden["count"], 0);
  EXPECT_EQ(hidden["skipped"]["hidden"], 1);
  EXPECT_EQ(ok("check_interference", {{"include_hidden", true}})["count"], 2);
  EXPECT_NE(refused("check_interference", {{"ids", {"nope"}}}).find("nope"), std::string::npos);
  refused("check_interference", {{"against", "everything"}});
  // A read: the model is unchanged, nothing to undo.
  EXPECT_EQ(api.effectOf(json{{"command", "check_interference"}, {"args", json::object()}}.dump()),
            CommandApi::Effect::Read);
}

// Similar objects: by kind (attribute or shape), type, material and tag, at the seed's level or the whole model.
TEST_F(SmallTools, SimilarObjects) {
  const std::string w1 = box(0, 0, 0, 1000, 100, 2000, "w1");
  const std::string w2 = box(0, 1000, 0, 1000, 100, 2000, "w2");
  const std::string s1 = box(0, 0, -200, 1000, 1000, 200, "s1");
  const std::string plain = box(3000, 0, 0, 100, 100, 100, "plain");
  for (const auto& id : {w1, w2}) attribute(id, "kind", "wall");
  attribute(s1, "kind", "slab");
  attribute(s1, "type_name", "F1");
  ok("set_tag", {{"id", w2}, {"tag", "外壁"}});
  ok("set_tag", {{"id", s1}, {"tag", "外壁"}});
  const std::string red = ok("create_material", {{"name", "赤"}, {"color", "#ff0000"}})["id"];
  ok("assign_material", {{"ids", {w1, plain}}, {"material", red}});
  const doc::Document& d = modeler.document();
  const auto kinds = doc::similarObjects(d, {w1}, doc::SimilarBy::Kind, false);
  ASSERT_TRUE(kinds) << kinds.error();
  EXPECT_EQ(std::set<std::string>(kinds->ids.begin(), kinds->ids.end()), (std::set<std::string>{w1, w2}));
  EXPECT_EQ(kinds->labels, std::vector<std::string>{"壁"});
  const auto tags = doc::similarObjects(d, {w2}, doc::SimilarBy::Tag, false);
  EXPECT_EQ(std::set<std::string>(tags->ids.begin(), tags->ids.end()), (std::set<std::string>{w2, s1}));
  const auto materials = doc::similarObjects(d, {plain}, doc::SimilarBy::Material, false);
  EXPECT_EQ(std::set<std::string>(materials->ids.begin(), materials->ids.end()), (std::set<std::string>{w1, plain}));
  EXPECT_EQ(materials->labels, std::vector<std::string>{"赤"});
  EXPECT_EQ(doc::similarObjects(d, {s1}, doc::SimilarBy::Type, false)->ids, std::vector<std::string>{s1});
  // No type: refused with what a type is; one of two seeds without: the other's matches, counted.
  EXPECT_FALSE(doc::similarObjects(d, {w1}, doc::SimilarBy::Type, false));
  const auto mixed = doc::similarObjects(d, {w1, s1}, doc::SimilarBy::Type, false);
  ASSERT_TRUE(mixed);
  EXPECT_EQ(mixed->seedsWithout, 1);
  // A plain solid (no kind attribute): by its shape's kind.
  const auto solids = doc::similarObjects(d, {plain}, doc::SimilarBy::Kind, false);
  EXPECT_EQ(solids->ids.size(), 1u);
  // Level: a wall in a group is not a sibling of w1; the whole model reaches it. Hidden ones are left out.
  const std::string inner = box(0, 3000, 0, 1000, 100, 2000, "inner");
  attribute(inner, "kind", "wall");
  ok("group", {{"ids", {inner}}});
  EXPECT_EQ(doc::similarObjects(d, {w1}, doc::SimilarBy::Kind, false)->ids.size(), 2u);
  EXPECT_EQ(doc::similarObjects(d, {w1}, doc::SimilarBy::Kind, true)->ids.size(), 3u);
  ok("hide", {{"ids", {w2}}});
  EXPECT_EQ(doc::similarObjects(d, {w1}, doc::SimilarBy::Kind, true)->ids.size(), 2u);
  EXPECT_FALSE(doc::similarByName("colour"));
}

TEST_F(SmallTools, InvertedSelection) {
  const std::string a = box(0, 0, 0, 100, 100, 100, "a");
  const std::string b = box(200, 0, 0, 100, 100, 100, "b");
  const std::string c = box(400, 0, 0, 100, 100, 100, "c");
  const std::string hidden = box(600, 0, 0, 100, 100, 100, "hidden");
  ok("hide", {{"ids", {hidden}}});
  const std::string g = ok("group", {{"ids", {b, c}}})["id"];
  const doc::Document& d = modeler.document();
  EXPECT_EQ(doc::invertedSelection(d, {a}, ""), std::vector<std::string>{g});
  EXPECT_EQ(doc::invertedSelection(d, {}, "").size(), 2u);
  // Inside the group being edited: its own children.
  EXPECT_EQ(doc::invertedSelection(d, {b}, g), std::vector<std::string>{c});
}

// Selections kept under a name: saved with the model (undo, file), replaced by name, removed; deleted objects are
// told as missing.
TEST_F(SmallTools, SavedSelections) {
  const std::string a = box(0, 0, 0, 100, 100, 100, "a");
  const std::string b = box(200, 0, 0, 100, 100, 100, "b");
  EXPECT_EQ(ok("saved_selections")["selections"].size(), 0u);
  json r = ok("save_selection", {{"name", "南の窓まわり"}, {"ids", {a, b, a}}});
  ASSERT_EQ(r["selections"].size(), 1u);
  EXPECT_EQ(r["selections"][0]["count"], 2);
  ok("save_selection", {{"name", "片方"}, {"ids", {b}}});
  r = ok("save_selection", {{"name", "南の窓まわり"}, {"ids", {a}}});  // replaced, order kept
  EXPECT_EQ(r["selections"][0]["name"], "南の窓まわり");
  EXPECT_EQ(r["selections"][0]["ids"], json::array({a}));
  EXPECT_EQ(r["selections"].size(), 2u);
  refused("save_selection", {{"name", ""}, {"ids", {a}}});
  refused("save_selection", {{"name", "x"}, {"ids", json::array()}});
  refused("save_selection", {{"name", "x"}, {"ids", {"nope"}}});
  refused("remove_saved_selection", {{"name", "ない"}});
  // Kept in the file.
  const auto path = (std::filesystem::temp_directory_path() / "sbr_smalltools_saved.sbr").u8string();
  ASSERT_TRUE(modeler.save(path).ok());
  doc::Modeler other;
  ASSERT_TRUE(other.load(path).ok());
  ASSERT_EQ(doc::savedSelections(other.document()).size(), 2u);
  EXPECT_EQ(doc::savedSelections(other.document())[1].ids, std::vector<std::string>{b});
  std::filesystem::remove(std::filesystem::u8path(path));
  // A deleted object: missing.
  ok("delete", {{"ids", {b}}});
  r = ok("saved_selections");
  EXPECT_EQ(r["selections"][1]["count"], 0);
  EXPECT_EQ(r["selections"][1]["missing"], 1);
  ok("undo");  // the delete
  ok("remove_saved_selection", {{"name", "片方"}});
  EXPECT_EQ(ok("saved_selections")["selections"].size(), 1u);
  ok("undo");  // the removal: one undo step
  EXPECT_EQ(ok("saved_selections")["selections"].size(), 2u);
  // The commands' effects and read-backs.
  EXPECT_EQ(api.effectOf(json{{"command", "saved_selections"}, {"args", json::object()}}.dump()), CommandApi::Effect::Read);
  const json schema = json::parse(api.schemaJson());
  for (const json& c : schema)
    if (c["name"] == "save_selection" || c["name"] == "remove_saved_selection") EXPECT_EQ(c["read_back"], "saved_selections");
}
