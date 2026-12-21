// Lane look2 (docs/lanes/look2.md): the sheets read as drafted ones, step 2 (SumiCAD との比べ §3-7): an elevation writes its
// heights in one column on the right (▽ GL・1FL・2FL・軒高・最高高さ with the value), the ±0 said once at its head.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Look2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // Two storeys, 7,280 x 5,460, a gable roof; GL at the model's 0.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 5460}, {7280, 5460}, {7280, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"thickness", 120}, {"base", 500}, {"height", 2900}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 5460}, {7280, 5460}, {7280, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"thickness", 120}, {"base", 3400}, {"height", 2700}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}})}, {"kind", "gable"}, {"height", 6100},
                       {"pitch", 4}, {"eave", 600}});
  }
};
}  // namespace

TEST_F(Look2, ElevationHeightsStandInOneColumnOnTheRight) {
  house();
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set.ok()) << (set.ok() ? "" : set.error());
  int elevations = 0;
  for (std::size_t k = 0; k < set->sheets.size(); ++k) {
    if (set->names[k].find("立面図") == std::string::npos || set->names[k].find("南") == std::string::npos) continue;
    ++elevations;
    const auto& items = set->sheets[k].items;
    // The level names (the level's pen, not the values) and the column's head.
    std::vector<std::pair<std::string, double>> names;  // name, x
    double drawingRight = -1e300, headX = 1e300;
    bool head = false;
    for (const draw::Item& i : items) {
      if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Level && !i.points.empty()) {
        const std::string& t = i.text;
        if (t == "GL" || t == "1FL" || t == "2FL" || t == "軒高" || t == "最高高さ") names.push_back({t, i.points.front().X()});
      }
      if (i.kind == draw::Item::Kind::Text && i.text.rfind("±0：", 0) == 0) head = true, headX = i.points.front().X();
      if (i.kind != draw::Item::Kind::Text && (i.pen == draw::Pen::Visible || i.pen == draw::Pen::Cut))
        for (const auto& p : i.points) drawingRight = std::max(drawingRight, p.X());
    }
    std::string all;
    for (const auto& [n, x] : names) all += n + " ";
    for (const char* want : {"GL", "1FL", "2FL", "軒高", "最高高さ"})
      EXPECT_TRUE(std::any_of(names.begin(), names.end(), [&](const auto& n) { return n.first == want; })) << want << " missing: " << all;
    ASSERT_FALSE(names.empty());
    // One column: every name starts at the same x, right of the drawing.
    for (const auto& [n, x] : names) EXPECT_NEAR(x, names.front().second, 0.01) << n;
    if (drawingRight > -1e299) EXPECT_GT(names.front().second, drawingRight) << "right of the drawing";
    // The ±0 said once, over the column.
    EXPECT_TRUE(head) << "no 「±0：」 at the column's head";
    EXPECT_LT(headX, names.front().second);
  }
  EXPECT_GE(elevations, 1);
}
