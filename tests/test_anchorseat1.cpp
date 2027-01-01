// docs/lanes/anchorseat1.md: the sills' anchor bolts and what lies on the sill. Where a joist, a board or a floor is, the washer and the
// nut are in a hole in the sill's top and the rod ends level with it; where the top is free the nut stands on it.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <algorithm>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"

using nlohmann::json;
using namespace sbr;

namespace {
struct AnchorSeat : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json());
  }
  struct Box { double x0, y0, z0, x1, y1, z1; bool sunk; };
  static std::string said(const doc::Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  std::vector<Box> all(const std::function<bool(const doc::Object&)>& which) {
    std::vector<Box> out;
    for (const auto& o : m.document().objects()) {
      if (o.shape.IsNull() || !which(o)) continue;
      Bnd_Box b = m.document().worldBounds(o);
      const double gap = b.GetGap();
      Box r{};
      b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
      r.x0 += gap, r.y0 += gap, r.z0 += gap, r.x1 -= gap, r.y1 -= gap, r.z1 -= gap;
      r.sunk = said(o, doc::kAnchorSeat) == doc::kAnchorSunk;
      out.push_back(r);
    }
    return out;
  }
  std::vector<Box> bolts() { return all([](const doc::Object& o) { return said(o, "kind") == "anchor_bolt"; }); }
  void noBoltIn(const char* edgeJoists);
  double sillTop() {
    double top = -1e300;
    for (const Box& b : all([](const doc::Object& o) { return said(o, "kind") == "sill"; })) top = std::max(top, b.z1);
    return top;
  }
  void frame(const char* edgeJoists = "on_line") {  // (a joist on each wall's line, over its bolts: lane subfloor1)
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"edge_joists", edgeJoists}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
};
}  // namespace

TEST_F(AnchorSeat, TheRodUnderAJoistEndsAtTheSillsTopWithItsEmbedment) {
  const doc::AnchorSpec spec = doc::anchorSpecOf(doc::StructuralSpecs{}, 105);
  const doc::AnchorRod free = doc::sillAnchorRod(spec, 140), sunk = doc::sillAnchorRod(spec, 140, 12, true);
  EXPECT_NEAR(free.length, 450, 1e-6);
  EXPECT_NEAR(free.over, 60, 1e-6);
  EXPECT_NEAR(sunk.length, 400, 1e-6);
  EXPECT_NEAR(sunk.over, 0, 1e-6);
  EXPECT_NEAR(sunk.embed, 260, 1e-6);
  EXPECT_GE(sunk.embed, spec.sillEmbed);
}

void AnchorSeat::noBoltIn(const char* edgeJoists) {
  frame(edgeJoists);
  const double top = sillTop();
  const auto rods = bolts();
  ASSERT_GE(rods.size(), 4u);
  int sunk = 0, free = 0;
  for (const Box& b : rods) {
    ++(b.sunk ? sunk : free);
    EXPECT_NEAR(b.z1, top + (b.sunk ? 0 : 60), 0.5);
  }
  if (std::string(edgeJoists) == "on_line") EXPECT_GT(sunk, 0);
  else EXPECT_EQ(sunk, 0);  // the 際根太 beside the walls' lines leave the sills' tops free
  EXPECT_GT(free, 0) << "the sill's top is free there: the nut stands on it";
  for (const Box& t : all([](const doc::Object& o) { const std::string k = said(o, "kind"); return k == "joist" || k == "floor_sheathing" || k == "column" || k == "stud"; }))
    for (const Box& b : rods)
      EXPECT_FALSE(b.x1 > t.x0 + 0.5 && b.x0 < t.x1 - 0.5 && b.y1 > t.y0 + 0.5 && b.y0 < t.y1 - 0.5 && b.z1 > t.z0 + 0.5 && b.z0 < t.z1 - 0.5) << b.x0 << "," << b.y0;
}
TEST_F(AnchorSeat, NoBoltGoesIntoWhatLiesOnTheSill) { noBoltIn("on_line"); }
TEST_F(AnchorSeat, NoBoltGoesIntoTheJoistsBesideTheWalls) { noBoltIn("beside_wall"); }

TEST_F(AnchorSeat, AFloorLaidOnTheSillSinksThemWhenTheyAreMadeAgain) {
  frame();
  const double top = sillTop();
  ok("create_slab", {{"outline", {{-60, -60}, {6 * 910 + 60, -60}, {6 * 910 + 60, 4 * 910 + 60}, {-60, 4 * 910 + 60}}}, {"top", top + 28}, {"thickness", 28}});
  const auto before = bolts();
  ok("set_structural_specs", {{"anchor_embed_mm", 250}, {"source", "試験"}});
  for (const Box& b : bolts()) {
    EXPECT_TRUE(b.sunk);
    EXPECT_NEAR(b.z1, top, 0.5);
    EXPECT_NEAR(b.z1 - b.z0, 400, 0.5);
  }
  ok("undo");
  const auto back = bolts();
  ASSERT_EQ(back.size(), before.size());
  for (std::size_t k = 0; k < back.size(); ++k) EXPECT_EQ(back[k].sunk, before[k].sunk);
}

TEST_F(AnchorSeat, ASteelCornerBraceIsDrawnAsItselfAndTheCommonNotesOnce) {
  test::exampleHouse(m, "n");
  const auto drawn = [&] {
    std::vector<std::string> pages;
    for (const auto& v : doc::jointDetailViews(m.document())) {
      std::string text;
      for (const auto& i : v.items) text += i.text + "|";
      for (const auto& n : v.calculationNotes) text += n + "|";
      pages.push_back(text);
    }
    return pages;
  };
  const auto count = [](const std::vector<std::string>& pages, const std::string& part) {
    return std::count_if(pages.begin(), pages.end(), [&](const std::string& t) { return t.find(part) != std::string::npos; });
  };
  const auto wood = drawn();
  ASSERT_GT(wood.size(), 2u);
  EXPECT_EQ(count(wood, "鋼製火打の端"), 0);
  EXPECT_EQ(count(wood, "Zマーク表示金物の形"), 1) << "the same note once";
  EXPECT_EQ(count(wood, "の注による。"), static_cast<long>(wood.size()) - 1);
  ok("set_structural_specs", {{"floor_bracing", "鋼製火打 HB"}, {"source", "試験"}});
  EXPECT_EQ(count(drawn(), "鋼製火打の端"), 1);
}
