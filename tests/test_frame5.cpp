// Lane frame5 (docs/lanes/frame5.md): the 架構 round the persona re-check (2026-12-20).
//  N3-02: a frame made on a grid and made again from the walls took the old grid, not the walls' lines: a lean-to drawn
//         beyond the grid's last line had no plan, no 小屋組, and the sheets stopped at the old line.
//  N3-01: what a frame made again keeps of the hand-made parts is told in the preview (hand_edited).
//  N1-01: a 基礎天端 under GL+300 (告示1347号 第一 第3項三号) is told in the preview, stage 8 and check_drawing_set.
//  G-09:  the floor over a stair is opened (floor_openings made from the stairs), told where it is not.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Frame5 : testing::Test {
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
  static bool has(const json& text, const std::string& what) { return text.get<std::string>().find(what) != std::string::npos; }
  static bool anyHas(const json& list, const std::string& what) {
    for (const auto& t : list)
      if (t.is_string() && has(t, what)) return true;
    return false;
  }
};
}  // namespace

// N3-02
TEST_F(Frame5, AFrameMadeOnAGridTakesTheWallsLinesWhenMadeAgainFromTheWalls) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", json::array({M, M, M, M, M, M})}, {"y_spacings", json::array({M, M, M, M})}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2700}});
  const json first = ok("generate_frame", {{"from_walls", true}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(first.at("from_walls").at("grid").at("from"), "grid");
  const std::string id = first.at("frame");
  // a lean-to east of the grid's last line: three walls on the first one
  ok("create_wall", {{"points", json::array({{6 * M, 0}, {8 * M, 0}, {8 * M, 2 * M}, {6 * M, 2 * M}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2700}});
  const json again = ok("generate_frame", {{"from_walls", true}, {"replace", id}, {"on_modified", "preserve"}, {"preview", true}});
  EXPECT_EQ(again.at("from_walls").at("grid").at("from"), "walls") << again.at("from_walls").at("grid").dump();
  ASSERT_TRUE(again.contains("first_floor")) << again.dump().substr(0, 1500);
  const json x = again.at("first_floor").at("plan").at("x");
  EXPECT_NEAR(x[1].get<double>(), 8 * M, 1.0) << "the plan stopped at " << x.dump() << " (the old grid), not at the lean-to's wall";
}

// N3-01
TEST_F(Frame5, AFrameMadeAgainTellsTheHandMadePartsItKeeps) {
  const json made = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}});
  const std::string id = made.at("frame");
  const json none = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"replace", id}, {"on_modified", "preserve"}, {"preview", true}});
  ASSERT_TRUE(none.contains("hand_edited"));
  EXPECT_TRUE(none.at("hand_edited").empty());
  std::string column;
  const json listed = ok("list_objects");  // kept: a range-for over a temporary's member would dangle
  for (const auto& o : listed.at("objects"))
    if (o.contains("attributes") && o.at("attributes").value("kind", std::string()) == "column") {
      column = o.at("id");
      break;
    }
  ASSERT_FALSE(column.empty());
  ok("move", {{"ids", json::array({column})}, {"vector", {0, 0, 5}}});
  const json some = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"replace", id}, {"on_modified", "preserve"}, {"preview", true}});
  ASSERT_FALSE(some.at("hand_edited").empty()) << some.at("hand_edited").dump();
  EXPECT_FALSE(some.at("hand_edited")[0].at("name").get<std::string>().empty());
  EXPECT_GE(some.at("preserved").get<int>(), 1);
}

// N1-01
TEST_F(Frame5, AFoundationUnder300OverGlIsToldInThePreviewTheStageAndTheDrawingCheck) {
  const json ok600 = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"levels", {{"first_fl", 600}}}}}, {"preview", true}});
  EXPECT_FALSE(ok600.contains("foundation_rise")) << ok600.value("foundation_rise", json()).dump();
  const json low = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"levels", {{"first_fl", 450}}}}}});
  ASSERT_TRUE(low.contains("foundation_rise")) << low.dump().substr(0, 800);
  const double rise = low.at("foundation_rise").at("rise_mm");
  EXPECT_NEAR(rise, 450 - 84 - 140, 1e-6);
  EXPECT_NEAR(low.at("foundation_rise").at("shortfall_mm").get<double>(), 300 - rise, 1e-6);
  EXPECT_TRUE(anyHas(low.at("warnings"), "告示第1347号")) << low.at("warnings").dump().substr(0, 600);
  // stage 8 and the drawing check, from the levels as they are now
  const auto issues = construction::foundationRiseIssues(m.document());
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_NEAR(issues[0].shortfall, 300 - rise, 1e-6);
  bool stage = false;
  const json rows8 = ok("permit_checks", {{"stage", 8}});
  for (const auto& r : rows8.at("rows"))
    stage = stage || (has(r.at("item"), "基礎の立上りの地上部分の高さ") && has(r.at("details"), "1347") && r.at("state") != "参考値内");
  EXPECT_TRUE(stage);
  bool drawn = false;
  const json set = ok("check_drawing_set", {{"content", false}});
  for (const auto& f : set.at("model")) drawn = drawn || f.value("kind", std::string()) == "foundation_rise_short";
  EXPECT_TRUE(drawn);
}

// G-09
TEST_F(Frame5, TheFloorOverAStairIsOpenedWhenTheFrameIsMadeAndToldWhenItIsNot) {
  ok("create_stair", {{"path", {{M, 1.5 * M}, {5 * M, 1.5 * M}}}, {"base", 600}, {"rise", 2900}, {"width", 780}});
  const json inputs = {{"x_bays", 6}, {"y_bays", 3}, {"storeys", 2}, {"levels", {{"first_fl", 600}, {"second_fl", 3500}}}};
  // asked not to: the floor stays shut, and the stage and the check say so
  const json shut = frame({{"inputs", [&] { json i = inputs; i["stair_openings"] = "off"; return i; }()}});
  EXPECT_TRUE(shut.at("stair_openings").empty());
  const auto closed = Modeler::stairFloorIssues(m.document());
  ASSERT_EQ(closed.size(), 1u);
  EXPECT_GT(closed[0].closing, 0);
  bool stage = false;
  const json rows5 = ok("permit_checks", {{"stage", 5}});
  for (const auto& r : rows5.at("rows")) stage = stage || has(r.at("item"), "階段の上の床の開口");
  EXPECT_TRUE(stage);
  bool drawn = false;
  const json set = ok("check_drawing_set", {{"content", false}});
  for (const auto& f : set.at("model")) drawn = drawn || f.value("kind", std::string()) == "stair_floor_closed";
  EXPECT_TRUE(drawn);
  // made as it is by default: opened over the stair
  ok("delete", {{"ids", json::array({shut.at("frame")})}});
  const json open = frame({{"inputs", inputs}});
  ASSERT_FALSE(open.at("stair_openings").empty()) << open.dump().substr(0, 600);
  EXPECT_EQ(open.at("stair_openings")[0].at("status"), "made");
  EXPECT_TRUE(Modeler::stairFloorIssues(m.document()).empty());
  EXPECT_TRUE(anyHas(open.at("warnings"), "の上の 2 階の床を"));
}

// Lane frame5b (N3-02, still seen on the persona's copy): the frame made first was given its plan as an outline; made again
// from the walls (rectangles) its old outline was merged with the new rectangles, and the outline is read first: the plan
// stayed the old one and the lean-to east of it got no columns, no sills and no roof framing.
TEST_F(Frame5, AFrameMadeFromAnOutlineTakesTheWallsPlanWhenMadeAgainFromTheWalls) {
  const json first = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                        {"first_floor", {{"outline", json::array({{0, 0}, {6, 0}, {6, 4}, {0, 4}})}}}}}});
  const std::string id = first.at("frame");
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2700}});
  ok("create_wall", {{"points", json::array({{6 * M, 0}, {8 * M, 0}, {8 * M, 2 * M}, {6 * M, 2 * M}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2700}});
  // the drawing check tells the wall no frame member stands by (the lean-to's three walls: one 4-point polyline = 3 walls)
  const auto count = [&] {
    int n = 0;
    const json set = ok("check_drawing_set", {{"content", false}});
    for (const auto& f : set.at("model")) n += f.value("kind", std::string()) == "wall_without_frame";
    return n;
  };
  EXPECT_GE(count(), 1);
  const json again = ok("generate_frame", {{"from_walls", true}, {"replace", id}, {"on_modified", "preserve"}, {"preview", true}});
  ASSERT_TRUE(again.contains("first_floor")) << again.dump().substr(0, 1500);
  const json x = again.at("first_floor").at("plan").at("x");
  EXPECT_NEAR(x[1].get<double>(), 8 * M, 1.0) << "the plan stayed at " << x.dump() << " (the old outline), not at the lean-to's wall";
  // made for real: the lean-to has its columns, and the check has nothing to say
  frame({{"from_walls", true}, {"replace", id}, {"on_modified", "preserve"}});
  EXPECT_EQ(count(), 0);
  bool columnInLeanTo = false;
  const json listed = ok("list_objects");
  for (const auto& o : listed.at("objects"))
    if (o.value("name", std::string()).rfind("column column/", 0) == 0 && o.value("name", std::string()).find("column/8/") != std::string::npos) columnInLeanTo = true;
  EXPECT_TRUE(columnInLeanTo);
}
