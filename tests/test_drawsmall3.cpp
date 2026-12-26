// Lane drawsmall3 (docs/lanes/drawsmall3.md): what a reader of the examples' sheets could take for something else, each on a
// house of the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/AirPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct DrawSmall3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json());
  }
  // A house of one room, a 筋かい standing in the wall X = 0 from y 1000 to y 2000.
  std::string house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
    ok("create_room", {{"name", "台所"}, {"at", {3000, 2000, 0}}});
    const std::string brace = ok("create_polygon", {{"points", {{-15, 1000, 0}, {-15, 1105, 0}, {-15, 2000, 2700}, {-15, 1895, 2700}}}})["id"];
    ok("extrude", {{"id", brace}, {"distance", 30}});
    ok("set_attribute", {{"ids", {brace}}, {"key", "kind"}, {"value", "brace"}});
    return brace;
  }
  json hood(double x, double y, const std::string& duct) {
    json args{{"kind", "range_hood"}, {"position", {x, y, 2100}}, {"airflow", {-1, 0}}};
    if (!duct.empty()) args["duct"] = duct;
    return ok("place_device", args);
  }
  std::string words(const std::string& name) {
    DrawingSetSpec spec;
    spec.purpose = "construction";
    const auto made = drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    std::string out;
    for (std::size_t i = 0; made && i < made->names.size(); ++i)
      if (has(made->names[i], name))
        for (const auto& t : made->sheets[i].items)
          if (t.kind == draw::Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};
}  // namespace

// 例題F・N: a duct 5 mm beside a 筋かい was on no sheet.
TEST_F(DrawSmall3, HowFarAGivenDuctPassesFromABraceIsMeasured) {
  house();
  hood(100, 1400, "φ150 亜鉛鉄板");  // the brace is at y 1,695–1,800 at that height
  auto gaps = ductBraceGaps(m.document());
  ASSERT_EQ(gaps.size(), 1u);
  EXPECT_GT(gaps[0].gap, 150.0);
  EXPECT_LT(gaps[0].gap, 295.0);
  const double first = gaps[0].gap;
  // 50 mm wider: 25 mm less on that side
  ok("set_attribute", {{"ids", {gaps[0].device}}, {"key", "note"}, {"value", ""}});
  ok("change_device", {{"id", gaps[0].device}, {"duct", "φ200"}});
  gaps = ductBraceGaps(m.document());
  ASSERT_EQ(gaps.size(), 1u);
  EXPECT_NEAR(gaps[0].gap, first - 25.0, 0.5);
}

TEST_F(DrawSmall3, WithNoDuctGivenNoGapIsTold) {
  house();
  hood(100, 1400, "");
  EXPECT_TRUE(ductBraceGaps(m.document()).empty());
}

TEST_F(DrawSmall3, TheAirPlanTellsTheDuctsHeightAndTheBraceCloseToIt) {
  house();
  const std::string id = hood(100, 1640, "φ150 亜鉛鉄板")["id"];  // into the brace
  std::string plan = words("換気・空調図");
  EXPECT_TRUE(has(plan, "ダクト芯 1FL+2,100")) << plan;
  EXPECT_TRUE(has(plan, "要確認：筋かいに当たる")) << plan;
  EXPECT_TRUE(has(plan, "法令の値ではない")) << plan;
  ok("change_device", {{"id", id}, {"position", {100, 3000, 2100}}});
  plan = words("換気・空調図");
  EXPECT_TRUE(has(plan, "ダクト芯 1FL+2,100")) << plan;
  EXPECT_FALSE(has(plan, "筋かい")) << plan;
}

// 例題H: a hood 390 mm off the wall its air goes to was on none of the four elevations of its room.
TEST_F(DrawSmall3, AHoodOffItsWallIsOnTheElevationOfThatWall) {
  house();
  hood(480, 3000, "");
  const std::string sheet = words("展開図");
  EXPECT_TRUE(has(sheet, "レンジフード H2,100") || has(sheet, "レンジフード H2100")) << sheet;
  EXPECT_TRUE(has(sheet, "壁から離れて置いた物")) << sheet;
}

// 例題E: a partition on a grid line, as thin as the lines seen beyond, read as the grid line. (The printed widths: PDF and JWW.)
TEST_F(DrawSmall3, OnTheBracingPlanAGeneralWallIsNoThinLine) {
  house();
  ok("set_wall_calculation", {{"inputs", {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
      {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 24}, {"weight_kn", 98}, {"wind_x_m2", 30}, {"wind_y_m2", 6}, {"walls_complete", true},
                   {"plan", {{"x", {0, 6000}}, {"y", {0, 4000}}}}}}},
      {"walls", {{{"id", "c"}, {"floor", "1"}, {"direction", "Y"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {0, 2000}}, {"height_mm", 2700}, {"verified", true}}}}}}});
  draw::ViewSpec spec = draw::planView(1100.0);
  spec.bracingFloor = "1";
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int general = 0, bearing = 0;
  for (const auto& i : view->items) general += i.width == draw::kGeneralWallWidth, bearing += i.width == draw::kBearingWallWidth;
  EXPECT_GE(general, 4);
  EXPECT_EQ(bearing, 1);
  EXPECT_GE(draw::kGeneralWallWidth, 2.5 * draw::penWidth(draw::Pen::Grid));
}

// 例題K M-01: words led far from their drain say whose drain it is.
TEST_F(DrawSmall3, DrainWordsFarFromTheirDrainNameTheFixture) {
  draw::View view;
  view.markTextHeight = 2.5;
  draw::View::BracingMark mark;
  mark.at = gp_Pnt2d(0, 0), mark.text = "排水→汚水ます No.5", mark.height = 2.5, mark.longer = "洗濯機パン→汚水ます No.5";
  view.bracingMarks.push_back(mark);
  view.maxU = view.maxV = 5000, view.minU = view.minV = -5000;
  view.spec.paperScale = 100;
  draw::Item away;
  away.kind = draw::Item::Kind::Line;
  away.pen = draw::Pen::Visible;
  away.points = {gp_Pnt2d(-5000, -5000), gp_Pnt2d(5000, -5000)};
  view.items.push_back(away);
  const auto said = [&] {
    const auto sheet = draw::layoutSheet(view, draw::SheetSpec{});
    EXPECT_TRUE(sheet);
    std::string out;
    if (sheet)
      for (const auto& i : sheet->items) out += i.text + "\n";
    return out;
  };
  EXPECT_TRUE(has(said(), "排水→汚水ます No.5"));  // at its drain
  // lines all round it, 1 mm apart on paper
  for (int k = -50; k <= 50; ++k) {
    draw::Item line;
    line.kind = draw::Item::Kind::Line;
    line.pen = draw::Pen::Visible;
    line.points = {gp_Pnt2d(-5000, k * 100.0), gp_Pnt2d(5000, k * 100.0)};
    view.items.push_back(line);
  }
  EXPECT_TRUE(has(said(), "洗濯機パン→汚水ます No.5")) << said();
}
