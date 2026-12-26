// Lane owner-small (docs/lanes/owner-small.md): the owner's answers of docs/406 (2026-12-02, all 案 A).
// - 3A (A6-3): a plan at a scale larger than 1:100 (1:75, 1:50, 1:20 ...) leaves out the site's outline (the building's
//   surroundings only); 1:100 and smaller draw it as before.
// - 4A (A8-8): the site plan is titled "配置図" when stages 1 (敷地) and 10 (高さ・延焼) have no row left 未入力 (入力不足
//   counted as one) or 規定外; else "配置図（検討用）". Stage 12 says which and why.
#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct OwnerSmall : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // An 8000 x 6000 storey on a site 16000 x 12000 (x -2000 .. 14000, y -2000 .. 10000).
  void house() {
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    const std::string site =
        ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  }
  // How far east the plan's lines reach at this scale (view mm; the site's east side is at 14000).
  double eastmost(double scale) const {
    auto spec = sbr::draw::planView(1200);
    spec.grid = spec.annotations = false;
    spec.paperScale = scale;
    const auto view = sbr::draw::makeView(modeler.document(), spec);
    EXPECT_TRUE(view) << view.error();
    double east = -1e18;
    if (!view) return east;
    for (const auto& item : view->items)
      if (item.kind == sbr::draw::Item::Kind::Line || item.kind == sbr::draw::Item::Kind::Polyline)
        for (const auto& p : item.points) east = std::max(east, p.X());
    return east;
  }
};

sbr::doc::PermitCheck row(const std::string& item, const std::string& state) { return {item, state, "", {}, false}; }
}  // namespace

// 3A: 1:75 and 1:50 (larger than 1:100) leave the site out; 1:100 and 1:200 draw it.
TEST_F(OwnerSmall, PlanLargerThanOneToHundredLeavesOutTheSite) {
  house();
  for (const double scale : {20.0, 50.0, 75.0}) EXPECT_LT(eastmost(scale), 9000.0) << "1:" << scale;
  for (const double scale : {100.0, 200.0}) EXPECT_NEAR(eastmost(scale), 14000.0, 1.0) << "1:" << scale;
}

// 4A: the title from the rows: only 未入力 / 入力不足 / 規定外 keep it a study; the reason names them.
TEST_F(OwnerSmall, SitePlanTitleFromTheRowsOfStagesOneAndTen) {
  using sbr::doc::sitePlanTitle;
  const auto done = sitePlanTitle({row("敷地境界", "入力済み"), row("接地外周・高さ", "参考値あり")},
                                  {row("高さ制限の条件", "入力済み"), row("延焼ライン・外壁開口部", "要確認"),
                                   row("軒裏の防火（延焼のおそれのある部分）", "参考値内"), row("確認", "未評価")});
  EXPECT_FALSE(done.study);
  EXPECT_EQ(done.title, "配置図");
  EXPECT_TRUE(done.blocking.empty());
  EXPECT_NE(done.reason.find("「配置図」です"), std::string::npos) << done.reason;

  const auto site = sitePlanTitle({row("真北", "未入力"), row("道路・接道", "入力不足")}, {});
  EXPECT_TRUE(site.study);
  EXPECT_EQ(site.title, "配置図（検討用）");
  EXPECT_EQ(site.blocking, (std::vector<std::string>{"工程 1 真北（未入力）", "工程 1 道路・接道（入力不足）"}));
  EXPECT_NE(site.reason.find("工程 1 真北（未入力）"), std::string::npos) << site.reason;

  const auto height = sitePlanTitle({}, {row("外壁の防火（延焼のおそれのある部分）", "規定外")});
  EXPECT_TRUE(height.study);
  EXPECT_EQ(height.blocking, (std::vector<std::string>{"工程 10 外壁の防火（延焼のおそれのある部分）（規定外）"}));

  std::vector<sbr::doc::PermitCheck> many;
  for (int i = 0; i < 7; ++i) many.push_back(row("行" + std::to_string(i), "未入力"));
  const auto crowded = sitePlanTitle(many, {});
  EXPECT_EQ(crowded.blocking.size(), 7u);
  EXPECT_NE(crowded.reason.find("ほか 2"), std::string::npos) << crowded.reason;
}

// 4A on a model: a site with its north and the rest not given is a study; stage 12 says so and why, the drawing set
// and the site plan export (AI) use the same title. Without a site there is no site plan and no row.
TEST_F(OwnerSmall, StageTwelveAndTheDrawingSetSayTheSitePlanTitle) {
  const auto titled = [&] {
    for (const auto& c : sbr::doc::permitOutputChecks(modeler.document()))
      if (c.item == "配置図の題名") return std::optional<sbr::doc::PermitCheck>(c);
    return std::optional<sbr::doc::PermitCheck>();
  };
  EXPECT_FALSE(titled());
  house();
  const auto t = sbr::doc::sitePlanTitle(modeler.document());
  EXPECT_TRUE(t.study);
  EXPECT_EQ(t.title, "配置図（検討用）");
  EXPECT_TRUE(std::find(t.blocking.begin(), t.blocking.end(), "工程 1 真北（未入力）") != t.blocking.end()) << t.reason;
  const auto twelve = titled();
  ASSERT_TRUE(twelve);
  EXPECT_EQ(twelve->state, "配置図（検討用）");
  EXPECT_EQ(twelve->details, t.reason);
  // The AI reads the same row from permit_checks stage 12.
  bool seen = false;
  const json twelveRows = ok("permit_checks", {{"stage", 12}});
  for (const auto& r : twelveRows.value("rows", json::array()))
    seen = seen || (r.value("item", "") == "配置図の題名" && r.value("state", "") == "配置図（検討用）");
  EXPECT_TRUE(seen) << twelveRows.dump();
  sbr::doc::DrawingSetSpec spec;
  spec.sections = false;
  const auto set = sbr::doc::drawingSet(modeler.document(), spec);
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(std::find(set->names.begin(), set->names.end(), "配置図（検討用）") != set->names.end());
}
