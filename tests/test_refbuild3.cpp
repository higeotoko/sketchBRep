// Lane refbuild3 (docs/lanes/refbuild3.md): a room whose timber floor is let down (lower_floor): its floor, its own floor
// framing on 床束, the 土台 and stems round it, its ceiling height, the plans' words, and what is refused or 未評価.
// Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct RefBuild3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string frame, slab, living, sunk;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  // 6 x 4 bays, one storey, one room; a line on X4 parts the bays 4..6 off (no wall there).
  void house(bool foundation = true, double line = 4 * M) {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    frame = f.at("frame");
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                       {"height", 2700}, {"base", fl}});
    slab = ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}}).at("id");
    living = ok("create_room", {{"at", {M, M}}, {"base", fl}, {"name", "LIVING"}}).at("id");
    ok("set_room_finish", {{"id", living}, {"ceiling_height", 2400}});
    sunk = ok("divide_room", {{"points", json::array({{line, 0}, {line, 4 * M}})}, {"base", fl}, {"name", "PIT"}, {"at", {5 * M, 2 * M}}}).at("room");
    ok("set_room_finish", {{"id", sunk}, {"ceiling_height", 2400}});
    if (foundation)
      ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::string of(const Object& o, const std::string& key) const {
    if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
    const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
    const auto* def = instance ? m.document().findDefinition(instance->definitionId) : nullptr;
    if (!def || def->objects.size() != 1) return {};
    const auto it = def->objects[0].attributes.find(key);
    return it == def->objects[0].attributes.end() ? std::string() : it->second;
  }
  std::array<double, 6> box(const Object& o) const {
    std::array<double, 6> a{};
    m.document().worldBounds(o).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  json row() {
    const json all = ok("lowered_floors");
    for (const auto& e : all.at("lowered_floors"))
      if (e.at("room") == sunk) return e;
    return json::object();
  }
  double ceiling(const std::string& id) { return roomFinishOf(*m.document().find(id)).ceilingHeight; }
  std::string words(const std::string& preset) {
    draw::ViewSpec spec;
    spec.kind = draw::ViewKind::Plan;
    spec.framingPreset = preset;
    spec.paperScale = 50;
    spec.frame = gp_Ax3(gp_Pnt(0, 0, preset.empty() ? fl + 1000 : preset == "foundation" ? fl - 100 : fl - 30), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
    const auto view = draw::makeView(m.document(), spec);
    std::string out;
    if (!view) return view.error();
    for (const auto& i : view->items) out += i.text + "\n";
    return out;
  }
};
}  // namespace

// The floor, its framing, the 土台 and stems, the step: one undo step; the ceiling stays, so the room's height grows.
TEST_F(RefBuild3, ARoomsFloorIsLetDownInOneStep) {
  house();
  const auto before = m.history().undoCount();
  const json r = ok("lower_floor", {{"room", sunk}, {"drop", 250}});
  EXPECT_EQ(m.history().undoCount(), before + 1);
  EXPECT_NEAR(r.at("top_z").get<double>(), fl - 250, 1e-6);
  EXPECT_NEAR(r.at("area_m2").get<double>(), 8 * M * M / 1e6, 0.011);
  ASSERT_EQ(r.at("frames").size(), 1u);
  EXPECT_EQ(r.at("frames")[0].at("status"), "remade") << r.dump();
  ASSERT_EQ(r.at("foundations").size(), 1u);
  EXPECT_EQ(r.at("foundations")[0].at("status"), "remade") << r.dump();
  EXPECT_FALSE(r.at("steps").empty()) << r.dump();

  // The floor lies lower, inside the stems; the storey's floor is opened there.
  const Object* low = m.document().find(r.at("floor").get<std::string>());
  ASSERT_NE(low, nullptr);
  const auto b = box(*low);
  EXPECT_NEAR(b[5], fl - 250, 0.01);
  EXPECT_NEAR(b[0], 4 * M + 75, 0.01);
  EXPECT_NEAR(b[3], 6 * M - 75, 0.01);
  // Its own framing, nothing of the storey's left in it, and every piece of it over the concrete.
  const json now = row();
  EXPECT_GE(now.at("girders").get<int>(), 4) << now.dump();
  EXPECT_GE(now.at("posts").get<int>(), 8) << now.dump();
  EXPECT_TRUE(now.at("problems").empty()) << now.dump();
  double concrete = -1e300;
  int sills = 0;
  for (const Object& o : m.document().objects()) {
    if (o.isContainer() || o.shape.IsNull()) continue;
    const std::string kind = of(o, "kind");
    if (kind == "foundation_slab") concrete = std::max(concrete, box(o)[5]);
    const auto a = box(o);
    if (kind == "sill" && a[0] < 4 * M && a[3] > 4 * M && a[3] - a[0] < 200 && a[1] < 2 * M && a[4] > M) ++sills;
  }
  EXPECT_GT(sills, 0);  // a 土台 under the step
  for (const Object& o : m.document().objects())
    if (!o.isContainer() && of(o, "lowered_floor_room") == sunk && of(o, "kind") == "floor_girder") EXPECT_GT(box(o)[2], concrete);
  // The ceiling stays where it was; the other room's height is its own.
  EXPECT_NEAR(ceiling(sunk), 2650, 1e-6);
  EXPECT_NEAR(ceiling(living), 2400, 1e-6);
  // The areas stay.
  double sum = 0;
  for (const RoomInfo& room : m.rooms()) sum += room.centreArea;
  EXPECT_NEAR(sum, 24 * M * M, 1.0);
  // The drawing set's check says the one thing not evaluated (the floor's plane), and the earth floors' check asks for no 土間.
  const auto issues = loweredFloorIssues(m.document());
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_TRUE(has(issues[0], "水平構面は未評価")) << issues[0];
  EXPECT_TRUE(earthFloorIssues(m.document()).empty());

  ok("undo");
  EXPECT_TRUE(ok("lowered_floors").at("lowered_floors").empty());
  EXPECT_NEAR(ceiling(sunk), 2400, 1e-6);
}

// The frame and the interference check find nothing standing in anything because of it.
TEST_F(RefBuild3, NothingOfItStandsInAnotherPart) {
  house();
  const auto refusals = [&] {
    int n = 0;
    const json r = ok("check_frame", {{"frame", frame}});
    EXPECT_GT(r.at("results").size(), 50u);
    for (const auto& row : r.at("results")) n += row.at("status") == "fail";
    return std::pair<int, json>(n, r);
  };
  const int before = refusals().first;
  ok("lower_floor", {{"room", sunk}, {"drop", 250}});
  const auto after = refusals();
  EXPECT_LE(after.first, before) << after.second.dump().substr(0, 3000);
  const json clashes = ok("check_interference");
  for (const auto& c : clashes.value("clashes", json::array())) {
    const std::string text = c.dump();
    EXPECT_FALSE(has(text, "下げた床") || has(text, "段差") || has(text, "上がり框")) << text;
    for (const char* side : {"a", "b"}) {
      const std::string id = c.contains(side) && c.at(side).is_object() ? c.at(side).value("id", std::string()) : std::string();
      const Object* o = m.document().find(id);
      if (o) EXPECT_NE(of(*o, "lowered_floor_room"), sunk) << text;
    }
  }
}

// A room between two sides of one line of the outline (the mouth of a U): its sill joins both, not one into the other.
TEST_F(RefBuild3, ASillBetweenTwoSidesOfTheOutlineIsOneRun) {
  ok("generate_frame", {{"inputs", json::parse(R"({"x_bays": 6, "y_bays": 4, "storeys": 1,
      "first_floor": {"rectangles": [{"x": [0, 6], "y": [2, 4]}, {"x": [2, 4], "y": [0, 2]}]},
      "low_floors": [{"x": [2, 4], "y": [0, 2], "room": "r", "drop": 200}]})")},
                         {"preview", false}, {"expected_revision", m.history().revision()}});
  std::vector<std::array<double, 6>> on;
  for (const Object& o : m.document().objects())
    if (!o.isContainer() && !o.shape.IsNull() && of(o, "kind") == "sill") {
      const auto a = box(o);
      if (a[3] - a[0] > 200 && std::abs((a[1] + a[4]) / 2 - 2 * M) < 1) on.push_back(a);
    }
  std::sort(on.begin(), on.end());
  ASSERT_FALSE(on.empty());
  EXPECT_LT(on.front()[0], 100);
  EXPECT_GT(on.back()[3], 6 * M - 100);
  for (std::size_t k = 1; k < on.size(); ++k) EXPECT_LT(on[k - 1][3] - on[k][0], 1.0);
}

// The plans say it: the room's own FL, 「床を下げる」 on the floor framing and the foundation plans.
TEST_F(RefBuild3, ThePlansSayTheDrop) {
  house();
  ok("lower_floor", {{"room", sunk}, {"drop", 250}});
  EXPECT_TRUE(has(words(""), "(FL-250)")) << words("");
  EXPECT_TRUE(has(words("first_floor"), "床を下げる")) << words("first_floor");
  EXPECT_TRUE(has(words("foundation"), "この上の床を下げる")) << words("foundation");
}

// The 矩計図 through its outer wall: the floor by the FL and the drop, not as the storey's own, and what its heights are from.
TEST_F(RefBuild3, TheWallSectionNamesTheLoweredFloor) {
  house();
  ok("lower_floor", {{"room", sunk}, {"drop", 250}});
  std::string wall;
  for (const Object& o : m.document().objects())
    if (of(o, "kind") == "wall" && box(o)[0] > 5 * M) wall = o.id;
  ASSERT_FALSE(wall.empty());
  ok("set_detail_drawings", {{"kanabakari_walls", {wall}}});
  std::string words;
  for (const auto& d : kanabakariDrawings(m.document(), "A3", true)) {
    for (const auto& i : d.view.items) words += i.text + "\n";
    for (const auto& n : d.view.calculationNotes) words += n + "\n";
    for (const auto& p : d.view.members) words += p.text + "\n";
    for (const auto& r : d.table.rows)
      for (const auto& c : r) words += c + "\n";
  }
  EXPECT_TRUE(has(words, "下げた床（")) << words;
  EXPECT_TRUE(has(words, "-250）")) << words;
  EXPECT_TRUE(has(words, "下げた床の上から")) << words;
}

// Lowered again by another height and put back: the ceiling height and the 床の高さ as they were.
TEST_F(RefBuild3, ItIsChangedAndPutBack) {
  house();
  const std::size_t objects = m.document().objects().size();
  ok("lower_floor", {{"room", sunk}, {"drop", 250}});
  ok("lower_floor", {{"room", sunk}, {"drop", 150}});
  EXPECT_NEAR(ceiling(sunk), 2550, 1e-6);
  EXPECT_NEAR(row().at("drop").get<double>(), 150, 1e-6);
  ok("lower_floor", {{"room", sunk}, {"keep_ceiling", false}});
  EXPECT_NEAR(ceiling(sunk), 2400, 1e-6);
  ok("restore_floor", {{"room", sunk}});
  EXPECT_NEAR(ceiling(sunk), 2400, 1e-6);
  EXPECT_FALSE(roomFinishOf(*m.document().find(sunk)).floorOffset.has_value());
  EXPECT_EQ(m.document().objects().size(), objects);
}

// What cannot be made is refused, with nothing changed.
TEST_F(RefBuild3, WhatCannotBeMadeIsRefused) {
  house();
  const auto revision = m.history().revision();
  const auto refused = [&](json args, const std::string& why) {
    const json r = run("lower_floor", args);
    EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 500);
    EXPECT_TRUE(has(r.dump(), why)) << r.dump().substr(0, 800);
    EXPECT_EQ(m.history().revision(), revision);
  };
  refused({{"room", sunk}, {"drop", -100}}, "上げる形は");
  refused({{"room", sunk}}, "下げる寸法");
  refused({{"room", sunk}, {"drop", 900}}, "「基礎の底も掘り下げる」");  // the 大引 would reach the slab: refbuild6's dig is offered
  ok("lower_floor", {{"room", sunk}, {"drop", 150}});
  const json next = run("lower_floor", {{"room", living}, {"drop", 150}});  // over the line: two lowered floors with no wall between
  EXPECT_FALSE(next.value("ok", true));
  EXPECT_TRUE(has(next.dump(), "線だけで隣り合う室"));
}

// Off the frame's grid the frame is left and told 未評価, in the answer and in the drawing set's check; with no foundation the 床束 are.
TEST_F(RefBuild3, WhatIsNotEvaluatedIsTold) {
  house(true, 4 * M + 300);
  const json r = ok("lower_floor", {{"room", sunk}, {"drop", 150}});
  EXPECT_EQ(r.at("frames")[0].at("status"), "off_grid") << r.dump();
  ASSERT_FALSE(loweredFloorIssues(m.document()).empty());
  EXPECT_TRUE(has(loweredFloorIssues(m.document())[0], "未評価"));
}
TEST_F(RefBuild3, WithNoFoundationThePostsAreNotEvaluated) {
  house(false);
  ok("lower_floor", {{"room", sunk}, {"drop", 150}});
  bool told = false;
  for (const std::string& t : loweredFloorIssues(m.document())) told |= has(t, "床束の高さは未評価");
  EXPECT_TRUE(told);
}

// The storey's floor drawn without the room: the lowered floor is made like it all the same.
TEST_F(RefBuild3, TheStoreysFloorMayHaveBeenDrawnRoundIt) {
  house();
  ok("delete", {{"ids", {slab}}});
  ok("create_slab", {{"outline", json::array({{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
  const json r = ok("lower_floor", {{"room", sunk}, {"drop", 150}});
  ASSERT_TRUE(r.at("floor").is_string()) << r.dump();
  EXPECT_NEAR(box(*m.document().find(r.at("floor").get<std::string>()))[5], fl - 150, 0.01);
}

// The room taken away takes its floor and steps with it.
TEST_F(RefBuild3, ItGoesWithItsRoom) {
  house();
  const std::string floor = ok("lower_floor", {{"room", sunk}, {"drop", 150}}).at("floor");
  ok("delete", {{"ids", {sunk}}});
  EXPECT_EQ(m.document().find(floor), nullptr);
  for (const Object& o : m.document().objects()) EXPECT_NE(of(o, "kind"), "entrance_step");
}
