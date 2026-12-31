// docs/lanes/structfix1.md: every figure of the joints is drawn with the column, beam, sill, foundation and rafter of its own places; the
// permit's foundation section has the insulation where the other sheets have it; what is open of the 継手・仕口 is said the same everywhere.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
std::string said(const draw::View& v) {
  std::string out;
  for (const auto& i : v.items)
    if (!i.text.empty()) out += i.text + "\n";
  for (const auto& n : v.calculationNotes) out += n + "\n";
  return out;
}
std::string joints(const doc::Document& d) {
  std::string out;
  for (const auto& v : doc::jointDetailViews(d)) out += said(v);
  return out;
}
struct StructFix1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
};
std::vector<std::string> jointRow(const doc::Document& d) {
  for (const auto& row : doc::structuralSpecTable(d).rows)
    if (row.size() > 3 && has(row[0], "継手又は仕口")) return row;
  return {};
}
}  // namespace

// 例題H: 105 columns, the 通し柱 120; the beams at those 240 and more, the smallest 小梁 150.
TEST_F(StructFix1, AFigureHasTheColumnAndTheBeamOfItsPlaces) {
  test::exampleHouse(m, "h");
  const std::string text = joints(m.document());
  EXPECT_FALSE(has(text, "胴差・梁 120×150") || has(text, "胴差・梁 105×150")) << text;
  EXPECT_TRUE(has(text, "柱 120×120")) << text;
  EXPECT_TRUE(has(text, "ほかに ")) << text;
  // The tables' offset of the hold-downs' bolts: that of the other columns too.
  EXPECT_TRUE(has(doc::anchorSpecOf(m.document()).holdWords(), "の所は 100")) << doc::anchorSpecOf(m.document()).holdWords();
}

// 例題N: a corner's hold-downs in the L of the foundation; a roof of 登り梁 with a lower one of rafters.
TEST_F(StructFix1, OnlyTheJointsTheHouseHas) {
  test::exampleHouse(m, "n");
  const std::string text = joints(m.document());
  EXPECT_FALSE(has(text, "垂木と棟木")) << text;
  // (ち) is at the 通し柱 alone, the whole figure at a 105: its anchor's offset is its own.
  EXPECT_TRUE(has(text, "柱 120×120。アンカーボルト M16 は柱の芯から 100")) << text;
  for (const char* figure : {"登り梁と桁", "登り梁と棟木", "垂木と垂木掛け", "隅の柱の柱脚（上から見た図）"}) EXPECT_TRUE(has(text, figure)) << figure << "\n" << text;
}

// The insulation on the outer stem alone: one board on the whole section, on the side it is given.
TEST_F(StructFix1, TheFoundationsInsulationIsTheOuterStems) {
  for (const char* type : {"mat", "strip"})
    for (const char* side : {"inside", "outside"}) {
      m.newDocument();
      ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
      const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
      ok("generate_foundation", {{"inputs", {{"type", type}, {"frame", f.at("frame")}, {"passages_auto", false}, {"inner_stem_width", 150}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
      json stems = json::array();
      for (const auto& o : m.document().objects())
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "foundation_stem") stems.push_back(o.id);
      ASSERT_FALSE(stems.empty());
      ok("set_insulation", {{"ids", stems}, {"material", "押出法ポリスチレンフォーム"}, {"thickness_mm", 45}, {"placement", side}, {"source", "試験"}});
      const auto view = doc::foundationDetailView(m.document());
      ASSERT_TRUE(view);
      ASSERT_TRUE(has(said(*view), "内部の立上り")) << said(*view);
      int boards = 0;
      // (the outer figure's items are first, then its title, then the inner one's)
      const std::string text = said(*view);
      const auto title = text.find("外周の立上り（断面記号");
      ASSERT_NE(title, std::string::npos) << text;
      EXPECT_NE(text.substr(0, title).find("基礎断熱材"), std::string::npos) << type << " " << side << "\n" << text;
      EXPECT_EQ(text.find("基礎断熱材", title), std::string::npos) << type << " " << side << "\n" << text;
      for (const auto& i : view->items) {
        if (i.kind != draw::Item::Kind::Polyline || i.points.size() < 4) continue;
        double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
        for (const auto& p : i.points) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X()), v0 = std::min(v0, p.Y()), v1 = std::max(v1, p.Y());
        boards += std::abs(u1 - u0 - 45) < 0.1 && v1 - v0 > 150;
      }
      // (outside, the ground hides a part of the board: no closed outline is left of it)
      if (side == std::string("inside")) EXPECT_EQ(boards, 1) << type;
      else EXPECT_LE(boards, 1) << type;
    }
}

TEST_F(StructFix1, WhatIsOpenOfTheJointsIsSaidTheSame) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("set_structural_specs", {{"joints", "告示1460号による金物"}, {"source", "試験"}});
  EXPECT_TRUE(has(joints(m.document()), "未入力：継手の形・仕口の形"));
  auto row = jointRow(m.document());
  ASSERT_EQ(row.size(), 4u);
  EXPECT_EQ(row[3], "未入力");
  EXPECT_TRUE(has(row[1], "未入力：継手の形・仕口の形")) << row[1];
  ok("set_structural_specs", {{"joints", "継手は腰掛け鎌継ぎ、仕口は蟻掛けと大入れ 15"}, {"source", "試験"}});
  row = jointRow(m.document());
  const bool open = has(joints(m.document()), "未入力：継手の形") || has(joints(m.document()), "大入れの寸法・");
  EXPECT_EQ(row[3], open ? "未入力" : "入力済み") << row[1];
}

// (Lane jointdraw2, which had no test of its own:) the sills' bolts in the model are the specifications' ones, in the same undo step; one
// that was changed by hand stays as it is.
TEST_F(StructFix1, TheSillsBoltsFollowTheSpecifications) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  // (lane anchorseat1: 400 where a joist lies on the sill, its nut in the sill)
  struct Rod { std::string id; double low, high, whole; };
  const auto rods = [&] {
    std::vector<Rod> out;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "anchor_bolt") continue;
      const json at = ok("get_object", {{"id", o.id}});
      const json& box = at.contains("bounds") ? at.at("bounds") : at.at("bounding_box");
      out.push_back({o.id, box.at("min").at(2).get<double>(), box.at("max").at(2).get<double>(), o.attributes.count("anchor_seat") ? 400.0 : 450.0});
    }
    return out;
  };
  const auto before = rods();
  ASSERT_GE(before.size(), 4u);
  for (const Rod& r : before) EXPECT_NEAR(r.high - r.low, r.whole, 0.5);
  ok("move", {{"ids", {before[0].id}}, {"vector", {30, 0, 0}}});
  ok("set_structural_specs", {{"anchor_embed_mm", 350}, {"source", "試験"}});
  const auto after = rods();
  ASSERT_EQ(after.size(), before.size());
  for (std::size_t k = 0; k < after.size(); ++k) {
    EXPECT_EQ(after[k].id, before[k].id);
    EXPECT_NEAR(after[k].high, before[k].high, 60) << k;
    if (k == 0) EXPECT_NEAR(after[k].low, before[k].low, 0.5);
    else EXPECT_LE(after[k].low, before[k].low - 50) << k;
  }
  ok("undo");
  for (const Rod& r : rods()) EXPECT_NEAR(r.high - r.low, r.whole, 0.5);
}
