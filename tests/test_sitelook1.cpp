// Lane siteplan1 (docs/lanes/siteplan1.md): how the sheets look by convention: the marks at the site boundary's points.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct SiteLook1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void site(const json& points) {
    json at = json::array();
    for (const auto& p : points) at.push_back({p[0], p[1], 0});
    const auto outline = ok("create_polygon", {{"points", at}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  }
  draw::View view(const std::string& which = "") {
    draw::ViewSpec spec = which == "外構図" ? doc::exteriorPlanSpec() : draw::sitePlanView();
    if (!which.empty() && which != "外構図") spec.title = which;
    spec.paperScale = 100;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    return v ? *v : draw::View{};
  }
  static bool rings(const draw::View& v, double x, double y) {
    return std::any_of(v.items.begin(), v.items.end(), [&](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Arc && std::abs(i.radius - 100) < 1e-6 && i.centre.Distance(gp_Pnt2d(x, y)) < 1e-6;
    });
  }
  static int ringCount(const draw::View& v) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Arc && std::abs(i.radius - 100) < 1e-6 && i.width == 0.18;
    }));
  }
  static bool legend(const draw::View& v, const std::string& words) {
    const auto s = draw::layoutSheet(v, {});
    return s && std::any_of(s->items.begin(), s->items.end(), [&](const draw::Item& i) { return i.text == words; });
  }
};
// The nearest any part of a line comes to a point.
double nearest(const draw::Item& i, const gp_Pnt2d& p) {
  double best = 1e300;
  for (std::size_t k = 0; k + 1 < i.points.size(); ++k) {
    const gp_Vec2d d(i.points[k], i.points[k + 1]);
    const double t = std::clamp(gp_Vec2d(i.points[k], p).Dot(d) / std::max(d.SquareMagnitude(), 1e-9), 0.0, 1.0);
    best = std::min(best, p.Distance(i.points[k].Translated(d * t)));
  }
  return best;
}
}  // namespace

// ○ at every point registered (one in a straight side too), 2 mm across on the paper; the boundary stops at its edge. The same
// on the three drawings of the site; no point's name on the 配置図.
TEST_F(SiteLook1, EveryPointOfTheBoundaryHasItsMark) {
  const json points = {{0, 0}, {5000, 0}, {12000, 0}, {12000, 10000}, {0, 9000}};
  site(points);
  for (const char* which : {"", "地盤面算出表", "外構図"}) {
    const draw::View v = view(which);
    EXPECT_EQ(ringCount(v), 5) << which;
    for (const auto& p : points) EXPECT_TRUE(rings(v, p[0], p[1])) << which << p;
    int sides = 0;
    for (const draw::Item& i : v.items)
      if (i.pen == draw::Pen::Boundary) {
        ++sides;
        EXPECT_FALSE(i.closed);
        for (const auto& p : points) EXPECT_GE(nearest(i, gp_Pnt2d(p[0], p[1])), 100 - 1e-6) << which;
      }
    EXPECT_EQ(sides, 5) << which;
    EXPECT_TRUE(legend(v, "境界の点")) << which;
    EXPECT_FALSE(legend(v, "境界標（杭）")) << which;
  }
  const draw::View plan = view();
  EXPECT_TRUE(std::none_of(plan.items.begin(), plan.items.end(), [](const draw::Item& i) { return i.text == "K1"; }));
}

// The points between a curve's ends (a corner cut round, given as short sides) have none; its ends do. A right angle's or a
// 隅切り's points are corners.
TEST_F(SiteLook1, ACurvesShortSidesHaveMarksAtItsEndsOnly) {
  json points = {{0, 0}};
  const double r = 3000, x = 12000 - r, y = r;  // (12000, 0) rounded
  for (int k = 0; k <= 6; ++k) points.push_back({x + r * std::sin(k * M_PI / 12), y - r * std::cos(k * M_PI / 12)});
  points.push_back({12000, 9000});
  points.push_back({1000, 9000});
  points.push_back({0, 8000});
  site(points);
  const draw::View v = view();
  EXPECT_EQ(ringCount(v), 6);
  EXPECT_TRUE(rings(v, x, 0));
  EXPECT_TRUE(rings(v, 12000, r));
  EXPECT_TRUE(rings(v, 1000, 9000));
  EXPECT_TRUE(rings(v, 0, 8000));
}

// The marker the person gave (set_site_markers) chooses the mark; only those drawn are in the legend.
TEST_F(SiteLook1, TheMarkerGivenChoosesTheMark) {
  site({{0, 0}, {12000, 0}, {12000, 9000}, {0, 9000}});
  ok("set_site_markers", {{"points", {{{"point", 1}, {"marker", "concrete"}}, {{"point", 2}, {"marker", "nail"}}, {{"point", 3}, {"marker", "none"}}}},
                          {"source", "架空の測量図"}});
  const draw::View v = view();
  EXPECT_FALSE(rings(v, 0, 0));  // a post: □ with a +
  EXPECT_TRUE(std::any_of(v.items.begin(), v.items.end(), [](const draw::Item& i) {
    return i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4 && i.points[0].Distance(gp_Pnt2d(-100, -100)) < 1e-6;
  }));
  const auto strokes = [&](double x, double y) {
    return std::count_if(v.items.begin(), v.items.end(), [&](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Line && i.width == 0.18 && gp_Pnt2d((i.points[0].XY() + i.points[1].XY()) / 2).Distance(gp_Pnt2d(x, y)) < 1e-6;
    });
  };
  EXPECT_EQ(strokes(0, 0), 2);
  EXPECT_TRUE(rings(v, 12000, 0));
  EXPECT_EQ(strokes(12000, 0), 2);  // a nail: ○ with a ×
  for (const double x : {12000.0, 0.0}) {
    EXPECT_TRUE(rings(v, x, 9000));
    EXPECT_EQ(strokes(x, 9000), 0);
  }
  for (const char* words : {"境界の点", "境界標（杭）", "境界標（金属標・鋲・刻印）"}) EXPECT_TRUE(legend(v, words)) << words;
}
