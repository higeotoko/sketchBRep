// Lane exterior1 (docs/lanes/exterior1.md): the works outside the building as given and the construction set's 外構図.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFence.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// A 16 m x 15 m site (its road on the south edge) with a one-storey house on it.
struct Exterior : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, std::move(args));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  void house() {
    ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
    ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
    const auto site = m.createPolygon({gp_Pnt(-3000, -6000, -500), gp_Pnt(13000, -6000, -500), gp_Pnt(13000, 9000, -500), gp_Pnt(-3000, 9000, -500)}, "敷地");
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "架空の地積測量図"}));
  }
  static json works() {
    return {{"works",
             {{{"kind", "gate"}, {"points", {{2000, -5800}, {3200, -5800}}}, {"finish", "アルミ形材"}, {"height_mm", 1200}},
              {{"kind", "gate_post"}, {"points", {{3300, -5800}, {4500, -5800}}}, {"thickness_mm", 150}, {"height_mm", 1400}},
              {{"kind", "parking"}, {"points", {{8000, -5900}, {12900, -5900}, {12900, -500}, {8000, -500}}}, {"finish", "土間コンクリート t150"},
               {"cars", 2}, {"slope", "2%"}, {"fall", {{10500, -600}, {10500, -5800}}}},
              {{"kind", "approach"}, {"points", {{2000, -5600}, {3200, -5600}, {3200, -200}, {2000, -200}}}, {"finish", "洗い出し平板"}, {"thickness_mm", 60}},
              {{"kind", "tree"}, {"points", {{-2000, -4000}, {-2000, 7000}}}, {"finish", "シマトネリコ"}, {"spread_mm", 1500}, {"height_mm", 2500}},
              {{"kind", "tree"}, {"points", {{12000, 8000}}}, {"status", "remove"}}}},
            {"heights", {{{"at", {2600, -5900}}, {"height_mm", -450}}, {{"at", {12900, 8900}}, {"height_mm", -380}, {"existing", true}}}},
            {"none", {"paving"}}};
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static const draw::Sheet* sheet(const doc::DrawingSet& s, const std::string& name) {
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (s.names[k] == name) return &s.sheets[k];
    return nullptr;
  }
  static std::string words(const draw::Sheet& sheet) {
    std::string out;
    for (const auto& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  }
};
}  // namespace

TEST_F(Exterior, InputIsChecked) {
  const auto bad = [](const json& j) { return !doc::normalizeExteriorWorks(j.dump()); };
  const auto one = [&](json w) { return bad({{"works", json::array({std::move(w)})}}); };
  EXPECT_EQ(*doc::normalizeExteriorWorks("{}"), "{}");
  EXPECT_TRUE(bad(json::array()));
  EXPECT_TRUE(bad({{"fences", json::array()}}));  // the 塀 have their own command
  EXPECT_TRUE(one({{"kind", "garage"}, {"points", {{0, 0}, {1000, 0}, {1000, 1000}}}}));  // (a carport: lane exterior3)
  EXPECT_TRUE(one({{"kind", "gate"}, {"points", {{0, 0}, {1000, 0}, {2000, 0}}}}));
  EXPECT_TRUE(one({{"kind", "paving"}, {"points", {{0, 0}, {1000, 0}}}}));
  EXPECT_TRUE(one({{"kind", "paving"}, {"points", {{0, 0}, {1000, 1000}, {1000, 0}, {0, 1000}}}}));  // crosses itself
  EXPECT_TRUE(one({{"kind", "tree"}, {"points", json::array()}}));
  EXPECT_TRUE(one({{"kind", "tree"}, {"points", {{0, 0}}}, {"cars", 1}}));
  EXPECT_TRUE(one({{"kind", "gate"}, {"points", {{0, 0}, {1000, 0}}}, {"slope", "2%"}}));
  EXPECT_TRUE(one({{"kind", "parking"}, {"points", {{0, 0}, {5000, 0}, {5000, 5000}}}, {"cars", 1.5}}));
  EXPECT_TRUE(one({{"kind", "tree"}, {"points", {{0, 0}}}, {"finish", 3}}));  // a number, not words: told, not thrown
  EXPECT_TRUE(one({{"kind", 5}, {"points", {{0, 0}}}}));
  EXPECT_TRUE(bad({{"works", {{{"kind", "tree"}, {"points", {{0, 0}}}}}}, {"none", {"tree"}}}));
  // an outline that comes back to its first point is the same outline
  const auto closed = doc::normalizeExteriorWorks(R"({"works":[{"kind":"paving","points":[[0,0],[3000,0],[3000,2000],[0,2000],[0,0]]}]})");
  ASSERT_TRUE(closed);
  const auto kept = doc::exteriorWorksFromJson(*closed);
  EXPECT_EQ(kept.works.front().points.size(), 4u);
  EXPECT_EQ(doc::exteriorSizeText(kept.works.front()), "6.00 m²（3,000×2,000）");
  EXPECT_EQ(*doc::normalizeExteriorWorks(*closed), *closed);
}

TEST_F(Exterior, KeptReadBackUndoneAndSaved) {
  house();
  EXPECT_EQ(m.document().settings().exteriorWorks, "{}");
  ok("set_exterior_works", works());
  const std::string kept = m.document().settings().exteriorWorks;
  EXPECT_EQ(ok("site_info").at("exterior"), json::parse(kept));
  EXPECT_FALSE(call("set_exterior_works", {{"works", {{{"kind", "gate"}, {"points", {{0, 0}}}}}}}).value("ok", true));
  EXPECT_EQ(m.document().settings().exteriorWorks, kept);
  const std::string path = testing::TempDir() + "exterior.sbr";
  ASSERT_TRUE(m.save(path));
  doc::Modeler again;
  ASSERT_TRUE(again.load(path));
  EXPECT_EQ(again.document().settings().exteriorWorks, kept);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().exteriorWorks, "{}");
  ASSERT_TRUE(m.redo());
  EXPECT_EQ(m.document().settings().exteriorWorks, kept);
}

TEST_F(Exterior, TheConstructionSetHasThePlanTheOthersNot) {
  house();
  EXPECT_FALSE(doc::hasExteriorPlan(m.document()));
  EXPECT_EQ(sheet(set("construction"), "外構図"), nullptr);  // nothing outside given: no drawing of nothing
  const auto before = set("submit");
  ok("set_exterior_works", works());
  const auto s = set("construction");
  const draw::Sheet* plan = sheet(s, "外構図");
  ASSERT_NE(plan, nullptr);
  const std::string w = words(*plan);
  for (const char* part : {"門1 門扉 幅 1,200", "門2 門柱", "駐1 駐車スペース（2 台）", "ア1 アプローチ", "樹1 樹木", "樹2 樹木（撤去）", "-0.450", "(-0.380)", "2%",
                           "なし：舗装", "未入力：植栽帯・塀", "外構：新設", "外構：撤去"})
    EXPECT_TRUE(has(w, part)) << part << "\n" << w;
  for (const char* part : {"延焼", "検討用", "令132条"}) EXPECT_FALSE(has(w, part)) << part;
  // the table, on it or on its own sheet
  std::string all;
  for (const auto& q : s.sheets) all += words(q);
  for (const char* part : {"外構表", "シマトネリコ", "t 未入力", "26.46 m²（4,900×5,400）"}) EXPECT_TRUE(has(all, part)) << part;
  // after the 配置図, before the floor plans
  const auto at = [&](const std::string& name) {
    return std::find_if(s.names.begin(), s.names.end(), [&](const std::string& n) { return has(n, name); }) - s.names.begin();
  };
  EXPECT_LT(at("配置図"), at("外構図"));
  EXPECT_LT(at("外構図"), at("平面図"));
  // the application's sheets are as they were, but the site plan (and the 建築計画概要書's): lane housefix2, the works to be
  // done stand on it, not the ones taken away, nor the 外構図's own marks
  const auto after = set("submit");
  ASSERT_EQ(after.names, before.names);
  for (std::size_t k = 0; k < after.sheets.size(); ++k) {
    const std::string now = words(after.sheets[k]);
    if (!has(after.names[k], "配置図") && !has(after.names[k], "建築計画概要書（第三面）")) {
      EXPECT_EQ(now, words(before.sheets[k])) << after.names[k];
      continue;
    }
    for (const char* part : {"駐車スペース（2 台）", "アプローチ", "樹木（"}) EXPECT_TRUE(has(now, part)) << part << "\n" << now;
    for (const char* part : {"撤去", "舗装", "-0.450", "2%"}) EXPECT_FALSE(has(now, part)) << part << "\n" << now;
  }
  for (const char* purpose : {"all", "submit", "keep"})
    for (const auto& n : set(purpose).names) EXPECT_FALSE(has(n, "外構")) << purpose;
}

TEST_F(Exterior, WhatTheSiteHasIsDrawnFromWhereItIsKept) {
  house();
  ok("set_site_fences", {{"fences", {{{"points", {{-3000, 9000}, {13000, 9000}}}, {"structure", "fence"}, {"status", "new"}, {"fence_height_mm", 1200}}}}});
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-1500, 3000}}, {"name", "No.1"}}}}, {"no_retaining_wall", true}, {"source", "架空の台帳"}});
  ASSERT_TRUE(doc::hasExteriorPlan(m.document()));
  const draw::Table t = doc::exteriorTable(m.document());
  std::string rows;
  for (const auto& r : t.rows)
    for (const auto& c : r) rows += c + "|";
  EXPECT_TRUE(has(rows, "塀（新設）|") && has(rows, "長さ 16,000") && has(rows, "汚水ます")) << rows;
  EXPECT_TRUE(std::any_of(t.notes.begin(), t.notes.end(), [](const auto& n) { return has(n, "未入力") && has(n, "門扉"); }));
  const auto view = draw::makeView(m.document(), doc::exteriorPlanSpec());
  ASSERT_TRUE(view);
  EXPECT_TRUE(std::any_of(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& k) { return has(k.text, "塀（"); }));
  EXPECT_TRUE(std::any_of(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& k) { return has(k.text, "汚 No.1"); }));
}

TEST_F(Exterior, PatternsKeepOffTheHouseAndTheSurfacesLaidOnThem) {
  house();
  ok("set_exterior_works", {{"works", {{{"kind", "paving"}, {"points", {{-3000, -6000}, {13000, -6000}, {13000, 9000}, {-3000, 9000}}}},
                                       {{"kind", "approach"}, {"points", {{2000, -5600}, {3200, -5600}, {3200, -200}, {2000, -200}}}}}}});
  const auto view = draw::makeView(m.document(), doc::exteriorPlanSpec());
  ASSERT_TRUE(view);
  int lines = 0;
  for (const auto& i : view->items) {
    if (i.legend != std::string(draw::kFloorPatternLegend) + "舗装") continue;
    ++lines;
    const double x = (i.points[0].X() + i.points[1].X()) / 2, y = (i.points[0].Y() + i.points[1].Y()) / 2;
    EXPECT_FALSE(x > 1 && x < 7279 && y > 1 && y < 5459) << x << "," << y;
    EXPECT_FALSE(x > 2001 && x < 3199 && y > -5599 && y < -201) << x << "," << y;
  }
  EXPECT_GT(lines, 20);
}

// Lane drawreview5: a 室外機 stands along its wall outside it, as on the 電灯・コンセント図 (it was a quarter turn round by a wall
// running across the sheet, and went through it).
TEST_F(Exterior, OutdoorUnitsStandAlongTheirWalls) {
  house();
  ok("place_device", {{"kind", "ac_outdoor"}, {"position", {3000, -600, 0}}});
  ok("place_device", {{"kind", "ac_outdoor"}, {"position", {-600, 3000, 0}}});
  const auto view = draw::makeView(m.document(), doc::exteriorPlanSpec());
  ASSERT_TRUE(view);
  int across = 0, up = 0;
  for (const auto& k : view->bracingMarks) {
    if (k.text != "エアコン室外機" || !k.target) continue;
    for (const auto& i : view->items) {
      if (i.kind != draw::Item::Kind::Polyline || !i.closed || i.points.size() != 4) continue;
      const gp_Pnt2d middle((i.points[0].XY() + i.points[2].XY()) / 2);
      if (middle.Distance(*k.target) > 1.0) continue;
      const double w = std::abs(i.points[0].X() - i.points[2].X()), h = std::abs(i.points[0].Y() - i.points[2].Y());
      if (middle.Y() < 0) {
        ++across;
        EXPECT_GT(w, h) << "along the south wall";
        EXPECT_LT(middle.Y() + h / 2, 0) << "outside it";
      } else {
        ++up;
        EXPECT_GT(h, w) << "along the west wall";
        EXPECT_LT(middle.X() + w / 2, 0) << "outside it";
      }
    }
  }
  EXPECT_EQ(across, 1);
  EXPECT_EQ(up, 1);
}
