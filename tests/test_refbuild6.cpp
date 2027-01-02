// Lane refbuild6 (docs/lanes/refbuild6.md): the foundation's bottom dug down under a floor let down (lower_floor's dig): the
// lowered concrete, the walls and the slope between the heights, the digging, the drawings' words, the refusals.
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
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/geom/Measure.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct RefBuild6 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string frame, slab, living, sunk, plan;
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
  void house(json foundation = {{"type", "mat"}}, double line = 4 * M) {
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
    if (foundation.is_object()) {
      foundation["frame"] = frame;
      plan = ok("generate_foundation", {{"inputs", foundation}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    }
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
    spec.workInFull = true;  // the construction set's: F2
    spec.frame = gp_Ax3(gp_Pnt(0, 0, preset.empty() ? fl + 1000 : preset == "foundation" ? fl - 100 : fl - 30), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
    const auto view = draw::makeView(m.document(), spec);
    std::string out;
    if (!view) return view.error();
    for (const auto& i : view->items) out += i.text + "\n";
    for (const auto& n : view->calculationNotes) out += n + "\n";
    for (const auto& n : view->leftOutWords) out += n + "\n";  // lane plainframe1 (10): what is to be decided is told by the check
    for (const auto& k : view->symbols) out += "[" + k + "]\n";
    return out;
  }
  std::vector<const Object*> parts(const std::string& kind, bool deep) const {
    std::vector<const Object*> out;
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && !o.shape.IsNull() && of(o, "kind") == kind && isDeepPart(o) == deep) out.push_back(&o);
    return out;
  }
  // The solid's volume over the plan point's square, by the kinds that hold there: every concrete part, and any two of them apart.
  double volume() const {
    double v = 0;
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && !o.shape.IsNull() && of(o, "kind").rfind("foundation_", 0) == 0) v += geom::volume(o.shape);
    return v / 1e9;
  }
  json shapes() const {
    json out = json::array();
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && !o.shape.IsNull() && of(o, "kind").rfind("foundation_", 0) == 0)
        out.push_back({of(o, "kind"), std::round(geom::volume(o.shape)), std::round(box(o)[2] * 10), std::round(box(o)[5] * 10)});
    std::sort(out.begin(), out.end());
    return out;
  }
};
}  // namespace

// べた基礎: a drop the 大引 had no room for is made with the slab as much lower; the room to the slab is the storey's own.
TEST_F(RefBuild6, TheMatGoesDownWithTheFloor) {
  house();
  EXPECT_FALSE(run("lower_floor", {{"room", sunk}, {"drop", 700}}).value("ok", true));
  const double slabTop = box(*parts("foundation_slab", false).at(0))[5], concrete = volume();
  const auto undo = m.history().undoCount();
  const json r = ok("lower_floor", {{"room", sunk}, {"drop", 700}, {"dig", true}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  const auto deep = parts("foundation_slab", true);
  ASSERT_EQ(deep.size(), 1u);
  const auto b = box(*deep[0]);
  EXPECT_NEAR(b[5], slabTop - 700, 0.01);
  EXPECT_NEAR(b[5] - b[2], 150, 0.01);
  EXPECT_NEAR(b[0], 4 * M - 75, 0.01);  // to the stems' outer faces
  EXPECT_NEAR(b[3], 6 * M + 75, 0.01);
  EXPECT_NEAR(box(*parts("foundation_slab", false).at(0))[5], slabTop, 0.01);
  ASSERT_EQ(parts("foundation_step", true).size(), 1u);
  const auto step = box(*parts("foundation_step", true)[0]);
  EXPECT_NEAR(step[5], slabTop, 0.01);
  EXPECT_NEAR(step[0], 4 * M - 75 - 700, 0.5);  // the slope runs as far as it goes down, towards the house only
  EXPECT_NEAR(step[3], 6 * M + 75, 0.5);
  EXPECT_GT(volume(), concrete);
  const json now = row();
  EXPECT_TRUE(now.at("problems").empty()) << now.dump();
  EXPECT_NEAR(now.at("dig").get<double>(), 700, 1e-6);
  const auto zones = deepFoundations(m.document());
  ASSERT_EQ(zones.size(), 1u);
  EXPECT_TRUE(zones[0].inner);
  // Digging: the place itself, and the wedge under the slab beside it (a triangle 700 x 700 along the house's 4 bays).
  const double place = (2 * M + 150) * (4 * M + 150) * 700 / 1e9, wedge = 700.0 * 700 / 2 * (4 * M + 150) / 1e9;
  EXPECT_NEAR(zones[0].excavationM3, place + wedge, 0.15);
  EXPECT_GT(zones[0].excavationM3, place + 0.8 * wedge);
  for (const Object& o : m.document().objects())
    if (!o.isContainer() && of(o, "lowered_floor_room") == sunk && of(o, "kind") == "floor_girder") EXPECT_GT(box(o)[2], b[5]);
  // Nothing of the foundation stands in another part, or the framing in it.
  const json clashes = ok("check_interference");
  for (const auto& c : clashes.value("clashes", json::array()))
    for (const char* side : {"a", "b"}) {
      const Object* o = m.document().find(c.contains(side) && c.at(side).is_object() ? c.at(side).value("id", std::string()) : std::string());
      if (o) EXPECT_FALSE(isDeepPart(*o)) << c.dump();
    }
  // The usual depth in the ground is not read deeper by it; the place has a row of its own, not judged.
  bool told = false;
  for (const auto& t : foundationGroundTable(foundationGroundStudy(m.document())).rows)
    for (const auto& c : t) told |= has(c, "掘り下げた所の基礎");
  EXPECT_TRUE(told);
  ok("undo");
  EXPECT_NEAR(volume(), concrete, 1e-9);
  EXPECT_TRUE(deepFoundations(m.document()).empty());
}

// 布基礎 with the 防湿コンクリート; the footings round the place and the slab in it go down.
TEST_F(RefBuild6, AStripFoundationGoesDownToo) {
  house({{"type", "strip"}, {"damp_proof_thickness", 60}});
  const double foot = box(*parts("foundation_footing", false).at(0))[2], damp = box(*parts("foundation_damp_proof", false).at(0))[5];
  ok("lower_floor", {{"room", sunk}, {"drop", 900}, {"dig", 600}});
  ASSERT_EQ(parts("foundation_footing", true).size(), 1u);
  EXPECT_NEAR(box(*parts("foundation_footing", true)[0])[2], foot - 600, 0.01);
  ASSERT_EQ(parts("foundation_damp_proof", true).size(), 1u);
  EXPECT_NEAR(box(*parts("foundation_damp_proof", true)[0])[5], damp - 600, 0.01);
  EXPECT_EQ(parts("foundation_step", true).size(), 1u);
  EXPECT_TRUE(row().at("problems").empty()) << row().dump();
}

// With beams under the inner stems, a stem across the place, an L and a place in the middle of the house.
TEST_F(RefBuild6, OtherShapesOfTheMat) {
  house({{"type", "mat"}, {"inner_depth", 150}, {"inner_stem_width", 120}});
  const auto dig = [&](json zones) {
    return run("generate_foundation", {{"replace", plan}, {"inputs", {{"deep_zones", zones}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  };
  const auto rect = [](double x0, double y0, double x1, double y1) {
    return json::array({{x0 * M, y0 * M}, {x1 * M, y0 * M}, {x1 * M, y1 * M}, {x0 * M, y1 * M}});
  };
  const double concrete = volume();
  const json before = shapes();
  for (const json& zones : {json::array({{{"outline", rect(2, 1, 4, 3)}, {"depth", 300}}}),
                            json::array({{{"outline", rect(0, 0, 2, 2)}, {"depth", 300}, {"slope", 0}}}),
                            json::array({{{"outline", json::array({{0, 0}, {4 * M, 0}, {4 * M, 2 * M}, {2 * M, 2 * M}, {2 * M, 4 * M}, {0, 4 * M}})}, {"depth", 250}, {"slope", 400}}}),
                            json::array({{{"outline", rect(0, 0, 2, 4)}, {"depth", 300}}, {{"outline", rect(2, 0, 4, 4)}, {"depth", 500}}})}) {
    const json r = dig(zones);
    ASSERT_TRUE(r.value("ok", false)) << zones.dump() << r.dump().substr(0, 1500);
    EXPECT_EQ(parts("foundation_slab", true).size(), zones.size());
    EXPECT_GT(volume(), concrete);
    for (const auto& z : deepFoundations(m.document())) EXPECT_GT(z.excavationM3, z.areaM2 * z.depth / 1000 * 0.99);
  }
  // Taken away: the shapes as they were.
  ASSERT_TRUE(dig(json()).value("ok", false));
  EXPECT_EQ(shapes(), before);
  EXPECT_FALSE(dig(json::array({{{"outline", rect(4, 0, 7, 2)}, {"depth", 300}}})).value("ok", true));  // out of the house
  EXPECT_FALSE(dig(json::array({{{"outline", rect(0, 0, 3, 2)}, {"depth", 300}}, {{"outline", rect(2, 0, 4, 2)}, {"depth", 300}}})).value("ok", true));
}

// Kept, changed with the floor, taken away; restore_floor puts the foundation back.
TEST_F(RefBuild6, ItFollowsTheFloorAndGoesBack) {
  house();
  const json before = shapes();
  ok("lower_floor", {{"room", sunk}, {"drop", 500}, {"dig", true}});
  ok("lower_floor", {{"room", sunk}, {"drop", 300}});
  EXPECT_NEAR(deepFoundations(m.document()).at(0).depth, 300, 1e-6);
  ok("lower_floor", {{"room", sunk}, {"dig", 200}});
  ok("lower_floor", {{"room", sunk}, {"drop", 250}});
  EXPECT_NEAR(deepFoundations(m.document()).at(0).depth, 200, 1e-6);
  EXPECT_TRUE(row().at("problems").empty()) << row().dump();
  ok("lower_floor", {{"room", sunk}, {"dig", false}});
  EXPECT_TRUE(deepFoundations(m.document()).empty());
  EXPECT_TRUE(parts("foundation_slab", true).empty());
  ok("lower_floor", {{"room", sunk}, {"dig", true}});
  EXPECT_FALSE(deepFoundations(m.document()).empty());
  // The foundation made again without it by hand is told.
  ok("generate_foundation", {{"replace", plan}, {"inputs", {{"deep_zones", nullptr}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_TRUE(has(row().at("problems").dump(), "今の基礎に入っていません"));
  ok("lower_floor", {{"room", sunk}, {"dig", true}});
  ok("restore_floor", {{"room", sunk}});
  EXPECT_EQ(shapes(), before);
}

// Lane sameid1: the damp-proof concrete's top under the GL is said for the place dug down too (it was said of the usual one alone).
TEST_F(RefBuild6, TheDampProofConcreteInThePlaceDugDown) {
  house({{"type", "strip"}, {"stem_height", 1000}, {"damp_proof_thickness", 60}});
  EXPECT_FALSE(has(words("foundation"), "掘り下げた所（PIT）の防湿コンクリート"));
  ok("lower_floor", {{"room", sunk}, {"drop", 600}, {"dig", 300}});
  const std::string all = words("foundation");
  const auto figure = [&](const std::string& from) {
    const auto at = all.find(from);
    return at == std::string::npos ? -1 : std::atoi(all.c_str() + at + from.size());
  };
  const int usual = figure("上端が GL より "), dug = figure("掘り下げた所（PIT）の防湿コンクリートの上端は GL より ");
  EXPECT_GT(usual, 0) << all;
  EXPECT_EQ(dug, usual + 300) << all;
}

// The plans, the section and the quantities say it; the thicknesses under it come from the person's words only.
TEST_F(RefBuild6, TheDrawingsAndTheQuantitiesSayIt) {
  house();
  EXPECT_FALSE(foundationStepDetailView(m.document(), true).has_value());
  EXPECT_FALSE(has(words("foundation"), "下げる"));
  ok("lower_floor", {{"room", sunk}, {"drop", 600}, {"dig", true}});
  EXPECT_TRUE(has(words("foundation"), "耐圧盤を 600 下げる")) << words("foundation");
  EXPECT_TRUE(has(deepFoundationNotes(m.document()).at(0), "「PIT」の下"));
  // lane plainframe1 (6): the deep section's mark is drawn; the line of which sheet it is on is not
  EXPECT_TRUE(has(words("foundation"), "[foundation_section_mark_2]")) << words("foundation");
  const auto text = [&](bool works) {
    std::string out;
    const auto v = foundationStepDetailView(m.document(), works);
    if (!v) return out;
    for (const auto& n : v->calculationNotes) out += n + "\n";
    for (const auto& b : v->bracingMarks) out += b.text + "\n";
    for (const auto& i : v->items) out += i.text + "\n";
    for (const auto& d : v->dimensions) out += d.text + "\n";
    return out;
  };
  EXPECT_TRUE(has(text(true), "斜めの打ち増し")) << text(true);
  EXPECT_TRUE(has(text(true), "未評価"));
  EXPECT_TRUE(has(text(true), "砕石（標準）")) << text(true);
  EXPECT_FALSE(has(text(false), "砕石"));  // the 提出用 set's: nothing of the works
  const auto zone = deepFoundations(m.document()).at(0);
  EXPECT_TRUE(has(deepQuantityWords(m.document(), zone), "根切り")) << deepQuantityWords(m.document(), zone);
}

TEST_F(RefBuild6, WhatCannotBeDugIsRefused) {
  house(json());
  const auto refused = [&](json args, const std::string& why) {
    const auto revision = m.history().revision();
    args["room"] = sunk;
    const json r = run("lower_floor", args);
    EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 500);
    EXPECT_TRUE(has(r.dump(), why)) << r.dump().substr(0, 800);
    EXPECT_EQ(m.history().revision(), revision);
  };
  refused({{"drop", 300}, {"dig", true}}, "まだありません");
  refused({{"drop", 300}, {"dig", 5}}, "10〜1500");
  refused({{"drop", 300}, {"dig", "deep"}}, "dig");
  ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  refused({{"drop", 300}, {"dig", true}, {"foundation", false}}, "一緒に使えません");
  refused({{"drop", 900}, {"dig", 100}}, "「基礎の底も掘り下げる」");  // not deep enough for the 大引
}
