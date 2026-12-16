// Lane ownerans1 (docs/lanes/ownerans1.md): the owner's answers of 2026-12-16 to the first wave's questions (docs/455 §5)
// made rules - the floor's build-up stacked by default (one rule for a joist and a joistless floor, a floor type's layers,
// a 1FL the designer gave held with the foundation following it, a frame made again keeping its levels), the 人通口
// added for the underfloor reinforced as the given ones, the members' marks (C 柱・G 梁・B 小梁 and the timber members'
// own letters, roles.json and the take-off the same), the 矩計図 at 1:30 - on small houses of these tests' own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionGuide.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SectionDetails.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct OwnerAns1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok("generate_frame", args);
  }
  json foundation(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok("generate_foundation", args);
  }
  double level(const json& made, const std::string& key) {
    const std::string id = made.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  // the top of the frame's members of a kind (the highest), and their lowest bottom
  std::pair<double, double> span(const std::string& kind) {
    double top = -1e300, bottom = 1e300;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind || !o.attributes.count("frame_key") || o.attributes.count("display_only")) continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      top = std::max(top, z1);
      bottom = std::min(bottom, z0);
    }
    return {top, bottom};
  }
};

}  // namespace

// D-26 (the owner: 「通常の収まりとして上げるのが普通なら上げて」): the build-up is stacked by default, one rule for both
// floors: a joist floor 根太 60 + 下地合板 12 + 仕上げ 12, a joistless one its board (28) + 仕上げ 12; the 1FL is the
// 土台天端 plus it (the foundation stays at its 400). as_given keeps the old (nothing but the joists).
TEST_F(OwnerAns1, TheFloorBuildUpIsStackedByDefaultOnBothFloorKinds) {
  const json joist = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}});
  EXPECT_NEAR(level(joist, "foundation_top") - level(joist, "gl"), 400, 1e-6);
  EXPECT_NEAR(level(joist, "first_fl") - level(joist, "sill_top"), 60 + 12 + 12, 1e-6);
  const json b = joist.at("floor_buildup");
  EXPECT_EQ(b.at("mode"), "standard");
  EXPECT_EQ(b.at("source"), "standard");
  EXPECT_EQ(b.at("levels"), "first_fl_from_layers");
  EXPECT_TRUE(b.at("complete").get<bool>()) << b.dump();
  EXPECT_NEAR(b.at("foundation_rise_mm").get<double>(), 400, 1e-6);
  // the board under the finish, on the joists
  const auto [boardTop, boardBottom] = span("floor_sheathing");
  EXPECT_NEAR(boardTop, level(joist, "first_fl") - 12, 1e-6);
  EXPECT_NEAR(span("joist").first, boardBottom, 1e-6);
  ok("delete", {{"ids", json::array({joist.at("frame")})}});

  const json joistless = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"first_floor_system", "joistless"}}}});
  EXPECT_NEAR(level(joistless, "first_fl") - level(joistless, "sill_top"), 28 + 12, 1e-6);
  EXPECT_TRUE(joistless.at("floor_buildup").at("complete").get<bool>());
  ok("delete", {{"ids", json::array({joistless.at("frame")})}});

  const json old = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"floor_buildup", "as_given"}}}});
  EXPECT_NEAR(level(old, "first_fl") - level(old, "sill_top"), 60, 1e-6);
  EXPECT_FALSE(old.at("floor_buildup").at("complete").get<bool>());
}

// A registered floor type's layers over the frame's members are the build-up (the lowest of them the joists' board, the
// others the finish); the inputs win over them.
TEST_F(OwnerAns1, AFloorTypesLayersAreTheBuildUp) {
  ok("define_type", {{"name", "F1"}, {"part", "floor"},
                     {"layers", {{{"name", "フローリング"}, {"thickness", 15}}, {{"name", "構造用合板"}, {"thickness", 15}},
                                 {{"name", "根太"}, {"thickness", 60}}, {{"name", "大引"}, {"thickness", 90}}}}});
  const json made = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"floor_type", "F1"}}}});
  EXPECT_NEAR(level(made, "first_fl") - level(made, "sill_top"), 60 + 15 + 15, 1e-6);
  EXPECT_EQ(made.at("floor_buildup").at("source"), "floor_type");
  EXPECT_EQ(made.at("floor_buildup").at("floor_type"), "F1");
  ok("delete", {{"ids", json::array({made.at("frame")})}});
  const json given = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"floor_type", "F1"}, {"finish_thickness", 9}}}});
  EXPECT_NEAR(level(given, "first_fl") - level(given, "sill_top"), 60 + 15 + 9, 1e-6);
  // no such type, or one without layers: refused, nothing made
  const auto before = m.history().revision();
  EXPECT_FALSE(run("generate_frame", {{"inputs", {{"x_bays", 2}, {"y_bays", 2}, {"storeys", 1}, {"floor_type", "なし"}}}, {"preview", false},
                                      {"expected_revision", before}}).value("ok", true));
  EXPECT_EQ(m.history().revision(), before);
}

// A 1FL the designer gave stays: the foundation follows it down (基礎天端 = 1FL − 積み上げ − 土台 − パッキン), and a
// foundation under the notice's 30 cm over GL (告示1347号 第一 第3項三号) is told.
TEST_F(OwnerAns1, AGivenFirstFloorLevelStaysAndTheFoundationFollows) {
  const json made = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"levels", {{"first_fl", 600}}}}}});
  EXPECT_NEAR(level(made, "first_fl"), 600, 1e-6);
  const double sill = level(made, "sill_top"), top = level(made, "foundation_top");
  EXPECT_NEAR(600 - sill, 84, 1e-6);
  EXPECT_NEAR(sill - top, 120 + 20, 1e-6);  // 土台 120 (the role's default), パッキン 20
  EXPECT_EQ(made.at("floor_buildup").at("levels"), "foundation_follows_first_fl");
  EXPECT_TRUE(made.at("floor_buildup").at("notes").empty()) << made.at("floor_buildup").dump();
  ok("delete", {{"ids", json::array({made.at("frame")})}});
  const json low = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"levels", {{"first_fl", 450}}}}}});
  EXPECT_NEAR(level(low, "foundation_top"), 450 - 84 - 140, 1e-6);
  ASSERT_FALSE(low.at("floor_buildup").at("notes").empty());
  EXPECT_NE(low.at("floor_buildup").at("notes")[0].get<std::string>().find("告示1347号"), std::string::npos);
}

// A frame made before (its inputs with no build-up) made again stands on its levels: nothing moves, the standard layers
// that do not fit are left out and what is short is told.
TEST_F(OwnerAns1, AFrameMadeAgainKeepsItsLevelsAndTellsTheShortfall) {
  const json first = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2}, {"floor_buildup", "as_given"}}}});
  const double fl = level(first, "first_fl"), fl2 = level(first, "second_fl");
  const auto joists = span("joist");
  const json again = frame({{"replace", first.at("frame")}, {"inputs", {{"floor_buildup", nullptr}}}});
  EXPECT_NEAR(level(again, "first_fl"), fl, 1e-6);
  EXPECT_NEAR(level(again, "second_fl"), fl2, 1e-6);
  EXPECT_NEAR(span("joist").first, joists.first, 1e-6);
  const json b = again.at("floor_buildup");
  EXPECT_EQ(b.at("levels"), "levels_held");
  EXPECT_NEAR(b.at("shortfall_mm").get<double>(), 24, 1e-6) << b.dump();
  EXPECT_FALSE(b.at("complete").get<bool>());
  EXPECT_NE(b.at("text").get<std::string>().find("レベル編集"), std::string::npos);
}

// 人通口 (the owner: 「必要なら入れて」): the ones added so every compartment is reached carry the reinforcement of a given
// one, else the default (a practice's value: 告示1347号 has none); the 基礎・地盤説明書 reads them.
TEST_F(OwnerAns1, AddedPassagesAreReinforced) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                       {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}, {{"from", {0, 2}}, {"to", {3, 2}}}})}}}});
  const json f = foundation({{"inputs", {{"frame", made.at("frame")}}}});
  const json p = f.at("underfloor_passages");
  ASSERT_EQ(p.at("added").size(), 2u) << p.dump();
  for (const auto& a : p.at("added")) {
    ASSERT_TRUE(a.contains("reinforcement")) << a.dump();
    EXPECT_EQ(a.at("reinforcement").at("bar"), "D13");
    EXPECT_EQ(a.at("reinforcement_from"), "default");
  }
  EXPECT_NE(p.at("text").get<std::string>().find("既定"), std::string::npos) << p.dump();
  const auto passageRow = [&] {
    const json t = ok("foundation_ground_table");
    for (const auto& r : t.at("rows"))
      if (r.size() > 2 && r[1] == "人通口") return r;
    return json();
  };
  json row = passageRow();
  ASSERT_FALSE(row.is_null());
  EXPECT_NE(row[2].get<std::string>().find("補強 2 か所"), std::string::npos) << row.dump();
  EXPECT_NE(row[2].get<std::string>().find("既定の補強"), std::string::npos) << row.dump();
  EXPECT_NE(row[3].get<std::string>().find("人通口の値は無し"), std::string::npos) << row.dump();
  // a given one with its own reinforcement: the added one takes the same
  const json given = foundation({{"replace", f.at("foundation")},
                                 {"inputs", {{"passages", json::array({{{"at", {3 * M, 3 * M}},
                                                                        {"reinforcement", {{"bar", "D16"}, {"extend", 600}}}}})}}}});
  const json added = given.at("underfloor_passages").at("added");
  ASSERT_EQ(added.size(), 1u);
  EXPECT_EQ(added[0].at("reinforcement").at("bar"), "D16");
  EXPECT_EQ(added[0].at("reinforcement_from"), "given");
  row = passageRow();
  EXPECT_NE(row[2].get<std::string>().find("補強 2 か所"), std::string::npos) << row.dump();
  EXPECT_EQ(row[2].get<std::string>().find("既定の補強"), std::string::npos) << row.dump();
}

// The marks (the owner: 「慣習的なわかりやすいものを」): C 柱, G 梁 (床梁・小屋梁), B 小梁 (named 床小梁), the timber
// members' own letters; every role's letters in roles.json are the take-off's.
TEST_F(OwnerAns1, MarksFollowTheStructuralDrawingsLetters) {
  frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}}}});
  const json taken = ok("take_off");
  const json roles = json::parse(construction::guideData("timber")).at("roles").at("entries");
  std::map<std::string, std::set<std::string>> lettersOf;  // role (or 床小梁) -> letters
  for (const auto& part : taken.at("parts")) {
    std::string letters = part.at("mark");
    while (!letters.empty() && std::isdigit(static_cast<unsigned char>(letters.back()))) letters.pop_back();
    const std::string role = part.at("role");
    const bool secondary = part.value("secondary", false);
    lettersOf[secondary ? "床小梁" : role].insert(letters);
    if (secondary) EXPECT_EQ(part.at("role_name"), "床小梁");
    else if (roles.contains(role)) EXPECT_EQ(letters, roles.at(role).at("mark_prefix").get<std::string>()) << role;
  }
  if (lettersOf.count("column")) EXPECT_EQ(lettersOf.at("column"), std::set<std::string>{"C"});
  ASSERT_TRUE(lettersOf.count("through_column"));
  EXPECT_EQ(lettersOf.at("through_column"), std::set<std::string>{"TC"});
  ASSERT_TRUE(lettersOf.count("floor_beam") && lettersOf.count("床小梁") && lettersOf.count("sill"));
  EXPECT_EQ(lettersOf.at("floor_beam"), std::set<std::string>{"G"});
  EXPECT_EQ(lettersOf.at("床小梁"), std::set<std::string>{"B"});
  EXPECT_EQ(lettersOf.at("sill"), std::set<std::string>{"DD"});
  if (lettersOf.count("roof_beam")) EXPECT_EQ(lettersOf.at("roof_beam"), std::set<std::string>{"G"});
  // every role has its letters in roles.json
  for (const auto& [role, entry] : roles.items()) EXPECT_TRUE(entry.contains("mark_prefix")) << role;
}
