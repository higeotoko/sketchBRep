// Lane roughopen1 (docs/lanes/roughopen1.md): the timbers round a window or a door stand outside of its frame's outline and the
// gap it is set with, not on the opening itself (内のり). The values: 日本サッシ協会「標準規格寸法」2021-04 (半外付), LIXIL MAP-530
// (室内ドア). On a small house of these tests' own.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoughOpening.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;

struct RoughOpen : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId south, inner;
  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void house() {
    for (const auto& [base, top] : {std::pair{FL1, FL2}, {FL2, PLATE}})
      ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"base", base}, {"height", top - base}});
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      const Bnd_Box b = m.document().worldBounds(o);
      if (b.CornerMax().Y() < 300 && b.CornerMax().Z() < FL2 + 100) south = o.id;
    }
    inner = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}}).at("ids")[0];
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  }
  void window(double x, double width, double height = 1100, double sill = 900) {
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {x, 0, FL1 + sill + height / 2}}, {"width", width}, {"height", height}, {"sill", sill}});
  }
  void innerDoor(const char* type) {
    ok("place_openings", {{"host", inner}, {"face_normal", {1, 0, 0}}, {"at", {3 * M, 1.5 * M, FL1 + 1000}}, {"width", 734}, {"height", 2023}, {"sill", 0}});
    ok("set_opening_fittings", {{"host", inner}, {"fitting", {{"type", type}}}});
  }
  json make(json args = {{"from_walls", true}}) {
    args["preview"] = true;
    const json preview = ok("generate_frame", args);
    args["preview"] = false, args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  struct Box { double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0}; ObjectId id; };
  std::vector<Box> all(const std::string& kind) const {
    std::vector<Box> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind || o.shape.IsNull() || o.attributes.count("display_only")) continue;
      const Bnd_Box b = m.document().worldBounds(o);
      Box p;
      for (int i = 0; i < 3; ++i) p.lo[i] = b.CornerMin().Coord(i + 1), p.hi[i] = b.CornerMax().Coord(i + 1);
      p.id = o.id;
      out.push_back(p);
    }
    return out;
  }
  // What stands round a plan point: the まぐさ's underside, the 窓台's top, the faces of the columns on both sides (w: the wall's axis).
  struct Hole { double top = 0, bottom = -1, left = -1e9, right = 1e9; ObjectId lintel, rightPost; };
  Hole hole(double x, double y, int w, double z) const {
    Hole h;
    const double at[2] = {x, y};
    const auto over = [&](const Box& b, int axis) { return at[axis] > b.lo[axis] - 1 && at[axis] < b.hi[axis] + 1; };
    for (const Box& b : all("lintel")) if (over(b, 0) && over(b, 1) && std::abs(b.lo[2] - z) < 1500 && b.lo[2] > z) h.top = b.lo[2], h.lintel = b.id;
    for (const Box& b : all("window_sill")) if (over(b, 0) && over(b, 1) && std::abs(b.hi[2] - z) < 1500 && b.hi[2] < z) h.bottom = b.hi[2];
    for (const char* kind : {"column", "through_column"})
      for (const Box& b : all(kind)) {
        if (!over(b, 1 - w) || b.lo[2] > z || b.hi[2] < z) continue;
        if (b.hi[w] < at[w]) h.left = std::max(h.left, b.hi[w]);
        if (b.lo[w] > at[w] && b.lo[w] < h.right) h.right = b.lo[w], h.rightPost = b.id;
      }
    return h;
  }
  static bool has(const json& words, const std::string& text) {
    for (const auto& w : words) if (w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  bool told() const {
    for (const auto& f : siteFits(m.document())) if (f.kind == "opening_frame_room") return true;
    return false;
  }
};
}  // namespace

TEST_F(RoughOpen, AWindowsTimbersStandOutsideOfTheSashAndItsGap) {
  house();
  window(1.5 * M, 600);
  make();
  const Hole h = hole(1.5 * M, 0, 0, FL1 + 1400);
  EXPECT_NEAR(h.top, FL1 + 2000 + 35, 0.6);     // the frame 30 over, the gap 5
  EXPECT_NEAR(h.bottom, FL1 + 900 - 40, 0.6);   // the frame 40 under, on the 窓台
  EXPECT_LE(h.left, 1.5 * M - 300 - 25 + 0.6);
  EXPECT_GE(h.right, 1.5 * M + 300 + 25 - 0.6);
  EXPECT_FALSE(told());
}

TEST_F(RoughOpen, APostMadeForAWindowStandsOffByTheFrame) {
  house();
  window(2 * M, 1200);  // over the grid line X3: its own posts on both sides
  make();
  const Hole h = hole(2 * M, 0, 0, FL1 + 1400);
  EXPECT_NEAR(h.left, 2 * M - 625, 0.6);
  EXPECT_NEAR(h.right, 2 * M + 625, 0.6);
}

TEST_F(RoughOpen, ADoorToTheFloorHasNothingUnderIt) {
  house();
  window(2 * M, 1650, 2000, 0);
  make();
  const Hole h = hole(2 * M, 0, 0, FL1 + 1000);
  EXPECT_NEAR(h.top, FL1 + 2000 + 35, 0.6);
  EXPECT_EQ(h.bottom, -1);
  EXPECT_GE(h.right - h.left, 1650 + 50 - 0.6);
}

TEST_F(RoughOpen, AnInnerHingedDoorHasItsOwnGapAndASlidingOneNone) {
  house();
  innerDoor("swing_single");
  make();
  Hole h = hole(3 * M, 1.5 * M, 1, FL1 + 1000);
  EXPECT_NEAR(h.top, FL1 + 2023 + 5, 0.6);
  EXPECT_LE(h.left, 1.5 * M - 367 - 5 + 0.6);
  EXPECT_GE(h.right, 1.5 * M + 367 + 5 - 0.6);
  ok("set_opening_fittings", {{"host", inner}, {"fitting", {{"type", "sliding_single"}}}});
  const auto list = m.openings(inner);
  ASSERT_TRUE(list);
  EXPECT_FALSE(roughOpening(m.document(), *m.document().find(inner), list->front()).any());  // no published words read for it
}

TEST_F(RoughOpen, AChosenProductsOwnOutline) {
  house();
  window(2 * M, 1650, 1100, 900);
  ok("set_opening_sash", {{"host", south}, {"index", 1}, {"product", "lixil-fgh-sliding-zairai-mado-16511"}, {"grade", "網入り"}, {"frame", "ブリッジ枠"}, {"glass", 0}});
  const auto room = [&] { return roughOpening(m.document(), *m.document().find(south), m.openings(south)->front()); };
  EXPECT_NEAR(room().aside(), 25, 1e-6);
  EXPECT_NEAR(room().above(), 35, 1e-6);
  EXPECT_NEAR(room().below(), 40, 1e-6);
  // The opening made as large as the frame itself: the gap only.
  ok("set_opening_sash", {{"host", south}, {"index", 1}, {"product", "lixil-fgh-sliding-zairai-mado-16511"}, {"grade", "網入り"}, {"frame", "ブリッジ枠"}, {"glass", 0}, {"size", "outer"}});
  EXPECT_NEAR(room().aside(), 5, 1e-6);
  EXPECT_NEAR(room().above(), 5, 1e-6);
  EXPECT_NEAR(room().below(), 0, 1e-6);
}

TEST_F(RoughOpen, AColumnOfTheGridStaysAndTheWindowsWidthIsTold) {
  house();
  window(2 * M, 1690);  // between X2 and X4, 1,715 clear: a frame and its gap ask 1,740
  const json placed = ok("generate_frame", {{"from_walls", true}, {"omit_columns_in_openings", true}});
  ASSERT_EQ(placed.at("opening_fits").size(), 1u) << placed.at("opening_fits").dump();
  const json fit = placed.at("opening_fits")[0];
  EXPECT_NEAR(fit.at("between_columns").get<double>(), 1715, 0.6);
  EXPECT_NEAR(fit.at("max_width").get<double>(), 1665, 0.6);
  EXPECT_NEAR(fit.at("standard_width").get<double>(), 1650, 0.6);
  EXPECT_TRUE(has(placed.at("warnings"), "窓・戸の幅を選び直します"));
  make();
  const Hole h = hole(2 * M, 0, 0, FL1 + 1400);
  EXPECT_NEAR(h.left, M + 52.5, 0.6);  // where the grid has them
  EXPECT_NEAR(h.right, 3 * M - 52.5, 0.6);
  EXPECT_TRUE(told());
}

TEST_F(RoughOpen, AWindowALittleOffIsToldHowFarToMove) {
  house();
  window(2 * M + 20, 1650);
  const json r = ok("generate_frame", {{"from_walls", true}, {"omit_columns_in_openings", true}});
  ASSERT_EQ(r.at("opening_fits").size(), 1u) << r.at("opening_fits").dump();
  EXPECT_NEAR(r.at("opening_fits")[0].at("shift_mm").get<double>(), -13, 0.01);
}

TEST_F(RoughOpen, TwoWindowsWithRoomForOnePostOnlyKeepIt) {
  house();
  window(1.5 * M + 200, 600);
  window(1.5 * M + 200 + 600 + 120, 600);  // 120 between them: one post, and not both frames
  const json made = make();
  int between = 0;
  const double mid = 1.5 * M + 200 + 360;
  for (const Box& b : all("column")) between += b.lo[1] < 60 && b.lo[2] < FL1 + 1400 && b.hi[2] > FL1 + 1400 && std::abs((b.lo[0] + b.hi[0]) / 2 - mid) < 20;
  EXPECT_EQ(between, 1);
  EXPECT_FALSE(made.at("opening_fits").empty());
}

TEST_F(RoughOpen, AHeadUnderTheBeamGoesNoHigherAndIsTold) {
  house();
  window(1.5 * M, 600);
  make();
  double under = 1e9;  // the beam over the window
  for (const Box& b : all("rim_beam"))
    if (b.lo[1] < 60 && b.lo[0] < 1.5 * M && b.hi[0] > 1.5 * M) under = std::min(under, b.lo[2]);
  ASSERT_LT(under, FL2);
  double deep = 0;
  for (const Box& b : all("lintel")) deep = b.hi[2] - b.lo[2];
  const double height = under - deep - 10 - (FL1 + 900);  // 10 left over the まぐさ where the frame asks for 35
  ok("set_opening_size", {{"host", south}, {"index", 1}, {"height", height}});
  ObjectId frame;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
  const json again = make({{"replace", frame}});
  const Hole h = hole(1.5 * M, 0, 0, FL1 + 1400);
  EXPECT_NEAR(h.top, FL1 + 900 + height + 10, 0.6);
  ASSERT_EQ(again.at("opening_fits").size(), 1u) << again.at("opening_fits").dump();
  EXPECT_NEAR(again.at("opening_fits")[0].at("head_lacks_mm").get<double>(), 25, 0.6);
}

TEST_F(RoughOpen, WhatAPersonMovedStaysAndIsTold) {
  house();
  window(2 * M, 1200);
  make();
  EXPECT_FALSE(told());
  const Hole h = hole(2 * M, 0, 0, FL1 + 1400);
  ok("move", {{"ids", {h.lintel}}, {"vector", {0, 0, -35}}});
  EXPECT_TRUE(told());
  ObjectId frame;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
  json args = {{"replace", frame}, {"on_modified", "preserve"}};
  const json again = make(args);
  EXPECT_NEAR(hole(2 * M, 0, 0, FL1 + 1400).top, FL1 + 2000, 0.6);
  EXPECT_TRUE(told());
  EXPECT_TRUE(has(again.at("warnings"), "手で決めた")) << again.at("warnings").dump();
}

// 例題E 2 階：the まぐさ, 35 higher, met the head of the brace on the other side of its column, both drawn to its middle.
TEST_F(RoughOpen, ALintelStopsAtTheFaceOfAColumnABraceComesTo) {
  house();
  window(2 * M, 1650, 1500, 900);
  make({{"from_walls", true}, {"inputs", {{"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}}}});
  ASSERT_EQ(all("brace").size(), 1u);
  bool seen = false;
  for (const Box& b : all("lintel"))
    if (b.lo[1] < 100 && b.hi[0] - b.lo[0] > 1600) {
      seen = true;
      EXPECT_NEAR(b.lo[0], M + 52.5, 0.6);  // the brace's column
      EXPECT_NEAR(b.hi[0], 3 * M, 0.6);     // no brace: to the middle, as every other one
    }
  EXPECT_TRUE(seen);
  EXPECT_EQ(ok("check_frame").dump().find("\"reason_code\":\"solid_intersection\",\"required\""), std::string::npos);
}

TEST_F(RoughOpen, AMovedWindowTakesThemAlongWhereTheyAreMadeAgain) {
  house();
  window(2 * M, 1200);
  make();
  const auto list = m.openings(south);
  ASSERT_TRUE(list);
  ASSERT_TRUE(m.moveOpening(south, list->front().index, gp_Vec(100, 0, 50)));
  const auto same = [](const Hole& a, const Hole& b) {
    EXPECT_NEAR(a.top, b.top, 0.6); EXPECT_NEAR(a.bottom, b.bottom, 0.6); EXPECT_NEAR(a.left, b.left, 0.6); EXPECT_NEAR(a.right, b.right, 0.6);
  };
  const Hole h = hole(2 * M + 100, 0, 0, FL1 + 1450);
  EXPECT_NEAR(h.top, FL1 + 2050 + 35, 0.6);
  EXPECT_NEAR(h.bottom, FL1 + 950 - 40, 0.6);
  EXPECT_NEAR(h.left, 2 * M + 100 - 625, 0.6);
  EXPECT_NEAR(h.right, 2 * M + 100 + 625, 0.6);
  ObjectId frame;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
  make({{"replace", frame}});
  same(hole(2 * M + 100, 0, 0, FL1 + 1450), h);
}

TEST_F(RoughOpen, TheOpeningsOwnSizeAndDaylightStay) {
  house();
  window(2 * M, 1200);
  const json before = ok("opening_schedule");
  make();
  // Lane wallsfirst3 (F15): the frame makes the storeys, and the window of the wall drawn before them is then on its own. All else stays.
  json after = ok("opening_schedule");
  ASSERT_EQ(after["openings"].size(), 1u);
  EXPECT_EQ(before["openings"][0]["level"], "");
  EXPECT_NE(after["openings"][0]["level"].get<std::string>().find("1FL"), std::string::npos) << after;
  after["openings"][0]["level"] = before["openings"][0]["level"];
  EXPECT_EQ(after, before);
}

TEST(RoughOpenWidths, TheStandardOnes) {
  EXPECT_EQ(standardSashWidth(1665), 1650);
  EXPECT_EQ(standardSashWidth(755), 740);
  EXPECT_EQ(standardSashWidth(100), 0);
}
