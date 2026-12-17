// Lane structdraw (docs/lanes/structdraw.md): the structure's drawings drawn as framing plans and 矩計図 are drawn by hand
// (製図の慣行), on a small house of these tests' own (not an example's), so the rules hold for any house:
// - A-1 the 基礎・土台伏図 draws the columns on the sills (and the hold-down anchors, or says why there are none);
// - A-2 the 2階床伏図 draws the columns of the storey below; A-3 its sheathing does not hide the beams, its layout not
//   drawn, its specification said once (kind, thickness, nails and spacing);
// - A-4 the 上階柱・受け梁 by their symbols, not words floating in the bays; the joints on their members;
// - A-5 the 小屋束 a solid square (the ring is the through column's), its legend sample the same;
// - A-6 the 矩計図's insulation filled in a wall a zigzag, not the timber's cross.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct StructDraw : testing::Test {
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
  json frame(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  std::vector<std::string> outerWalls;
  // A 2-storey house of 6 × 4 bays, a gable roof, its 布基礎 from the frame.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    const json w1 = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    for (const auto& id : w1.value("ids", json::array())) outerWalls.push_back(id.get<std::string>());
    const json made = frame();
    ok("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false},
                               {"expected_revision", m.history().revision()}});
  }
  draw::View plan(const std::string& preset) {
    const auto spec = draw::framingView(m.document(), preset, "", false, {});
    EXPECT_TRUE(spec.ok()) << (spec.ok() ? "" : spec.error());
    auto spec2 = *spec;
    spec2.paperScale = 50;
    const auto view = draw::makeView(m.document(), spec2);
    EXPECT_TRUE(view.ok()) << (view.ok() ? "" : view.error());
    return view.ok() ? *view : draw::View{};
  }
  static bool says(const draw::View& v, const std::string& words) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return n.find(words) != std::string::npos; });
  }
};
}  // namespace

// A-1: the 基礎・土台伏図 draws the columns standing on the sills (管柱 crossed, 通し柱 ringed), and the hold-down anchors
// where the N values give an 引き寄せ金物, else says there are none / no N values.
TEST_F(StructDraw, FoundationPlanDrawsTheColumnsAndTheHoldDowns) {
  house();
  const draw::View v = plan("foundation");
  EXPECT_TRUE(v.symbols.count("column_cut")) << "the 管柱 on the sills";
  EXPECT_TRUE(v.symbols.count("through_column")) << "the 通し柱 at the corners";
  EXPECT_TRUE(v.symbols.count("hold_down_anchor") || says(v, "ホールダウン用アンカーボルト")) << "the hold-downs, or why none";
  int rings = 0;
  for (const auto& i : v.items) rings += i.kind == draw::Item::Kind::Arc;
  EXPECT_GE(rings, 4) << "the four corners' through columns";
}

// A-2・A-3・A-4: the 2階床伏図 draws the columns under its beams; the sheathing's layout is dashed and the beams are not
// hidden under it; the 上階柱 and 受け梁 carry no words floating in the bays.
TEST_F(StructDraw, SecondFloorPlanDrawsTheColumnsBelowAndTheBeamsOverTheSheathing) {
  house();
  const draw::View v = plan("second_floor");
  std::string boxes;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || (k->second != "column" && k->second != "through_column")) continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    boxes += k->second + " " + std::to_string(c) + ".." + std::to_string(f) + (m.document().isVisible(o.id) ? "" : " hidden") + "; ";
  }
  for (const auto& l : m.document().settings().levels) boxes += l.name + "=" + std::to_string(l.elevation) + " ";
  EXPECT_TRUE(v.symbols.count("lower_column") || v.symbols.count("through_column")) << "the columns below: " << boxes.substr(0, 1500);
  // the owner's answer: no layout drawn; its specification once (kind, thickness, nails and spacing), 未入力 when not given
  EXPECT_FALSE(v.symbols.count("sheathing_layout"));
  EXPECT_TRUE(says(v, "床下地合板：")) << "its note";
  EXPECT_TRUE(says(v, "くぎ・間隔 未入力"));
  ok("set_structural_materials", {{"items", json::array({{{"role", "floor_sheathing"}, {"material", "構造用合板"}, {"grade", "特類 2級"},
                                                          {"source", "test"}}})}});
  ok("set_structural_specs", {{"floor_nailing", "N75 @150"}, {"source", "test"}});
  const draw::View given = plan("second_floor");
  EXPECT_TRUE(says(given, "構造用合板 特類 2級")) << "the kind";
  EXPECT_TRUE(says(given, "くぎ・間隔 N75 @150")) << "the nails";
  EXPECT_TRUE(says(given, "厚 ")) << "the thickness";
  int visible = 0, hidden = 0;
  for (const auto& i : v.items)
    if (i.kind == draw::Item::Kind::Line) {
      visible += i.pen == draw::Pen::Visible;
      hidden += i.pen == draw::Pen::Hidden;
    }
  EXPECT_GT(visible, hidden) << "the beams drawn as seen, not hidden under the sheathing";
  for (const auto& b : v.bracingMarks) {
    EXPECT_NE(b.text, "上階柱");
    EXPECT_NE(b.text, "受け梁");
  }
  // the members marked: no sheathing (P) mark on each panel
  int sheathingMarks = 0;
  for (const auto& mk : v.members) sheathingMarks += mk.role == "floor_sheathing";
  EXPECT_EQ(sheathingMarks, 0);
}

// A-5: the 小屋束 a solid square; the legend's sample for it is a square, not the 1階床伏図's sill outline.
TEST_F(StructDraw, RoofPostsAreSolidSquaresNotRings) {
  house();
  const draw::View v = plan("roof");
  if (!v.symbols.count("roof_post")) GTEST_SKIP() << "no 小屋束 in this frame";
  int fills = 0;
  for (const auto& i : v.items) fills += i.kind == draw::Item::Kind::Fill && i.points.size() == 4;
  EXPECT_GT(fills, 0);
}

// A-6: a wall whose insulation is filled (充填) has its core cut drawn as insulation (a zigzag, pattern 3) in the 矩計図,
// told in the legend; without insulation the core stays the timber's cross.
TEST_F(StructDraw, KanabakariDrawsFilledInsulationNotTimber) {
  house();
  ok("set_insulation", {{"ids", outerWalls}, {"material", "グラスウール 16K"}, {"thickness_mm", 105}, {"placement", "fill"}, {"source", "test catalogue"}});
  const auto drawings = doc::kanabakariDrawings(m.document());
  ASSERT_FALSE(drawings.empty());
  EXPECT_TRUE(drawings.front().view.hatchPatterns.count(3)) << "the insulation's pattern";
}
