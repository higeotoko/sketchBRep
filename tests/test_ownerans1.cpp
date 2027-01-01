// Lane ownerans1 (docs/lanes/ownerans1.md): the owner's answers of 2026-12-16 to the first wave's questions (docs/455 §5)
// made rules - the floor's build-up stacked by default (one rule for a joist and a joistless floor, a floor type's layers,
// a 1FL the designer gave held with the foundation following it, a frame made again keeping its levels), the 人通口
// added for the underfloor reinforced as the given ones, the members' marks (C 柱・G 梁・B 小梁 and the timber members'
// own letters, roles.json and the take-off the same), the 矩計図 at 1:30 - on small houses of these tests' own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionQuantity.h"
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
  struct Box {
    std::string key, id;
    double x0, y0, z0, x1, y1, z1;
    std::map<std::string, std::string> attributes;
  };
  std::vector<Box> parts(const std::string& kind, const std::string& prefix = "") {
    std::vector<Box> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind || !o.attributes.count("frame_key") || o.attributes.count("display_only")) continue;
      if (o.attributes.at("frame_key").rfind(prefix, 0) != 0) continue;
      Box b{o.attributes.at("frame_key"), o.id};
      m.document().worldBounds(o).Get(b.x0, b.y0, b.z0, b.x1, b.y1, b.z1);
      b.attributes = o.attributes;
      out.push_back(b);
    }
    return out;
  }
  // the check_frame failures of a rule (touching one of `only` when given)
  int fails(const std::string& rule, const std::set<std::string>& only = {}) {
    const json r = ok("check_frame");
    int n = 0;
    for (const auto& x : r.at("results")) {
      if (x.value("rule", std::string()) != rule || x.value("status", std::string()) != "fail") continue;
      bool touches = only.empty();
      for (const auto& t : x.value("targets", json::array())) touches |= t.is_string() && only.count(t.get<std::string>());
      n += touches;
    }
    return n;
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
  EXPECT_NE(row[3].get<std::string>().find("告示に値なし"), std::string::npos) << row.dump();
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

// 5 (the owner: 「どっちがよく使うかで決めておいて。後で変えられる入口はある認識で OK？」): 隅木・谷木 are 105×150 by default
// (the usual size, 慣行の目安); each of the three ways in changes them: generate_frame sections.*, a piece's own section
// (member_sections: set_frame_member_sections and the screen's 断面 both write it) - its top kept on the roof's line - and
// the 小梁's sections.floor_secondary_beam / its own.
TEST_F(OwnerAns1, HipsValleysAndSecondaryBeamsHaveUsualSectionsAndTheirWaysIn) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "hip"},
                     {"height", level(made, "eave_top")}, {"pitch", 4}, {"eave", 600}});
  json again = frame({{"replace", made.at("frame")}});
  auto hips = parts("hip_rafter");
  ASSERT_EQ(hips.size(), 4u);
  std::map<std::string, double> tops;
  for (const auto& h : hips) tops[h.key] = h.z1;
  const auto depthOf = [&](const std::string& key) {
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key && !o.attributes.count("display_only")) {
        const auto r = json::parse(*construction::takeOff(m.document(), "{}"));
        for (const auto& p : r.at("parts"))
          if (p.at("id") == o.id) return p.value("depth_mm", 0.0);
      }
    return 0.0;
  };
  EXPECT_NEAR(depthOf(hips[0].key), 150, 1e-6);
  EXPECT_EQ(fails("COM-01"), 0);
  // the whole frame's (sections.hip_rafter)
  again = frame({{"replace", made.at("frame")}, {"inputs", {{"sections", {{"hip_rafter", "TIMBER-105x180"}}}}}});
  EXPECT_NEAR(depthOf(hips[0].key), 180, 1e-6);
  // one piece's own (member_sections, as set_frame_member_sections writes): deeper, its top where it was
  again = frame({{"replace", made.at("frame")}, {"inputs", {{"sections", nullptr}, {"member_sections", {{hips[0].key, "TIMBER-105x240"}}}}}});
  EXPECT_NEAR(depthOf(hips[0].key), 240, 1e-6);
  for (const auto& h : parts("hip_rafter")) EXPECT_NEAR(h.z1, tops.at(h.key), 1.0) << h.key << ": its top on the roof's line";
  EXPECT_EQ(fails("COM-01"), 0);
  ok("delete", {{"ids", json::array({made.at("frame")})}});

  // the 小梁: 105 × 150 by default, sections.floor_secondary_beam, and one's own
  const json two = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}}}});
  std::string one;
  for (const auto& b : parts("floor_beam"))
    if (b.attributes.count("floor_beam_grade") && b.attributes.at("floor_beam_grade") == "小梁") {
      EXPECT_NEAR(b.z1 - b.z0, 150, 1) << b.key;
      one = b.key;
    }
  ASSERT_FALSE(one.empty());
  frame({{"replace", two.at("frame")}, {"inputs", {{"sections", {{"floor_secondary_beam", "TIMBER-105x180"}}}}}});
  for (const auto& b : parts("floor_beam"))
    if (b.attributes.count("floor_beam_grade")) EXPECT_NEAR(b.z1 - b.z0, 180, 1) << b.key;
  frame({{"replace", two.at("frame")}, {"inputs", {{"member_sections", {{one, "TIMBER-105x240"}}}}}});
  for (const auto& b : parts("floor_beam"))
    if (b.key == one) EXPECT_NEAR(b.z1 - b.z0, 240, 1) << b.key;
}

// 6 (the owner: 「剛床ならいらないよね」): a 剛床 (the joistless floor's thick board) has no 火打梁 at its corners; a joist
// floor keeps them. One rule from how the floor is made; told in floor_braces (要確認 against 告示691号 二).
TEST_F(OwnerAns1, ARigidFloorHasNoHorizontalBraces) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}}}});  // 1F joists, 2F joistless (28)
  EXPECT_EQ(parts("horizontal_brace", "floor/1/").size(), 4u);
  EXPECT_TRUE(parts("horizontal_brace", "floor/2/").empty());
  const json braces = made.at("floor_braces");
  ASSERT_EQ(braces.size(), 2u);
  EXPECT_EQ(braces[0].at("kept"), 4);
  EXPECT_EQ(braces[1].at("omitted_rigid"), 4);
  EXPECT_NE(braces[1].at("text").get<std::string>().find("要確認"), std::string::npos);
  const json joist = frame({{"replace", made.at("frame")}, {"inputs", {{"second_floor_system", "joist"}, {"first_floor_system", "joistless"}}}});
  EXPECT_TRUE(parts("horizontal_brace", "floor/1/").empty());
  EXPECT_EQ(parts("horizontal_brace", "floor/2/").size(), 4u);
  (void)joist;
}

// 7 (the owner: 「参考図面に準じて」; the reference drawings read have no 登り梁 roof, so the usual way): a 登り梁 roof's
// verge past its gable wall is carried by a 登り梁 on the verge's edge from the 出し桁 (the 桁 run out under it) to the
// 棟木's end; nothing clashes, every 登り梁 sits on something.
TEST_F(OwnerAns1, ASlopedBeamRoofsVergeIsCarried) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"},
                                       {"roof_framing", "noboribari"}}}});
  const std::string roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                                              {"height", level(made, "eave_top")}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
  // the roof raised to where the 登り梁 sit on the 桁 (as the examples do: the preview's roof_adjust)
  const json preview = ok("generate_frame", {{"replace", made.at("frame")}, {"preview", true}});
  ok("change_roof", {{"id", roof}, {"height", preview.at("noboribari")[0].at("roof_adjust").at("change_roof").at("height")}});
  const json again = frame({{"replace", made.at("frame")}});
  const json verges = again.at("verges");
  ASSERT_EQ(verges.size(), 4u) << verges.dump();
  for (const auto& v : verges) {
    EXPECT_EQ(v.at("status"), "made") << v.dump();
    EXPECT_NE(v.at("basis").get<std::string>().find("参考図面に無し"), std::string::npos);
  }
  int edge = 0;
  for (const auto& b : parts("sloped_beam"))
    if (b.attributes.count("verge")) {
      ++edge;
      EXPECT_TRUE(b.x0 < -400 || b.x1 > 6 * M + 400) << b.key << ": on the verge";
    }
  EXPECT_EQ(edge, 4);
  int out = 0;
  for (const auto& e : parts("eave_beam"))
    if (e.attributes.count("eave_to_verge")) {  // lane frameends1: the wall's 桁 itself, run on at both ends
      ++out;
      EXPECT_TRUE(e.x0 < -400 && e.x1 > 6 * M + 400) << e.key;
    }
  EXPECT_EQ(out, 2);
  std::set<std::string> mine;
  for (const auto& b : parts("sloped_beam")) if (b.attributes.count("verge")) mine.insert(b.id);
  for (const auto& e : parts("eave_beam")) if (e.attributes.count("eave_to_verge")) mine.insert(e.id);
  EXPECT_EQ(fails("COM-01", mine), 0);
  EXPECT_EQ(fails("COM-02", mine), 0);
  EXPECT_EQ(fails("NOB-01", mine), 0);
}

// 8 (the owner: 「慣習に合わせて組付けて」): a 洗面・浴室 of one room with no unit bath: its bathroom the usual 1 坪 in the corner
// with the most outer wall, its floor framing out and sills round it.
TEST_F(OwnerAns1, ASharedWashroomAndBathroomGetsItsBathroomInTheOuterCorner) {
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2400}});
  ok("create_wall", {{"points", json::array({{0, 2 * M}, {3 * M, 2 * M}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                     {"base", 600}, {"height", 2400}});
  const json first = frame({{"from_walls", true}});
  ok("create_room", {{"at", {1.5 * M, 3 * M}}, {"base", 600}, {"name", "洗面・浴室"}});
  const json made = frame({{"replace", first.at("frame")}});
  ASSERT_EQ(made.at("bath_floors").size(), 1u) << made.at("bath_floors").dump();
  const json b = made.at("bath_floors")[0];
  EXPECT_EQ(b.at("status"), "made") << b.dump();
  EXPECT_EQ(b.value("rule", std::string()), "shared_room_corner");
  EXPECT_EQ(b.at("x"), json::array({0, 2}));
  EXPECT_EQ(b.at("y"), json::array({2, 4}));
  // no floor framing inside it; the 洗面's part (x 2..3) keeps its joists
  bool inBath = false, inWash = false;
  for (const auto& p : parts("joist")) {
    const auto over = [&](double a, double b, double c, double d) { return p.x1 > a + 60 && p.x0 < b - 60 && p.y1 > c + 60 && p.y0 < d - 60; };
    inBath |= over(0, 2 * M, 2 * M, 4 * M);
    inWash |= over(2 * M, 3 * M, 2 * M, 4 * M);
  }
  EXPECT_FALSE(inBath);
  EXPECT_TRUE(inWash);
  EXPECT_EQ(fails("COM-01"), 0);
}
