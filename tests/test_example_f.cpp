// docs/369 (A9-1): the general fixes example F (a corner site, a frame's own levels, the site plan's drainage) found.
#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include <Bnd_Box.hxx>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;

namespace {
// A 18 m x 14 m site from (-3000, -3500): roads on the south (6 m) and the east (4.5 m) edges.
struct CornerSite {
  doc::Modeler m;
  doc::ObjectId outline;
  std::array<gp_Pnt, 2> south{gp_Pnt(-3000, -3500, 0), gp_Pnt(15000, -3500, 0)};
  std::array<gp_Pnt, 2> east{gp_Pnt(15000, -3500, 0), gp_Pnt(15000, 10500, 0)};
  CornerSite() {
    const auto made = m.createPolygon({gp_Pnt(-3000, -3500, 0), gp_Pnt(15000, -3500, 0), gp_Pnt(15000, 10500, 0),
                                       gp_Pnt(-3000, 10500, 0)},
                                      "敷地");
    EXPECT_TRUE(made);
    outline = *made;
    EXPECT_TRUE(m.setSiteBoundary(doc::SiteBoundary{outline, "架空の地積測量図"}));
  }
  static doc::SiteRoad road(const std::string& kind, double width, double frontage) {
    doc::SiteRoad r;
    r.kind = kind;
    r.source = "架空の道路台帳";
    r.widthMm = width;
    r.frontageMm = frontage;
    r.surfaceZ = 0.0;  // lane auditfix1: the height is a statement of the site plan too
    return r;
  }
  void twoRoads() {
    ASSERT_TRUE(m.setSiteRoad(south, road("法42条1項1号道路", 6000, 18000)));
    ASSERT_TRUE(m.setSiteRoad(east, road("法42条1項1号道路（東）", 4500, 14000), true));
  }
};

bool hasText(const draw::View& view, const std::string& text) {
  return std::any_of(view.dimensions.begin(), view.dimensions.end(), [&](const auto& d) { return d.text == text; }) ||
         std::any_of(view.items.begin(), view.items.end(), [&](const auto& i) { return i.text.find(text) != std::string::npos; }) ||
         std::any_of(view.bracingMarks.begin(), view.bracingMarks.end(),
                     [&](const auto& m) { return m.text.find(text) != std::string::npos; });
}

const doc::PermitCheck* row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
  const auto it = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.item == item; });
  return it == rows.end() ? nullptr : &*it;
}
}  // namespace

TEST(ExampleF, CornerSiteKeepsEveryRoadAndSavesThem) {
  CornerSite s;
  s.twoRoads();
  const auto& site = *s.m.document().settings().siteBoundary;
  ASSERT_TRUE(site.road);
  EXPECT_EQ(site.road->widthMm, 6000);
  ASSERT_EQ(site.otherRoads.size(), 1u);
  EXPECT_EQ(site.otherRoads.front().widthMm, 4500);
  const auto geometry = s.m.document().siteBoundaryGeometry(s.outline);
  ASSERT_TRUE(geometry);
  const auto roads = s.m.document().siteRoadEdges(*geometry);
  ASSERT_EQ(roads.size(), 2u);
  EXPECT_TRUE(roads[0].first);
  EXPECT_FALSE(roads[1].first);
  EXPECT_TRUE(s.m.document().siteRoadsOnOutline(*geometry));

  // The same edge again replaces that road (no third road); the first stays.
  ASSERT_TRUE(s.m.setSiteRoad(s.east, CornerSite::road("法42条1項1号道路（東）", 5000, 14000), true));
  ASSERT_EQ(s.m.document().settings().siteBoundary->otherRoads.size(), 1u);
  EXPECT_EQ(s.m.document().settings().siteBoundary->otherRoads.front().widthMm, 5000);
  EXPECT_EQ(s.m.document().settings().siteBoundary->road->widthMm, 6000);
  ASSERT_TRUE(s.m.undo());

  const std::string path = ::testing::TempDir() + "corner-site.sbr";
  ASSERT_TRUE(s.m.save(path));
  doc::Modeler loaded;
  ASSERT_TRUE(loaded.load(path));
  EXPECT_EQ(loaded.document().settings().siteBoundary, s.m.document().settings().siteBoundary);

  // Taking the first road away makes the other one the first; undo brings both back.
  ASSERT_TRUE(loaded.clearSiteRoadAt(s.south));
  ASSERT_TRUE(loaded.document().settings().siteBoundary->road);
  EXPECT_EQ(loaded.document().settings().siteBoundary->road->widthMm, 4500);
  EXPECT_TRUE(loaded.document().settings().siteBoundary->otherRoads.empty());
  EXPECT_FALSE(loaded.clearSiteRoadAt(s.south));  // no road there now
  ASSERT_TRUE(loaded.undo());
  EXPECT_EQ(loaded.document().settings().siteBoundary->otherRoads.size(), 1u);
}

TEST(ExampleF, CornerSiteRoadsOnTheSitePlanAndInTheChecks) {
  CornerSite s;
  s.twoRoads();
  const auto plan = draw::makeView(s.m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  EXPECT_TRUE(hasText(*plan, "6,000"));
  EXPECT_TRUE(hasText(*plan, "4,500"));
  const auto notes = [&](const std::string& text) {
    return std::any_of(plan->calculationNotes.begin(), plan->calculationNotes.end(),
                       [&](const auto& n) { return n.find(text) != std::string::npos; });
  };
  EXPECT_TRUE(notes("道路 1"));
  EXPECT_TRUE(notes("道路 2"));

  const auto site = doc::permitChecks(s.m.document(), 1);
  const auto* roadRow = row(site, "道路・接道");
  ASSERT_TRUE(roadRow);
  EXPECT_EQ(roadRow->state, "入力済み");
  EXPECT_NE(roadRow->details.find("4.500"), std::string::npos) << roadRow->details;
  const auto elevation = doc::permitChecks(s.m.document(), 10);
  // docs/lanes/height2.md: the zones of 令132条 once the height study has its road slant (none here: 未入力).
  const auto* slant = row(elevation, "2以上の前面道路の道路斜線（令132条）");
  ASSERT_TRUE(slant);
  EXPECT_EQ(slant->state, "未入力");
  EXPECT_TRUE(slant->attention);

  // The fire spread lines: a road centre line for each road.
  doc::FireSpreadConditions fire;
  fire.neighbors = {2, 3};
  fire.parallelRoad = true;
  fire.source = "架空";
  ASSERT_TRUE(s.m.setFireSpreadConditions(fire));
  const auto study = doc::fireSpreadStudy(s.m.document(), false, false);
  EXPECT_FALSE(study.changed) << study.issue;
  EXPECT_EQ(std::count_if(study.bases.begin(), study.bases.end(), [](const auto& b) { return b.road; }), 2);
  // A road edge is never a neighbour boundary.
  fire.neighbors = {1};
  EXPECT_FALSE(s.m.setFireSpreadConditions(fire));
}

TEST(ExampleF, FrameLevelsAreTheGroundAndTheFloors) {
  doc::Modeler m;
  ASSERT_TRUE(m.setLevels({{"", "木造架構 1 GL", 0}, {"", "木造架構 1 1FL", 600}, {"", "木造架構 1 2FL", 3500}}));
  const auto floor = doc::permitFloorHeightCheck(m.document());
  EXPECT_NE(floor.state, "未入力") << floor.details;
  EXPECT_NE(floor.details.find("600 mm"), std::string::npos) << floor.details;
  const auto elevation = doc::permitChecks(m.document(), 10);
  const auto* gl = row(elevation, "地盤（GL）");
  ASSERT_TRUE(gl);
  EXPECT_EQ(gl->state, "入力済み");
}

TEST(ExampleF, SiteDrainageIsCheckedKeptAndDrawn) {
  CornerSite s;
  s.twoRoads();
  // Checked: kinds, lines of two points, a source with anything given.
  EXPECT_FALSE(doc::normalizeSiteDrainage(R"({"points": [{"kind": "pond", "at": [0, 0]}], "source": "x"})"));
  EXPECT_FALSE(doc::normalizeSiteDrainage(R"({"routes": [{"kind": "sewage", "points": [[0, 0]]}], "source": "x"})"));
  EXPECT_FALSE(doc::normalizeSiteDrainage(R"({"points": [{"kind": "sewage_basin", "at": [0, 0]}]})"));
  EXPECT_EQ(*doc::normalizeSiteDrainage("{}"), "{}");

  const auto before = doc::permitChecks(s.m.document(), 1);
  ASSERT_TRUE(row(before, "配置図の排水・擁壁"));
  EXPECT_EQ(row(before, "配置図の排水・擁壁")->state, "未入力");

  api::CommandApi api(s.m);
  const auto part = nlohmann::json::parse(api.execute(R"({"command": "set_site_drainage", "args": {
    "points": [{"kind": "sewage_basin", "at": [11500, 6000], "name": "No.1"},
               {"kind": "public_basin", "at": [11500, -3000]}],
    "routes": [{"kind": "sewage", "points": [[11500, 6000], [11500, -3000]], "pipe": "VUφ100", "slope": "1/100"}],
    "source": "架空の下水道台帳"}})"));
  ASSERT_TRUE(part.value("ok", false)) << part.dump();
  const auto partial = doc::permitChecks(s.m.document(), 1);
  EXPECT_EQ(row(partial, "配置図の排水・擁壁")->state, "入力不足");  // the retaining wall (or "none") is missing
  EXPECT_NE(row(partial, "配置図の排水・擁壁")->details.find("擁壁"), std::string::npos);

  const auto whole = nlohmann::json::parse(api.execute(R"({"command": "set_site_drainage", "args": {
    "points": [{"kind": "sewage_basin", "at": [11500, 6000], "name": "No.1"},
               {"kind": "public_basin", "at": [11500, -3000]}],
    "routes": [{"kind": "sewage", "points": [[11500, 6000], [11500, -3000]], "pipe": "VUφ100", "slope": "1/100"}],
    "sewers": [{"points": [[-3000, -6500], [15000, -6500]], "label": "公共下水道（分流式・汚水）φ200"}],
    "retaining_walls": [{"points": [[-3000, 10500], [-3000, -3500]], "height_mm": 1200, "structure": "RC造", "existing": true}],
    "source": "架空の下水道台帳"}})"));
  ASSERT_TRUE(whole.value("ok", false)) << whole.dump();
  const auto done = doc::permitChecks(s.m.document(), 1);
  EXPECT_EQ(row(done, "配置図の排水・擁壁")->state, "入力済み") << row(done, "配置図の排水・擁壁")->details;

  const auto plan = draw::makeView(s.m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  EXPECT_TRUE(hasText(*plan, "汚水管 VUφ100 i=1/100"));
  EXPECT_TRUE(hasText(*plan, "公共下水道（分流式・汚水）φ200"));
  EXPECT_TRUE(hasText(*plan, "擁壁（既存・RC造・H=1,200）"));
  EXPECT_TRUE(hasText(*plan, "公共ます"));
  EXPECT_TRUE(std::any_of(plan->calculationNotes.begin(), plan->calculationNotes.end(),
                          [](const auto& n) { return n.find("架空の下水道台帳") != std::string::npos; }));

  const std::string path = ::testing::TempDir() + "site-drainage.sbr";
  ASSERT_TRUE(s.m.save(path));
  doc::Modeler loaded;
  ASSERT_TRUE(loaded.load(path));
  EXPECT_EQ(loaded.document().settings().siteDrainage, s.m.document().settings().siteDrainage);
  ASSERT_TRUE(s.m.undo());
  EXPECT_EQ(row(doc::permitChecks(s.m.document(), 1), "配置図の排水・擁壁")->state, "入力不足");
  ASSERT_TRUE(s.m.setSiteDrainage("{}"));
  EXPECT_EQ(s.m.document().settings().siteDrainage, "{}");
}

// docs/370 (A1-10): an interior grid line with a brace along it has its own 軸組図 in the drawing set; one without
// braces has none (example F's X5, X9 and Y5).
TEST(ExampleF, InteriorLineWithBracesHasItsFrameElevation) {
  doc::Modeler m;
  ASSERT_TRUE(m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2}})"));
  const auto elevations = [&] {
    std::vector<std::string> out;
    const auto set = doc::drawingSet(m.document(), {});
    EXPECT_TRUE(set) << set.error();
    if (set)
      for (const auto& name : set->names)
        if (name.find("通り軸組図") != std::string::npos) out.push_back(name);
    return out;
  };
  ASSERT_EQ(elevations().size(), 4u);
  const doc::Object* gridObject = nullptr;
  for (const doc::Object& o : m.document().objects()) {
    const auto* node = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (node && node->grid && node->grid->x.size() == 3) gridObject = &o;
  }
  ASSERT_TRUE(gridObject);
  const auto middle = std::get<doc::GroupNode>(gridObject->recipe.base).grid->x[1];
  const gp_Pnt at = gp_Pnt(middle.offset, 0, 0).Transformed(m.document().worldTransform(*gridObject));
  api::CommandApi api(m);
  const auto box = nlohmann::json::parse(api.execute(
      nlohmann::json{{"command", "create_box"},
                     {"args", {{"origin", {at.X() - 22.5, at.Y() + 100, 600}}, {"width", 45}, {"depth", 1700}, {"height", 2500}}}}
          .dump()));
  ASSERT_TRUE(box.value("ok", false)) << box.dump();
  const std::string id = box["result"].value("id", std::string());
  const auto set = nlohmann::json::parse(api.execute(
      nlohmann::json{{"command", "set_attribute"}, {"args", {{"ids", {id}}, {"key", "kind"}, {"value", "brace"}}}}.dump()));
  ASSERT_TRUE(set.value("ok", false)) << set.dump();
  const auto with = elevations();
  EXPECT_EQ(with.size(), 5u);
  EXPECT_NE(std::find(with.begin(), with.end(), middle.name + "通り軸組図"), with.end()) << middle.name;
}

// docs/370 (A1-14): two interior sills that cross: the one along X runs through and the one along Y butts against
// it, so no two sills overlap (they used to pass through each other, and the post on the crossing stood on both).
TEST(ExampleF, CrossingInteriorSillsDoNotOverlap) {
  doc::Modeler m;
  ASSERT_TRUE(m.generateFrame(
      R"({"inputs":{"x_bays":4,"y_bays":4,"interior_sills":[{"from":[0,2],"to":[4,2]},{"from":[2,0],"to":[2,4]}]}})"));
  std::vector<Bnd_Box> sills;
  for (const doc::Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind != o.attributes.end() && kind->second == "sill" && !o.shape.IsNull()) sills.push_back(m.document().worldBounds(o));
  }
  ASSERT_GE(sills.size(), 6u);
  int overlapping = 0;
  for (std::size_t i = 0; i < sills.size(); ++i)
    for (std::size_t j = i + 1; j < sills.size(); ++j) {
      double a[6], b[6];
      sills[i].Get(a[0], a[1], a[2], a[3], a[4], a[5]);
      sills[j].Get(b[0], b[1], b[2], b[3], b[4], b[5]);
      bool inside = true;
      for (int k = 0; k < 3; ++k) inside = inside && std::min(a[k + 3], b[k + 3]) - std::max(a[k], b[k]) > 1.0;
      overlapping += inside;
    }
  EXPECT_EQ(overlapping, 0);
}
