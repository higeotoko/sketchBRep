// Lane hlast (例題H の 3 回目の比べ, docs/lanes/hlast.md): the rest of the third comparison, from their causes. Not example H: a
// two-storey box 7,280 × 5,460 with a one-storey lean-to on its east (x 7280..9100, y 0..2730) under a shed roof, its upper
// floor open over a hall (two slabs with a well between), on a site whose south side is not square to the others (the
// east side 1,000 shorter than the west).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionRooms.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct HLast : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string living, hall;
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"thickness", 105}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{7280, 0}, {9100, 0}, {9100, 2730}, {7280, 2730}}}, {"thickness", 120}, {"base", 0}, {"height", 2400}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
    living = ok("create_room", {{"at", {1820, 2730}}, {"base", 0}, {"name", "居間"}})["id"];
    hall = ok("create_room", {{"at", {5460, 2730}}, {"base", 0}, {"name", "ホール"}})["id"];
    const std::string store = ok("create_room", {{"at", {8190, 1365}}, {"base", 0}, {"name", "物置"}})["id"];
    const std::string bed = ok("create_room", {{"at", {3640, 2730}}, {"base", 2900}, {"name", "寝室"}})["id"];
    for (const std::string& id : {living, hall, store, bed})
      ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}, {"floor", "フローリング"}, {"wall", "クロス"}, {"ceiling", "クロス"}});
    // The upper floor: two slabs with the well (x 4000..5820) between them, over the hall.
    ok("create_slab", {{"outline", {{0, 0}, {4000, 0}, {4000, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
    ok("create_slab", {{"outline", {{5820, 0}, {7280, 0}, {7280, 5460}, {5820, 5460}}}, {"top", 2900}, {"thickness", 24}});
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "hip"}, {"height", 5600}, {"pitch", 4}, {"eave", 600}});
    // The lean-to: a shed falling to the east from the wall of the storey above, eaves 750.
    ok("create_roof", {{"outline", {{7280, 0}, {9100, 0}, {9100, 2730}, {7280, 2730}}}, {"kind", "shed"}, {"height", 2400}, {"pitch", 4},
                       {"eave", 750}, {"fall", {1, 0}}, {"wall_sides", {3}}});
  }
  void site() {
    // The south side runs from (-1500, -2000) to (10600, -1000): the west side is 1,000 longer than the east.
    const std::string outline =
        ok("create_polygon", {{"points", {{-1500, -2000, 0}, {10600, -1000, 0}, {10600, 8000, 0}, {-1500, 8000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "確認用"}});
    ok("set_site_road", {{"start", {-1500, 8000, 0}}, {"end", {10600, 8000, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 5.0}, {"source", "確認用"}});
  }
  const draw::Sheet* sheet(const DrawingSet& set, const std::string& part) {
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (set.names[i].find(part) != std::string::npos) return &set.sheets[i];
    ADD_FAILURE() << "no sheet " << part;
    return nullptr;
  }
};

std::vector<const draw::Item*> textsWith(const draw::Sheet& s, const std::string& part) {
  std::vector<const draw::Item*> out;
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos) out.push_back(&i);
  return out;
}

double grouped(const std::string& text) {
  std::string digits;
  for (const char c : text)
    if (std::isdigit(static_cast<unsigned char>(c))) digits += c;
  return digits.empty() ? -1 : std::stod(digits);
}

}  // namespace

// 申4: the ceiling is drawn only under the floor of the storey above: over the hall's well (x 4000..5820) there is none; the
// living room has its ceiling all across, and the lean-to's store (outside the storey above, under its own roof) too.
TEST_F(HLast, NoCeilingLineOverTheWell) {
  house();
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(0, 1365, 0), gp_Dir(0, -1, 0));
  spec.heightDims = true;
  spec.paperScale = 100;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  std::vector<draw::View::BracingMark> marks;
  std::vector<draw::Item> out;
  addSectionRooms(m.document(), spec, toLocal, {}, {}, 2.0, marks, out);
  std::vector<std::pair<double, double>> runs;  // the ceilings' lines at 2,400 (|u|, the plan's x)
  for (const draw::Item& i : out)
    if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Visible && std::abs(i.points[0].Y() - 2400) < 1.0 &&
        std::abs(i.points[1].Y() - 2400) < 1.0) {
      const double a = std::abs(i.points[0].X()), b = std::abs(i.points[1].X());
      runs.push_back({std::min(a, b), std::max(a, b)});
    }
  ASSERT_FALSE(runs.empty());
  const auto covered = [&](double x) {
    return std::any_of(runs.begin(), runs.end(), [&](const auto& r) { return x > r.first && x < r.second; });
  };
  EXPECT_TRUE(covered(1820)) << "the living room's ceiling";
  EXPECT_FALSE(covered(4910)) << "no ceiling over the well";
  EXPECT_TRUE(covered(6500)) << "the hall's ceiling under the floor past the well";
  EXPECT_TRUE(covered(8190)) << "the lean-to's store: under its own roof, outside the storey above";
}

// 申3: the lean-to's overhang seen past the building's end is written at its eave (the top of its edge), over the roof's top
// at the wall's line, not at the lean-to's highest point (the storey above's wall, in the air).
TEST_F(HLast, OverhangIsWrittenAtTheEave) {
  house();
  draw::ViewSpec spec = draw::elevationView(m.document(), 0);
  spec.heightDims = true;
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  bool found = false;
  for (const draw::DimensionMark& d : view->dimensions) {
    if (d.text != "750") continue;
    found = true;
    const double v = d.a.Y() + d.offset.Y();
    // The lean-to's eave is under 2,400 (its outline's height falls by 4/10 over the 750); 5 mm on paper and the rise over the
    // overhang above it: well under its top at the wall (2,400 + 1,820 × 0.4) plus 5 mm.
    EXPECT_LT(v, 2400 + 500 + 300 + 1.0) << "at the eave, not the top";
    EXPECT_GT(v, 2400 - 750 * 0.4 - 300) << "over the eave";
  }
  std::string all;
  for (const draw::DimensionMark& d : view->dimensions) all += d.text + "@" + std::to_string(d.a.X()) + "," + std::to_string(d.a.Y() + d.offset.Y()) + " ";
  EXPECT_TRUE(found) << "the lean-to's 750 is written on the south elevation: " << all;
}

// 申10: the chain of the site plan's outer sizes ends at the ends of the side it stands by: on the east (the side 9,000 long)
// it adds up to 9,000, not to the site's box (10,000).
TEST_F(HLast, SitePlanChainEndsAtItsOwnSide) {
  house();
  site();
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const draw::Sheet* s = sheet(*set, "配置図");
  ASSERT_TRUE(s);
  // The east chain: the values of vertical dimensions right of everything else. 1,000 (south edge to the wall at y 0, the
  // site's south-east corner at y -1000), 2,730, 2,730 and 2,540 (to y 8000): 9,000.
  EXPECT_FALSE(textsWith(*s, "1,000").empty()) << "the east chain starts at the east side's own south end (-1000)";
  bool twoThousand = false;
  for (const draw::Item* t : textsWith(*s, "2,000"))
    twoThousand = twoThousand || std::abs(t->angle) > 1.0;  // a vertical value 2,000 would be the box's corner (-2000)
  EXPECT_FALSE(twoThousand) << "not from the site's box (the west side's end)";
}

// 申9: the site plan's dashed lines told apart, each with its own legend row: the roofs dashed, the wall setback's line
// dash-dot-dot, the ground contact dotted.
TEST_F(HLast, SitePlanDashesAreToldApartInTheLegend) {
  house();
  site();
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "確認用"}});
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  const std::string contact = ok("create_polygon", {{"points", {{0, 0, -450}, {9100, 0, -450}, {9100, 5460, -450}, {0, 5460, -450}}}})["id"];
  ok("set_site_ground", {{"outline", contact}, {"datum", "道路の中心"}, {"source", "確認用"}, {"datum_z", -500},
                         {"samples", {{0, 0, 50}, {9100, 0, 50}, {9100, 5460, 50}, {0, 5460, 50}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const draw::Sheet* s = sheet(*set, "配置図");
  ASSERT_TRUE(s);
  int roofs = 0, contactLines = 0;
  for (const draw::Item& i : s->items) {
    if (i.pen == draw::Pen::Visible && i.width == 0.13 && i.dash == 5) ++roofs;  // lane siteplan1: thin and unbroken
    if (i.legend.find("接地外周") != std::string::npos) {
      ++contactLines;
    }
    if (i.legend.find("外壁後退ライン") != std::string::npos) EXPECT_EQ(i.dash, 4);  // lane siteplan1
  }
  EXPECT_GT(roofs, 0);
  EXPECT_EQ(contactLines, 0);  // (the 地盤面算出表's drawing has it)
  // The legend: no row of what is plain to see, nor one row 「隠れ線」.
  EXPECT_TRUE(textsWith(*s, "屋根（軒・棟・隅棟）").empty());
  EXPECT_TRUE(textsWith(*s, "建物の接地外周").empty());
  EXPECT_TRUE(textsWith(*s, "隠れ線").empty());
  EXPECT_EQ(draw::itemDashes([] {
              draw::Item i;
              i.pen = draw::Pen::Hidden;
              i.dash = 1;
              return i;
            }()).size(), 6u);
}

// 見12 (docs/406 その 15 の 2): the areas on the permit's papers by one rule the person chooses: cut (the default) or rounded;
// the AI's way and the default not written.
TEST_F(HLast, PermitAreasAreCutOrRoundedAsChosen) {
  house();
  // 7,280 × 5,460 = 39.7488 m²: cut 39.74, rounded 39.75.
  EXPECT_EQ(permitArea(m.document(), 39748800.0), "39.74 m²");
  EXPECT_EQ(permitAreaRule(m.document()), "小数第3位以下を切り捨て");
  const json chosen = ok("set_drawing_choices", {{"area_rounding", "round"}});
  EXPECT_EQ(permitArea(m.document(), 39748800.0), "39.75 m²");
  EXPECT_EQ(permitAreaRule(m.document()), "小数第3位を四捨五入");
  EXPECT_FALSE(call("set_drawing_choices", {{"area_rounding", "ceil"}}).value("ok", true)) << "an unknown value is refused";
  ok("set_drawing_choices", {{"area_rounding", nullptr}});
  EXPECT_EQ(drawingChoices(m.document()).areaRounding, "floor");
  EXPECT_EQ(m.document().settings().drawingStyle.find("area_rounding"), std::string::npos) << "the default is not written";
  m.undo();
  EXPECT_EQ(drawingChoices(m.document()).areaRounding, "round") << "one undo step";
  // The room table writes its areas by the same rule.
  const draw::Table rooms = scheduleTable(m.document(), 1);
  bool cut = false;
  for (const auto& row : rooms.rows)
    if (!row.empty() && row[0] == "合計（閉じている室だけ）") cut = row[2].find('.') != std::string::npos;
  EXPECT_TRUE(cut);
}

// 見2: the stage rows in the reader's words: the app's own names (Wall 3) and input keys said as the paper says them.
TEST_F(HLast, StageRowsAreInTheReadersWords) {
  house();
  EXPECT_EQ(readerWords(m.document(), "外壁 Wall 8 と Roof 2（lean_to_cm_m2）"), "外壁 壁 8 と 屋根 2（下屋の必要壁量（cm/m²））");
  EXPECT_EQ(readerWords(m.document(), "AI は set_wall_calculation の floors の wd_n_m2）"), "AI は set_wall_calculation の floors の wd_n_m2）")
      << "the AI's own way keeps its key";
  for (int stage = 1; stage <= 12; ++stage)
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      for (const std::string& words : {c.item, c.details})
        for (const char* own : {"Wall ", "Roof ", "Stair ", "lean_to_cm_m2"})
          EXPECT_EQ(words.find(own), std::string::npos) << "stage " << stage << ": " << words;
}

// 申7: the fittings' material has its way in (set_room_finish fittings, the room's properties): the 使用建築材料表 gets a row
// 建具 and the stage row 「建具の材料」 goes away once every room has it.
TEST_F(HLast, FittingsMaterialHasItsWayIn) {
  house();
  const auto has = [&](int stage, const std::string& item) {
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      if (c.item.find(item) != std::string::npos) return true;
    return false;
  };
  EXPECT_TRUE(has(9, "建具の材料"));
  ok("set_interior_materials", {{"items", {{{"name", "木製建具"}, {"class", "exempt"}, {"mark", "F☆☆☆☆"}, {"source", "確認用"}}}}});
  for (const std::string& id : {living, hall}) {
    const json r = ok("set_room_finish", {{"id", id}, {"fittings", "木製建具"}});
    EXPECT_EQ(r.value("fittings", std::string()), "木製建具");
  }
  for (const RoomRow& r : roomSchedule(m.document()).rows)
    if (r.name == "物置" || r.name == "寝室") ok("set_room_finish", {{"id", r.id}, {"fittings", "木製建具"}});
  EXPECT_FALSE(has(9, "建具の材料"));
  const draw::Table t = interiorMaterialTable(m.document());
  bool row = false;
  for (const auto& r : t.rows) row = row || (r.size() > 3 && r[2] == "建具" && r[3] == "木製建具");
  EXPECT_TRUE(row);
}
