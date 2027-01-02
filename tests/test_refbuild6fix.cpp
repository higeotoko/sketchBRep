// Lane refbuild6fix (docs/lanes/refbuild6fix.md): what a second look at refbuild6 found: the lowest concrete of a place dug down,
// the ways under the floor it cuts, what a person put on the parts of a foundation made again, the 大引 on a bent room's
// re-entrant side. Every size here is the test's own.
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
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/UnderfloorReach.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct RefBuild6Fix : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string frame, plan;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  static std::string plain(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), ','), text.end());
    return text;
  }
  static json line(std::vector<std::array<double, 2>> p) {
    json out = json::array();
    for (const auto& q : p) out.push_back({q[0] * M, q[1] * M});
    return out;
  }
  // 6 x 4 bays, one storey; `inner`: walls inside, each with a sill under it, in bays.
  void house(const json& foundation, const std::vector<std::vector<std::array<int, 2>>>& inner) {
    json sills = json::array();
    for (const auto& w : inner)
      for (std::size_t k = 0; k + 1 < w.size(); ++k) sills.push_back({{"from", w[k]}, {"to", w[k + 1]}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", sills}}},
                                         {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = f.at("frame");
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    ok("create_wall", {{"points", line({{0, 0}, {6, 0}, {6, 4}, {0, 4}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", fl}});
    for (const auto& w : inner) {
      json points = json::array();
      for (const auto& p : w) points.push_back({p[0] * M, p[1] * M});
      ok("create_wall", {{"points", points}, {"thickness", 120}, {"height", 2700}, {"base", fl}});
    }
    ok("create_slab", {{"outline", line({{0, 0}, {6, 0}, {6, 4}, {0, 4}})}, {"top", fl}, {"thickness", 24}});
    json in = foundation;
    in["frame"] = frame;
    plan = ok("generate_foundation", {{"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  std::string room(double x, double y, const std::string& name) {
    return ok("create_room", {{"at", {x * M, y * M}}, {"base", fl}, {"name", name}}).at("id");
  }
  void again(json inputs = json::object(), json more = json::object()) {
    json args = {{"replace", plan}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    args.update(more);
    ok("generate_foundation", args);
  }
  std::string of(const Object& o, const std::string& key) const {
    if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
    const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
    const auto* def = instance ? m.document().findDefinition(instance->definitionId) : nullptr;
    if (!def || def->objects.size() != 1) return {};
    const auto it = def->objects[0].attributes.find(key);
    return it == def->objects[0].attributes.end() ? std::string() : it->second;
  }
  // The lowest concrete made for the place, from the shapes.
  double lowest(int no) const {
    double z = 1e300;
    for (const Object& o : m.document().objects())
      if (of(o, kFoundationDeep) == std::to_string(no)) z = std::min(z, m.document().worldBounds(o).CornerMin().Z());
    return z;
  }
  std::string foundationPlan() {
    draw::ViewSpec spec;
    spec.kind = draw::ViewKind::Plan;
    spec.framingPreset = "foundation";
    spec.paperScale = 50;
    spec.workInFull = true;
    spec.frame = gp_Ax3(gp_Pnt(0, 0, fl - 100), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
    std::string out;
    const auto view = draw::makeView(m.document(), spec);
    if (!view) return view.error();
    for (const auto& i : view->items) out += i.text + "\n";
    for (const auto& n : view->calculationNotes) out += n + "\n";
    return out;
  }
  std::string groundTable() {
    std::string out;
    for (const auto& t : foundationGroundTable(foundationGroundStudy(m.document())).rows)
      for (const auto& c : t) out += c + "\n";
    return out;
  }
  // Every place's lowest concrete is the shapes' own, and every sheet says it.
  void sameEverywhere(std::size_t places) {
    const auto zones = deepFoundations(m.document());
    ASSERT_EQ(zones.size(), places);
    double ground = 1e300;
    for (const auto& l : m.levels())
      if (l.name == "GL") ground = l.elevation;
    ASSERT_LT(ground, 1e299);
    const auto step = foundationStepDetailView(m.document(), true);
    ASSERT_TRUE(step.has_value());
    std::string section;
    for (const auto& n : step->calculationNotes) section += n + "\n";
    const std::string drawn = foundationPlan(), table = groundTable();
    for (const auto& z : zones) {
      EXPECT_NEAR(z.bottomZ, lowest(z.no), 0.01);
      const std::string words = "下端は GL−" + std::to_string(std::llround(ground - lowest(z.no)));
      // (the drawings write a figure with its comma)
      EXPECT_TRUE(has(plain(drawn), words)) << words << "\n" << drawn;
      EXPECT_TRUE(has(plain(section), words)) << words << "\n" << section;
      EXPECT_TRUE(has(plain(table), words)) << words << "\n" << table;
    }
  }
  std::vector<SiteFit> fits(const std::string& kind) const {
    std::vector<SiteFit> out;
    for (auto& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(f);
    return out;
  }
  json problems(const std::string& id) {
    const json all = ok("lowered_floors");
    for (const auto& e : all.at("lowered_floors"))
      if (e.at("room") == id) return e.at("problems");
    return json::array({"none"});
  }
};
}  // namespace

// The beams under the inner stems deeper than the outer edge, none at the outer edge, a place inside the house only, two places.
TEST_F(RefBuild6Fix, TheLowestConcreteIsTheSameOnEverySheet) {
  house({{"type", "mat"}, {"edge_depth", 150}, {"inner_depth", 300}, {"inner_width", 300}},
        {{{2, 0}, {2, 4}}, {{4, 0}, {4, 4}}, {{2, 1}, {4, 1}}, {{2, 3}, {4, 3}}});
  auto levels = m.levels();
  levels.push_back({"", "GL", fl - 530});
  ASSERT_TRUE(m.setLevels(levels));
  const std::string side = room(5, 2, "SIDE"), middle = room(3, 2, "MIDDLE");
  ok("lower_floor", {{"room", side}, {"drop", 600}, {"dig", true}});
  sameEverywhere(1);
  ok("undo");
  ok("lower_floor", {{"room", middle}, {"drop", 600}, {"dig", true}});
  sameEverywhere(1);
  // A second place, less deep, beside the first.
  ok("lower_floor", {{"room", side}, {"drop", 400}, {"dig", true}});
  sameEverywhere(2);
  EXPECT_TRUE(problems(side).empty()) << problems(side).dump();
  EXPECT_TRUE(problems(middle).empty()) << problems(middle).dump();
  again({{"edge_depth", 450}});
  sameEverywhere(2);
  again({{"inner_depth", 0}});
  sameEverywhere(2);
}

// The room across the house dug down: no way from one side to the other. Said in the answer, and the list of what does not fit
// asks for a 床下点検口, not for the foundation to be made again.
TEST_F(RefBuild6Fix, TheUnderfloorCutOffIsTold) {
  house({{"type", "mat"}}, {{{2, 0}, {2, 4}}, {{4, 0}, {4, 4}}});
  room(1, 2, "WEST"), room(5, 2, "EAST");
  const std::string middle = room(3, 2, "MIDDLE");
  ASSERT_EQ(underfloorReach(m.document()).parts.size(), 1u);
  const json r = ok("lower_floor", {{"room", middle}, {"drop", 600}, {"dig", true}});
  const json under = r.at("underfloor");
  EXPECT_EQ(under.at("passages_before"), 2);
  EXPECT_EQ(under.at("passages_after"), 0);
  EXPECT_EQ(under.at("parts"), 3);
  EXPECT_EQ(under.at("unreached").size(), 2u) << under.dump();
  const std::string text = under.at("text");
  EXPECT_TRUE(has(text, "2 か所から 0 か所に減りました")) << text;
  EXPECT_TRUE(has(text, "「MIDDLE」（掘り下げた所）")) << text;
  EXPECT_TRUE(has(r.at("notes").dump(), text));  // the window shows the notes
  ASSERT_EQ(fits("underfloor_no_hatch").size(), 1u);
  EXPECT_FALSE(has(fits("underfloor_no_hatch")[0].todo, "作り直す")) << fits("underfloor_no_hatch")[0].todo;
  ok("place_device", {{"kind", "floor_hatch"}, {"position", {1 * M, 2 * M, fl}}});
  const auto left = fits("underfloor_unreached");
  ASSERT_EQ(left.size(), 2u);
  for (const auto& f : left) {
    EXPECT_TRUE(has(f.todo, "床下点検口を足")) << f.todo;
    EXPECT_FALSE(has(f.todo, "全部つなぎます")) << f.todo;
  }
  // A 人通口 given by hand into the dug place comes out over the lowered floor: no way in, and it is said.
  const json hand = json::array({{{"at", {2 * M, 1.5 * M}}, {"width", 600}}, {{"at", {4 * M, 1.5 * M}}, {"width", 600}}});
  again({{"passages", hand}});
  EXPECT_EQ(underfloorReach(m.document()).overLowered, 2);
  EXPECT_EQ(fits("underfloor_unreached").size(), 2u);
  EXPECT_TRUE(has(ok("lower_floor", {{"room", middle}, {"drop", 610}, {"dig", true}}).at("underfloor").at("text"), "2 か所は、穴が下げた床に掛かる"));
  again({{"passages", nullptr}});
  // Put back: joined as before.
  ok("restore_floor", {{"room", middle}});
  EXPECT_TRUE(fits("underfloor_unreached").empty());
}

// With another way round, the passages go there: only the dug place itself is left.
TEST_F(RefBuild6Fix, ThePassagesGoRoundWhereTheyCan) {
  house({{"type", "strip"}}, {{{2, 0}, {2, 4}}, {{4, 0}, {4, 4}}, {{2, 2}, {4, 2}}});
  const std::string low = room(3, 1, "LOW");
  room(3, 3, "OTHER"), room(1, 2, "WEST"), room(5, 2, "EAST");
  const json r = ok("lower_floor", {{"room", low}, {"drop", 600}, {"dig", true}});
  EXPECT_EQ(r.at("underfloor").at("parts"), 2) << r.at("underfloor").dump();
  ASSERT_EQ(r.at("underfloor").at("unreached").size(), 1u);
  EXPECT_EQ(r.at("underfloor").at("unreached")[0].at("dug"), true);
  EXPECT_EQ(r.at("underfloor").at("passages_after"), 2);
}

// Made again, the foundation's parts keep all a person put on them that does not make the plan "modified"; what does is asked about.
TEST_F(RefBuild6Fix, WhatAPersonPutOnThePartsIsKept) {
  house({{"type", "mat"}}, {{{4, 0}, {4, 4}}});
  const std::string east = room(5, 2, "EAST");
  const auto stem = [&]() -> const Object* {
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && of(o, "kind") == "foundation_stem") return &o;
    return nullptr;
  };
  ok("set_insulation", {{"ids", {stem()->id}}, {"material", "TEST"}, {"thickness_mm", 50}, {"conductivity", 0.03}, {"source", "test"}, {"placement", "inside"}});
  for (const std::string exposure : {"other", "outside_air"}) {
    ASSERT_TRUE(m.setInsulationExposure({stem()->id}, exposure));
    const std::string was = stem()->id, insulation = of(*stem(), "insulation");
    again();
    ASSERT_EQ(stem()->id, was);  // (lane fuzz1: the same part)
    EXPECT_EQ(of(*stem(), "insulation_exposure"), exposure);
    EXPECT_EQ(of(*stem(), "insulation"), insulation);
    ok("lower_floor", {{"room", east}, {"drop", exposure == "other" ? 500 : 400}, {"dig", true}});
    EXPECT_EQ(of(*stem(), "insulation_exposure"), exposure);
    for (const Object& o : m.document().objects())
      if (isDeepPart(o)) EXPECT_EQ(o.attributes.count("insulation"), 0u);
  }
  // Another word of the person's: not lost without a word.
  ASSERT_TRUE(m.setAttribute({stem()->id}, "note", "mine"));
  const json r = run("generate_foundation", {{"replace", plan}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_TRUE(has(r.dump(), "手編集"));
}

// A bent room: no 大引 or post at the storey's height is left on the line its two rectangles meet in, and those outside stay.
TEST_F(RefBuild6Fix, NoGirderIsLeftOnABentRoomsLine) {
  house({{"type", "mat"}}, {{{2, 0}, {2, 2}, {4, 2}, {4, 4}}});
  const std::string bent = room(5, 1, "BENT");
  const auto usual = [&](bool in) {
    int n = 0;
    for (const Object& o : m.document().objects()) {
      const std::string kind = of(o, "kind");
      if (o.isContainer() || (kind != "floor_girder" && kind != "floor_post") || !of(o, "lowered_floor_room").empty()) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      const double x = (b.CornerMin().X() + b.CornerMax().X()) / 2 / M, y = (b.CornerMin().Y() + b.CornerMax().Y()) / 2 / M;
      n += (x > 2.05 && x < 5.95 && y > 0.05 && y < 3.95 && (y < 1.95 || x > 4.05)) == in;
    }
    return n;
  };
  const int outside = usual(false);
  EXPECT_GT(usual(true), 0);
  EXPECT_GT(outside, 0);
  ok("lower_floor", {{"room", bent}, {"drop", 200}});
  EXPECT_EQ(usual(true), 0);
  EXPECT_EQ(usual(false), outside);
  EXPECT_TRUE(problems(bent).empty()) << problems(bent).dump();
  // One put there by hand is not the frame's: making it again does not take it out, and it is not said to.
  ok("create_member", {{"start", {4.6 * M, 1 * M, fl - 100}}, {"end", {5.6 * M, 1 * M, fl - 100}}, {"section", {{"kind", "rectangle"}, {"width", 90}, {"depth", 90}}}, {"role", "floor_girder"}});
  ASSERT_EQ(problems(bent).size(), 1u);
  EXPECT_TRUE(has(problems(bent)[0], "選んで消す")) << problems(bent).dump();
}
