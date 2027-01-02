// Lane permitread3 (docs/lanes/permitread3.md): what was found reading the examples' 提出用 sheets and an invented house in two
// 用途地域 (docs/lanes/permitread3/house_z.py) as a plan examiner does, each on a house of the test's own. Every figure is invented.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
bool endsWith(const std::string& text, const std::string& end) {
  return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

struct PermitRead3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void outline(const json& items) { ok("set_project_outline", {{"items", items}}); }
  // 8 m (x -1000 .. 7000) by 12.5 m (y -100 .. 12400), the road on the south, a house 7 m high on it.
  void site(const char* zone) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("set_site_boundary", {{"points", {{-1000, -100}, {7000, -100}, {7000, 12400}, {-1000, 12400}}}, {"source", "架空"}});
    ok("set_site_road", {{"start", {-1000, -100, 0}}, {"end", {7000, -100, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 6}, {"frontage_m", 8}, {"source", "架空"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空"}});
    ok("set_site_height_conditions", {{"zone", zone}, {"district", "none"}, {"source", "架空"}});
    outline({{"designated_coverage", "60"}, {"designated_far", "200"}, {"main_use", "一戸建ての住宅"}, {"structure", "木造"}});
    ok("create_wall", {{"points", {{0, 2000}, {6000, 2000}, {6000, 9000}, {0, 9000}, {0, 2000}}}, {"thickness", 120}, {"height", 7000}});
    ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}}});
  }
  // The other zone beyond a line 6 m from the road (y 5900).
  void other(const char* zone) {
    outline({{"zone_straddle", "two"}, {"zone2_district", zone}, {"zone2_area", "52"}, {"zone2_coverage", "50"}, {"zone2_far", "100"},
             {"zone2_height_district", "none"}, {"zone_line_from", "road"}, {"zone_line_distance", "6"}, {"zone_line_side", "main"}});
  }
  DrawingSet set(const std::string& purpose = "") {
    DrawingSetSpec spec;
    if (!purpose.empty()) spec.purpose = purpose;
    const auto made = drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : DrawingSet{};
  }
  // The words of the sheets whose name ends so, the notes' line breaks (and their indents) taken out.
  static std::string words(const DrawingSet& s, const std::string& name) {
    std::string out;
    for (std::size_t i = 0; i < s.names.size(); ++i)
      if (endsWith(s.names[i], name))
      {
        for (const auto& item : s.sheets[i].items) out += item.text;
        for (const auto& aside : s.sheets[i].asideNotes) out += aside;  // lane plainelev1: kept with the sheet, not printed
      }
    for (const char* space : {" ", "　", "\n"})
      for (std::size_t at = 0; (at = out.find(space, at)) != std::string::npos;) out.erase(at, std::string(space).size());
    return out;
  }
};
}  // namespace

// 規則第1条の3 表二（二十七）（二十八）の断面図「用途地域の境界線」「各部分の高さの限度」: the section had no line between the zones, and its
// note sent the reader to a step of the program.
TEST_F(PermitRead3, TheSectionShowsTheLineBetweenTheTwoZones) {
  site("residential_1");
  EXPECT_FALSE(has(words(set(), "B-B 断面図"), "用途地域の境界線"));  // in one zone: nothing
  other("low_1");
  outline({{"zone2_height_limit", "10"}});
  const DrawingSet s = set();
  const std::string across = words(s, "B-B 断面図"), along = words(s, "A-A 断面図");
  EXPECT_TRUE(has(across, "用途地域の境界線：")) << across;
  // B-B is seen from the east, so north (the low-rise part) is on the sheet's right.
  EXPECT_TRUE(has(across, "線の左は第一種住居地域、右は第一種低層住居専用地域")) << across;
  EXPECT_TRUE(has(across, "第一種低層住居専用地域の部分：高さの限度（法55条）10m、隣地斜線は無し、北側斜線は立上り5m・勾配1.25")) << across;
  EXPECT_TRUE(has(across, "第一種住居地域の部分：隣地斜線は建物の最高の高さが立上り20m以下なので掛からない、北側斜線は無し")) << across;
  EXPECT_TRUE(has(along, "この断面を横切らない")) << along;
  for (const std::string& text : {across, along}) EXPECT_FALSE(has(text, "工程")) << text;
  // Exactly one upright, 6 m from the road: 6000 to the right of the site's road side.
  for (std::size_t i = 0; i < s.names.size(); ++i)
    if (s.names[i] == "B-B 断面図")
      EXPECT_EQ(std::count_if(s.sheets[i].items.begin(), s.sheets[i].items.end(), [](const auto& item) { return item.kind == draw::Item::Kind::Text && item.text == "用途地域の境界線" && item.angle > 1; }), 1);
  other("mid_high_1");
  const std::string mid = words(set(), "B-B 断面図");
  EXPECT_TRUE(has(mid, "第一種中高層住居専用地域の部分：隣地斜線は建物の最高の高さが立上り20m以下なので掛からない、北側斜線は建物の最高の高さが立上り10m以下なので届かない")) << mid;
  // Not given where the line runs: said, not passed over.
  outline({{"zone_line_distance", ""}});
  EXPECT_TRUE(has(words(set(), "B-B 断面図"), "用途地域の境界線の位置が未入力"));
}

// 法第55条 holds in the low-rise zone's part: its 10 m from the line (y 5900) to the north boundary (y 12400), not over the whole site.
TEST_F(PermitRead3, TheAbsoluteHeightIsDrawnInTheLowRisePartOnly) {
  const auto spans = [&](const gp_Dir& toward) {
    draw::ViewSpec view = draw::sectionView(gp_Pnt(3000, 3000, 0), toward);
    appendLowRiseHeightEnvelope(m.document(), view);
    return view.heightEnvelope;
  };
  site("residential_1");
  other("low_1");
  EXPECT_TRUE(spans(gp_Dir(1, 0, 0)).empty());  // the limit not given
  outline({{"zone2_height_limit", "10"}});
  auto made = spans(gp_Dir(1, 0, 0));
  ASSERT_EQ(made.size(), 1u);
  EXPECT_NEAR(std::abs(made[0].b.X() - made[0].a.X()), 6500, 0.1);
  EXPECT_NEAR(made[0].a.Y(), 10000, 1e-6);
  EXPECT_TRUE(spans(gp_Dir(0, -1, 0)).empty());  // along y 3000: the other zone's part
  // The other way round: the low-rise part is the road's side, 6 m deep.
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空"}});
  other("residential_1");
  outline({{"height_limit", "12"}});
  made = spans(gp_Dir(1, 0, 0));
  ASSERT_EQ(made.size(), 1u);
  EXPECT_NEAR(std::abs(made[0].b.X() - made[0].a.X()), 6000, 0.1);
  EXPECT_NEAR(made[0].a.Y(), 12000, 1e-6);
  EXPECT_EQ(spans(gp_Dir(0, -1, 0)).size(), 1u);
}

// The 計画概要 said 「―」 of a site whose other part has 10 m.
TEST_F(PermitRead3, TheOutlineGivesTheHeightLimitOfBothParts) {
  site("residential_1");
  other("low_1");
  outline({{"zone2_height_limit", "10"}});
  const std::string text = words(set(), "計画概要");
  EXPECT_TRUE(has(text, "―・10m／―・要確認／")) << text;
  EXPECT_TRUE(has(text, "用途地域の行の順")) << text;
  EXPECT_FALSE(has(text, "工程10")) << text;
}

// 規則第1条の3 表一（い）配置図: the 空地・水面・耐火構造の壁 of 法第2条第6号's proviso; and 「別途照合」 named no paper.
TEST_F(PermitRead3, TheFireNotesSayWhatIsNotTakenOutAndWhereItIsCompared) {
  site("residential_1");
  ok("set_fire_spread_conditions", {{"boundaries", json::array()}, {"parallel_road_confirmed", true}, {"source", "架空の資料"}});
  const DrawingSet s = set();
  std::string plan = words(s, "配置図");
  if (plan.empty()) plan = words(s, "配置図（検討用）");
  // Lane siteplan1: the plain 配置図 has the line and its words; the proviso is on the table of the 延焼確認 (規則第1条の3第6項).
  EXPECT_TRUE(has(plan, "延焼ライン")) << plan;
  const std::string table = words(s, "開口部の延焼確認");
  EXPECT_TRUE(has(table, "防火上有効な公園・広場・川その他の空地・水面、耐火構造の壁")) << table;
  const std::string storey = words(s, "1FL 平面図");
  EXPECT_FALSE(has(storey, "防火上有効な公園")) << storey;  // the 配置図's item
  for (const std::string& text : {plan, storey}) {
    if (text == storey) EXPECT_TRUE(has(text, "「外壁・軒裏・開口部の延焼確認」の表")) << text;
    EXPECT_FALSE(has(text, "別途照合")) << text;
  }
}

// 表二（一）の各階平面図（特定木造建築物）「構造耐力上主要な部分である部材の位置及び寸法」: with a 給排水衛生・電気設備図 in the set (cut at the
// 平面図's height) the beams over the storey were on that and not on the 平面図.
TEST_F(PermitRead3, TheBeamsAreOnThePlanThoughTheSetHasServicesPlans) {
  ok("generate_frame", {{"preview", false}, {"expected_revision", m.history().revision()},
                        {"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
  outline({{"structural_method", "specification"}, {"structure", "木造"}});
  double floor = 0;
  for (const auto& l : m.document().settings().levels)
    if (endsWith(l.name, "1FL")) floor = l.elevation;
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {1365, 1365, floor}}});
  const DrawingSet s = set("submit");
  const auto beams = [&](const std::string& name) {
    int n = 0;
    for (std::size_t i = 0; i < s.names.size(); ++i)
      if (endsWith(s.names[i], name))
        n += static_cast<int>(std::count_if(s.sheets[i].items.begin(), s.sheets[i].items.end(), [](const auto& item) { return item.legend == "上部の床梁・小屋梁（破線）"; }));
    return n;
  };
  ASSERT_FALSE(words(s, "1FL 給排水衛生・電気設備図").empty());
  for (const char* storey : {"1FL", "2FL"}) {
    const std::string plan = std::string(storey) + " 平面図";
    // Lane plainplan1: the beams are not a plan's matter: on the storey's 耐力壁配置図 where the set has one (規則 第1条の3 第6項), and
    // lost nowhere: on the plan where it has none.
    std::string on = plan;
    for (const auto& n : s.names)
      if (has(n, storey) && has(n, "耐力壁配置図")) on = n;
    EXPECT_GT(beams(on), 0) << on;
    EXPECT_TRUE(has(words(s, on), "破線はこの階の上の床梁・小屋梁")) << words(s, on);
    EXPECT_TRUE(has(words(s, on), "柱の断面（mm）：")) << words(s, on);
    if (on != plan) EXPECT_EQ(beams(plan), 0) << plan;
    EXPECT_EQ(beams(std::string(storey) + " 給排水衛生・電気設備図"), 0) << storey;
  }
}

// docs/406 その 12 の 2 ③: a lone frame's name is left off; the sheets read 「GL・木造架構 1 GL」.
TEST_F(PermitRead3, ALevelOfTheModelsAtTheFramesIsOneLevel) {
  ok("generate_frame", {{"preview", false}, {"expected_revision", m.history().revision()}, {"inputs", {{"x_bays", 6}, {"y_bays", 4}}}});
  json levels = json::array();
  std::string named;
  double at = 0;
  for (const auto& l : m.levels()) {
    levels.push_back({{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});
    if (endsWith(l.name, " 1FL")) named = l.name, at = l.elevation;
  }
  ASSERT_FALSE(named.empty());
  const json before = levels;
  levels.push_back({{"name", "1FL"}, {"elevation", at}});
  ok("set_levels", {{"levels", levels}});
  EXPECT_EQ(levelLabel(m.document(), named), "1FL");
  EXPECT_EQ(frameNameOff(m.document())(named + " 展開図 1"), "1FL 展開図 1");
  // At another height it is another level: the frame's name stays, as before.
  levels = before;
  levels.push_back({{"name", "1FL"}, {"elevation", at - 300}});
  ok("set_levels", {{"levels", levels}});
  EXPECT_EQ(levelLabel(m.document(), named), named);
}
