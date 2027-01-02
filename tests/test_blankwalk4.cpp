// Lane blankwalk4 (docs/lanes/blankwalk4.md): what a person could not clear or was not told in a site of two 用途地域 or of a 高度地区:
// the 高度地区's border line (規則第1条の3 表二), the other 用途地域's own 外壁の後退 (建築基準法 第54条第1項 「内においては」、令第135条の22), the
// 高さの限度's line on the sections (法第55条第1項). Every figure of the site is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// 8 m (x -1000 .. 7000) by 12.5 m (y -100 .. 12400), the road on the south.
struct BlankWalk4 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void outline(json items) { ok("set_project_outline", {{"items", items}}); }
  void site(const char* zone, const char* district = "none") {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("set_site_boundary", {{"points", {{-1000, -100}, {7000, -100}, {7000, 12400}, {-1000, 12400}}}, {"source", "架空"}});
    ok("set_site_road", {{"start", {-1000, -100, 0}}, {"end", {7000, -100, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 4}, {"frontage_m", 8}, {"source", "架空"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空"}});
    ok("set_site_height_conditions", {{"zone", zone}, {"district", district}, {"source", "架空"}});
    outline({{"designated_coverage", "60"}, {"designated_far", "200"}, {"main_use", "一戸建ての住宅"}, {"structure", "木造"}});
  }
  void other(const char* zone, double metres) {  // beyond a line `metres` from the road
    outline({{"zone_straddle", "two"}, {"zone2_district", zone}, {"zone2_area", std::to_string(8 * (12.5 - metres))}, {"zone2_coverage", "60"}, {"zone2_far", "200"},
             {"zone_line_from", "road"}, {"zone_line_distance", std::to_string(metres)}, {"zone_line_side", "main"}});
  }
  void wall(double y, double height = 3000) { ok("create_wall", {{"points", {{0, y}, {6000, y}}}, {"thickness", 120}, {"height", height}}); }
  PermitCheck setback() {
    for (const PermitCheck& c : permitChecks(m.document(), 10))
      if (c.item == "外壁の後退距離（法54条）") return c;
    return {};
  }
  static std::string words(const draw::View& v) {
    std::string out;
    for (const auto& n : v.calculationNotes) out += n + "\n";
    for (const auto& k : v.bracingMarks) out += k.text + "\n";
    return out;
  }
  std::string sitePlan() {
    const auto v = draw::makeView(m.document(), draw::sitePlanView());
    EXPECT_TRUE(v);
    return v ? words(*v) : std::string();
  }
  std::string sections(int* limits = nullptr) {
    std::string out;
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(set);
    if (limits) *limits = 0;
    for (std::size_t i = 0; set && i < set->names.size(); ++i) {
      if (!has(set->names[i], "断面図")) continue;
      for (const auto& item : set->sheets[i].items) {
        out += item.text;
        if (limits && item.kind == draw::Item::Kind::Line && item.pen == draw::Pen::HeightLimit) ++*limits;
      }
      for (const auto& aside : set->sheets[i].asideNotes) out += aside;  // lane plainelev1: told by check_drawing_set
    }
    return out;
  }
};
}  // namespace

// The south wall stands 1,240 from the road line and 1,000 from the sides (its ends); the north one's face 1,340 from the north line.
// In the 低層 1 m zone alone both are within; the north part under 1.5 m is short of it along all its 6 m.
TEST_F(BlankWalk4, EachZonesSetbackHoldsInItsOwnPart) {
  site("low_1");
  wall(1200);
  wall(11000);
  outline({{"wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "参考値内") << setback().details;
  other("low_2", 6);
  EXPECT_EQ(setback().state, "未入力") << setback().details;  // the other zone's own
  EXPECT_EQ(setback().details.rfind("もう一つの", 0), 0u) << setback().details;
  outline({{"zone2_wall_setback", "1.5"}});
  EXPECT_EQ(setback().state, "規定外") << setback().details;
  EXPECT_TRUE(has(setback().details, "第二種低層住居専用地域の部分")) << setback().details;
  // The south wall alone is short of 1.5 m too, but stands in the 1 m zone.
  outline({{"zone2_wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "参考値内") << setback().details;
  outline({{"wall_setback", "1.5"}, {"zone2_wall_setback", "none"}});
  EXPECT_EQ(setback().state, "規定外") << setback().details;
  const auto r = wallSetbackCheck(m.document());
  for (const auto& p : r.under) EXPECT_LT(p.nearest[0].Y(), 5900) << p.name;
  ASSERT_FALSE(r.limitPieces.empty());
  for (const auto& [points, limit] : r.limitPieces) {
    EXPECT_NEAR(limit, 1500, 1e-6);
    for (const auto& p : points) EXPECT_LT(p.Y(), 5901);
  }
  EXPECT_TRUE(has(sitePlan(), "外壁後退ライン 1.5 m")) << sitePlan();
  // No line between the zones yet: within the stricter it is within both, else it is to be looked at by part.
  outline({{"zone_line_side", ""}, {"zone2_wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "要確認") << setback().details;
  outline({{"wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "参考値内") << setback().details;
}

TEST_F(BlankWalk4, ABuildingInTheOtherPartOnlyIsNotUnderTheLowRiseZonesSetback) {
  site("low_1");
  wall(11000);
  outline({{"wall_setback", "1.5"}});
  EXPECT_EQ(setback().state, "規定外") << setback().details;
  other("neighborhood_commercial", 6);
  EXPECT_EQ(setback().state, "対象外") << setback().details;
}

// 規則第1条の3 表二 「高度地区の境界線」: the person can answer it.
TEST_F(BlankWalk4, TheHeightDistrictsBorderCanBeAnswered) {
  site("neighborhood_commercial", "yokohama_5");
  wall(1200);
  // Lane siteplan1: what is known of the border is in the 計画概要's row; the 配置図 draws the line where there is one.
  const auto border = [&] {
    std::string out;
    for (const auto& r : scheduleTable(m.document(), 10).rows)
      if (!r.empty() && r[0] == "高度地区の検討位置")
        for (const auto& c : r) out += c + "　";
    return out;
  };
  EXPECT_TRUE(has(border(), "地区の境界線は未入力")) << border();
  outline({{"height_district_line", "none"}});
  EXPECT_FALSE(has(border(), "未入力（計画概要")) << border();
  EXPECT_TRUE(has(border(), "境界線は敷地を通らない")) << border();
  // In two 用途地域 with another 高度地区 in the other part: the line given between them is this one's.
  outline({{"height_district_line", ""}});
  other("neighborhood_commercial", 6);
  outline({{"zone2_height_district", "yokohama_3"}});
  EXPECT_TRUE(has(sitePlan(), "用途地域・高度地区の境界線")) << sitePlan();
  EXPECT_TRUE(has(border(), "地区の境界線は用途地域の境界線と同じ")) << border();
  outline({{"zone2_height_district", "same"}});
  EXPECT_TRUE(has(border(), "境界線は敷地を通らない")) << border();
}

// 法第55条第1項 on the sections: drawn in the low-rise part; without the line between the zones, said.
TEST_F(BlankWalk4, TheSectionSaysTheLimitsLineIsNotDrawn) {
  site("neighborhood_commercial");
  wall(3000, 8000);
  wall(10000, 8000);
  other("low_1", 6);
  outline({{"zone2_height_limit", "10"}, {"zone_line_side", ""}});
  int drawn = 0;
  EXPECT_TRUE(has(sections(&drawn), "線は描いていない"));
  EXPECT_EQ(drawn, 0);
  outline({{"zone_line_side", "main"}});
  EXPECT_FALSE(has(sections(&drawn), "限度（法第55条）の線は描いていない"));
  EXPECT_GT(drawn, 0);
}

// The walk itself: an L of two storeys, a 下屋, a balcony. Every figure is made up for the test.
namespace {
constexpr double B = 910;
struct Walked : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string window;  // the upper storey's south wall, with its 掃き出し窓
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // 1F: 6 x 7 bays, 2F: its southern 4.
  void walls() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}}}});
    const auto rect = [](double x0, double y0, double x1, double y1) { return json{x0 * B, y0 * B, x1 * B, y1 * B}; };
    ok("layout_storey", {{"level", "1FL"}, {"rooms", {{{"name", "居間"}, {"use", "居間"}, {"rect", rect(0, 0, 6, 4)}}, {{"name", "和室"}, {"use", "寝室"}, {"rect", rect(0, 4, 6, 7)}}}}});
    ok("layout_storey", {{"level", "2FL"}, {"height", 2800}, {"rooms", {{{"name", "寝室"}, {"use", "寝室"}, {"rect", rect(0, 0, 6, 4)},
                          {"openings", {{{"side", "south"}, {"kind", "window"}, {"sill", 0}, {"height", 1800}, {"width", 1690}, {"at", 1.5 * B}}}}}}}});
    for (const Object& o : m.document().objects())
      if (const auto list = m.openings(o.id); list && !list->empty()) window = o.id;
  }
  static std::vector<gp_Pnt> outline(double x0, double y0, double x1, double y1, double z) {
    return {{x0 * B, y0 * B, z}, {x1 * B, y0 * B, z}, {x1 * B, y1 * B, z}, {x0 * B, y1 * B, z}};
  }
  ObjectId mainRoof() {
    geom::RoofSpec s;
    s.outline = outline(0, 0, 6, 4, 6250);
    s.height = 6250;
    const auto id = m.createRoof(s);
    EXPECT_TRUE(id) << id.error();
    return id ? *id : ObjectId();
  }
  geom::RoofSpec leanTo() {
    geom::RoofSpec s;
    s.kind = "shed";
    s.outline = outline(0, 4, 6, 7, 3450);
    s.height = 3450;
    s.pitch = 2.5;
    s.fallX = 0, s.fallY = 1;
    return s;
  }
  std::vector<PermitCheck> rows(int stage, const std::string& part) {
    std::vector<PermitCheck> out;
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      if (has(c.item, part)) out.push_back(c);
    return out;
  }
};
}  // namespace

// A 下屋 drawn up to the upper storey's wall line: that side is against the wall (the eave went 600 mm into the rooms of 2F),
// and the walls raised to it are its own, not "standing higher".
TEST_F(Walked, LeanToStopsAtTheUpperStoreysWall) {
  walls();
  const auto id = m.createRoofCutByUpperStorey(leanTo());
  ASSERT_TRUE(id) << id.error();
  auto spec = Modeler::roofSpecIn(m.document(), *id);
  ASSERT_TRUE(spec);
  EXPECT_EQ(spec->wallSides, std::vector<int>{0});
  EXPECT_GT(m.document().worldBounds(*m.document().find(*id)).CornerMin().Y(), 4 * B - 130);
  ASSERT_TRUE(m.fitWallsToRoof(m.wallsUnderRoof(*id), *id));
  spec = Modeler::roofSpecIn(m.document(), *id);
  geom::RoofSpec asked = *spec;
  asked.wallSides.clear();
  EXPECT_EQ(m.roofSidesAtWalls(asked), std::vector<int>{0});
  // A roof with nothing higher beside it keeps its eaves all round.
  const auto top = Modeler::roofSpecIn(m.document(), mainRoof());
  ASSERT_TRUE(top);
  EXPECT_TRUE(top->wallSides.empty());
}

// Stage 6 says which rooms have nothing over them, and goes silent when they have.
TEST_F(Walked, RoomsWithNoRoofAreTold) {
  walls();
  EXPECT_TRUE(rows(6, "屋根の無い所").empty());  // no roof at all: 「屋根 未入力」 says it
  mainRoof();
  auto open = rows(6, "屋根の無い所");
  ASSERT_EQ(open.size(), 1u);
  EXPECT_EQ(open[0].item, "屋根の無い所（1FL）");
  EXPECT_TRUE(open[0].attention);
  EXPECT_TRUE(has(open[0].details, "和室")) << open[0].details;
  EXPECT_FALSE(has(open[0].details, "居間")) << open[0].details;
  const auto parts = rooflessParts(m.document());
  ASSERT_EQ(parts.size(), 1u);
  EXPECT_NEAR(parts[0].area, 6 * B * 3 * B, 0.08 * 18 * B * B);
  ASSERT_TRUE(m.createRoofCutByUpperStorey(leanTo()));
  EXPECT_TRUE(rows(6, "屋根の無い所").empty());
  // The build-up, which only the wall quantity's window asked for.
  const auto build = rows(6, "屋根の構成");
  ASSERT_EQ(build.size(), 1u);
  EXPECT_EQ(build[0].targets.size(), 2u);
  ok("set_roof_type", {{"ids", build[0].targets}, {"type", "metal_standing_seam"}});
  EXPECT_TRUE(rows(6, "屋根の構成").empty());
}

// Stage 3 asks for a floor, and the outline is the one the walls stand round (a 吹抜け left out).
TEST_F(Walked, FloorInTheWallsOutline) {
  walls();
  ASSERT_EQ(rows(3, " の床").size(), 2u);
  const auto lower = storeyFloorOutlines(m.document(), 550);
  ASSERT_EQ(lower.size(), 1u);
  ASSERT_EQ(lower[0].size(), 4u);  // the line between the rooms is gone
  const auto slab = m.createSlab(lower[0], 550, 24);
  ASSERT_TRUE(slab) << slab.error();
  EXPECT_NEAR(geom::volume(m.document().find(*slab)->shape), 6 * B * 7 * B * 24, 1e6);
  ASSERT_EQ(rows(3, " の床").size(), 1u);
  EXPECT_EQ(rows(3, " の床")[0].item, "2FL の床");
  for (const auto& r : m.rooms())
    if (r.name == "寝室") {
      ASSERT_TRUE(m.setAnnotationText(r.id, "吹抜け"));
      break;
    }
  EXPECT_TRUE(storeyFloorOutlines(m.document(), 3450).empty());
}

// A frame made from the walls has the floors' boards: no floor is asked for then.
TEST_F(Walked, TheFramesBoardsAreAFloor) {
  walls();
  mainRoof();
  json args = {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"stock_length", 6000}}}, {"brief", true}};
  args.update(ok("generate_frame", args).value("apply", json::object()));
  ok("generate_frame", args);
  EXPECT_TRUE(rows(3, "2FL の床").empty());
}

// The balcony in front of the window one steps out of, not at the wall's middle.
TEST_F(Walked, BalconyBeforeItsWindow) {
  walls();
  ASSERT_FALSE(window.empty());
  const auto spec = m.defaultBalcony(window);
  ASSERT_TRUE(spec);
  const auto id = m.createBalcony(*spec);
  ASSERT_TRUE(id) << id.error();
  const Bnd_Box box = m.document().worldBounds(*m.document().find(*id));
  EXPECT_NEAR((box.CornerMin().X() + box.CornerMax().X()) / 2, 1.5 * B, 60.0);
  EXPECT_GE(box.CornerMin().X(), -130.0);
  // The house made wider at either end: the window stays where it is, and so does the balcony before it.
  for (const double side : {0.0, 6.0}) {
    ObjectId wall;
    for (const Object& o : m.document().objects())
      if (const auto line = Modeler::wallReferenceLine(m.document(), o);
          line && m.document().worldBounds(o).CornerMin().Z() > 3000 && std::abs(line->first.X() - side * B) < 1 && std::abs(line->second.X() - side * B) < 1) wall = o.id;
    ASSERT_FALSE(wall.empty()) << side;
    ok("move", {{"ids", {wall}}, {"vector", {side > 0 ? B : -B, 0, 0}}});
    const auto line = Modeler::wallReferenceLine(m.document(), *m.document().find(window));
    ASSERT_TRUE(line);
    EXPECT_NEAR(line->first.Distance(line->second), (side > 0 ? 8 : 7) * B, 200.0) << side;
    const Bnd_Box now = m.document().worldBounds(*m.document().find(*id));
    EXPECT_NEAR((now.CornerMin().X() + now.CornerMax().X()) / 2, 1.5 * B, 60.0) << side;
  }
}

// A stair turned round: its foot where its top was, the handrail still at the same wall.
TEST_F(Walked, StairTheOtherWay) {
  geom::StairSpec s;
  s.path = {{1000, 0, 0}, {1000, 2000, 0}, {1910, 2000, 0}, {1910, 455, 0}};
  s.base = 550, s.rise = 2900, s.width = 780;
  s.turns = {3, 1};
  s.handrail = "left";
  const auto r = geom::reversedStair(s);
  EXPECT_NEAR(r.path.front().X(), 1910, 1e-9);
  EXPECT_EQ(r.turns, (std::vector<int>{1, 3}));
  EXPECT_EQ(r.handrail, "right");
  EXPECT_TRUE(geom::makeStair(r));
  const auto twice = geom::reversedStair(r);
  EXPECT_EQ(twice.turns, s.turns);
  EXPECT_NEAR(twice.path.front().X(), 1000, 1e-9);
}
