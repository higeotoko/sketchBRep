// docs/lanes/tablefix.md: the drawings and the tables of the permit set saying one thing (nine findings on 例題H's printed
// sheets), one test per finding. Only what the program had before the lane is called, so each runs (and fails) on it too.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct TableFix : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  }
  // A lean-to east of a two-storey part: its walls fitted up to its roof, past the upper plan's cut (test_drawfix2.cpp).
  void leanToHouse() {
    levels();
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{7280, 0}, {10920, 0}, {10920, 5460}, {7280, 5460}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 5600}, {"pitch", 4}, {"eave", 600}});
    const std::string lean = ok("create_roof", {{"outline", {{0, 0}, {10920, 0}, {10920, 5460}, {0, 5460}}}, {"kind", "shed"}, {"height", 2900},
                                                {"pitch", 4}, {"eave", 600}, {"fall", {1, 0}}})["id"];
    ok("cut_roof_by_upper_storey", {{"id", lean}});
    ok("fit_walls_to_roof", {{"roof", lean}});
  }
  // A site 14 x 12 m with a building's contact perimeter (1000, 1000) to (9000, 7000): the ground at `south` along the
  // south side and at `north` along the north side, from a ±0 at the model's Z 0.
  void groundOn(double south, double north) {
    const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {14000, 0, 0}, {14000, 12000, 0}, {0, 12000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    const std::string contact = ok("create_polygon", {{"points", {{1000, 1000, 0}, {9000, 1000, 0}, {9000, 7000, 0}, {1000, 7000, 0}}}})["id"];
    ok("set_site_ground", {{"outline", contact}, {"datum", "BM"}, {"source", "架空の測量図"}, {"datum_z", 0},
                           {"samples", {{1000, 1000, south}, {9000, 1000, south}, {9000, 7000, north}, {1000, 7000, north}}}});
  }
  static bool hasLine(const std::vector<std::string>& lines, const std::string& words) {
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(words) != std::string::npos; });
  }
};
}  // namespace

// 1: a 下屋's walls fitted up past the upper floor are not on the upper storey's 耐力壁配置図, 柱頭柱脚金物算定平面図 and
// 断熱範囲図 (the 平面図 left them out already); they are on their own storey's.
TEST_F(TableFix, UpperStoreySheetsLeaveOutTheLeanTosWalls) {
  leanToHouse();
  json walls = json::array();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") walls.push_back(o.id);
  ASSERT_EQ(walls.size(), 11u);
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 100}, {"conductivity", 0.045}, {"source", "架空"}});
  const auto eastmost = [&](double floor, bool below, const std::string& bracing, bool joints) {
    draw::ViewSpec spec = draw::planView(floor + 1100.0);
    spec.depth = 1500.0;
    spec.paperScale = 100;
    if (below) spec.wallsBelow = floor;
    spec.bracingFloor = bracing;
    spec.columnJoints = joints;
    spec.insulation = bracing.empty();
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    double x = -1e300;
    if (view)
      for (const auto& i : view->items)
        if (bracing.empty() ? i.pen == draw::Pen::Insulation : i.kind != draw::Item::Kind::Text)
          for (const auto& p : i.points) x = std::max(x, p.X());
    if (view && bracing.empty()) EXPECT_TRUE(hasLine(view->calculationNotes, floor > 0 ? "（4 枚）" : "（7 枚）")) << testing::PrintToString(view->calculationNotes);
    return x;
  };
  for (const bool below : {true, false}) {
    EXPECT_LT(eastmost(2900, below, "", false), 7400) << "断熱範囲図（2FL）";
    EXPECT_LT(eastmost(2900, below, "2", false), 7400) << "耐力壁配置図（2階）";
    EXPECT_LT(eastmost(2900, below, "2", true), 7400) << "柱頭柱脚金物算定平面図（2階）";
    EXPECT_GT(eastmost(0, below, "", false), 10800) << "断熱範囲図（1FL）: its own storey";
    EXPECT_GT(eastmost(0, below, "1", false), 10800) << "耐力壁配置図（1階）: its own storey";
  }
  // Walls of a build-up (例題H): the lines between their layers too, which the bracing plans drew for every wall.
  ok("set_wall_type", {{"ids", walls}, {"type", "exterior_siding"}});
  for (const bool joints : {false, true}) {
    EXPECT_LT(eastmost(2900, false, "2", joints), 7480) << "layered, joints " << joints;
    EXPECT_GT(eastmost(0, false, "1", joints), 10800) << "layered, its own storey, joints " << joints;
  }
}

// 2: the ground of a section and of an elevation at the heights measured round the building; the GL's level line where they
// are the GL's, or are not to be put on the drawing (no model height of their datum: said).
TEST_F(TableFix, SectionsAndElevationsDrawTheMeasuredGround) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  ok("create_wall", {{"points", {{1000, 1000}, {9000, 1000}, {9000, 7000}, {1000, 7000}, {1000, 1000}}}, {"thickness", 120}, {"base", 0}, {"height", 3000}});
  groundOn(0, -400);
  int told = 0;  // the views whose note gives the heights off the GL's level, with their points
  const auto grounds = [&](draw::ViewSpec spec) {
    spec.heightDims = true;
    spec.paperScale = 100;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    std::pair<double, double> z{1e300, -1e300};
    if (!view) return z;
    for (const auto& i : view->items)
      if (i.pen == draw::Pen::Ground)
        for (const auto& p : i.points) z = {std::min(z.first, p.Y()), std::max(z.second, p.Y())};
    told += hasLine(view->calculationNotes, "GL と違う所：P") && hasLine(view->calculationNotes, "は -400");
    // No second ground: the site's outline, flat at the GL, was cut 3 to 8 m out of the building's middle.
    if (spec.kind == draw::ViewKind::Section)
      for (const auto& i : view->items)
        if (i.pen == draw::Pen::Cut)
          for (const auto& p : i.points) EXPECT_LT(std::abs(p.X()), 3200);
    return z;
  };
  // Across the building from south to north: ±0 on one side, -400 on the other.
  const auto section = grounds(draw::sectionView(gp_Pnt(5000, 4000, 0), gp_Dir(1, 0, 0)));
  EXPECT_NEAR(section.second - section.first, 400, 1) << "the section's ground follows the points";
  // The elevations: south level at the GL, north level 400 lower, east falling between them.
  const auto south = grounds(draw::elevationView(m.document(), 0));
  EXPECT_NEAR(south.second - south.first, 0, 1);
  double low = 1e300;
  int sloped = 0;
  for (int side = 0; side < 4; ++side) {
    const auto z = grounds(draw::elevationView(m.document(), side));
    low = std::min(low, z.first - south.first);
    sloped += std::abs(z.second - z.first - 400) < 1;
  }
  EXPECT_NEAR(low, -400, 1);
  EXPECT_EQ(sloped, 2) << "the east and the west elevation";
  EXPECT_EQ(told, 4) << "the section, the north, the east and the west elevation";
}

// 3: one room, one area: cut off to 0.01 m² on the 必要換気量の計算 as on the 室の表, the totals the sums of what is written.
TEST_F(TableFix, WholeHouseVentilationWritesTheRoomsAreaAsTheOtherTables) {
  levels();
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  // 3.0 x 3.319 m = 9.957 m² on the walls' lines: 9.95 cut off, 9.96 rounded.
  ok("create_wall", {{"points", {{0, 0}, {3000, 0}, {3000, 3319}, {0, 3319}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  const std::string room = ok("create_room", {{"at", {1500, 1500}}, {"name", "寝室"}})["id"];
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  ASSERT_TRUE(m.setRoomDaylight(room, "dwelling", "equipment"));
  ASSERT_TRUE(m.setRoomVentilation(room, "", 60.0, std::string("第3種 換気扇")));
  const draw::Table rooms = doc::scheduleTable(m.document(), 1), air = doc::ventilationVolumeTable(m.document());
  ASSERT_FALSE(rooms.rows.empty());
  ASSERT_GE(air.rows.size(), 3u);
  for (std::size_t i = 0; i < 3; ++i) EXPECT_EQ(air.rows[i][2], rooms.rows[0][2]) << air.rows[i][1];
}

// 4: the outer wall's distance to the boundary (地区計画の照合表・配置図・法54条) is from the finished face, not from the 水切り
// 20 beyond it at the wall's foot: the same with the skirt as without it, as on the 延焼確認.
TEST_F(TableFix, WallDistanceIsFromTheFaceNotTheDripMould) {
  const json frame = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                           {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == frame.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 3640}, {5460, 3640}, {5460, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {8000, -2000, 0}, {8000, 6000, 0}, {-2000, 6000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  const auto nearest = [&] {
    const auto r = doc::measureWallPosition(m.document(), 1000, 1000, false);
    EXPECT_TRUE(r.closest) << r.summary;
    return r.closest ? r.closest->distanceMm : 0.0;
  };
  const double skirted = nearest();
  ok("release_walls_from_sill");
  EXPECT_NEAR(skirted, nearest(), 0.01);
}

// 5: a board's thickness as the wall's layers have it (12.5) on the 外壁・屋根の構成 too.
TEST_F(TableFix, LayerThicknessKeepsItsHalfMillimetre) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}, {"eave", 600}});
  ok("define_type", {{"name", "F-half"}, {"part", "floor"}, {"layers", {{{"name", "石膏ボード"}, {"thickness", 12.5}}, {{"name", "合板"}, {"thickness", 24}}}}});
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  bool boards = false;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    if (set->names[i].find("外壁・屋根の構成") == std::string::npos) continue;
    std::set<std::string> words;
    for (const auto& item : set->sheets[i].items) words.insert(item.text);
    if (!words.count("石膏ボード")) continue;
    boards = true;
    EXPECT_TRUE(words.count("12.5")) << testing::PrintToString(words);
    EXPECT_FALSE(words.count("12") || words.count("13"));
  }
  EXPECT_TRUE(boards);
  EXPECT_TRUE(hasLine(doc::scheduleTable(m.document(), 4).notes, "石膏ボード 12.5・合板 24（計 36.5）"))
      << testing::PrintToString(doc::scheduleTable(m.document(), 4).notes);
}

// 6: the 面積の表's 地盤面 is the one the 地盤面算出表 calculated; the GL's level only without it.
TEST_F(TableFix, AreaTableUsesTheCalculatedGround) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  ok("create_wall", {{"points", {{1000, 1000}, {9000, 1000}, {9000, 7000}, {1000, 7000}, {1000, 1000}}}, {"thickness", 120}, {"base", 600}, {"height", 2700}});
  EXPECT_EQ(ok("area_table")["ground"], 0.0);
  groundOn(0, -400);
  const json a = ok("area_table");
  EXPECT_NEAR(a["ground"].get<double>(), -200, 0.01);
  EXPECT_NE(a["legal_notes"].dump().find("地盤面算出表の地盤面"), std::string::npos);
  EXPECT_EQ(a["legal_notes"].dump().find("レベル「GL」の高さ"), std::string::npos);
}

// 7: the 種類の表 is of floors and roofs: a registered 建具 is neither (it was a 床, 数 0, まだ使っていない).
TEST_F(TableFix, TypesTableLeavesOutTheFittings) {
  levels();
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600}, {"height", 1100}, {"sill", 900}});
  ok("define_fitting_type", {{"name", "AW-1"}, {"fitting", {{"type", "sliding_double"}, {"frame", 40}, {"glass", 8}}}});
  ok("set_opening_fittings", {{"host", wall}, {"fitting", {{"type_name", "AW-1"}}}});
  ok("define_type", {{"name", "F2"}, {"part", "floor"}, {"thickness", 240}});
  const draw::Table t = doc::scheduleTable(m.document(), 4);
  ASSERT_EQ(t.rows.size(), 1u) << testing::PrintToString(t.rows);
  EXPECT_EQ(t.rows[0][0], "F2");
  EXPECT_TRUE(hasLine(t.notes, "建具表"));
}

// 8: the pipes' materials given twice (構造の仕様, 使用材料表): a disagreement is told by check_drawing_set, on the 仕様表 and
// in the 設備の明示事項; none where they agree, whatever the words' order and spelling.
TEST_F(TableFix, PipeMaterialsThatDisagreeAreTold) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  ok("set_pipe_materials", {{"rows", {{{"system", "service"}, {"material", "硬質ポリ塩化ビニル管（VP）"}},
                                      {{"system", "water"}, {"material", "架橋ポリエチレン管"}},
                                      {{"system", "drain"}, {"material", "硬質ポリ塩化ビニル管（VU）"}}}}});
  const auto specs = [&](const char* supply) {
    ok("set_structural_specs", {{"supply_pipe", supply}, {"drain_pipe", "硬質塩化ビニル製排水管 勾配 1/100 以上、コンクリート製桝"}, {"source", "架空の仕様書"}});
  };
  const auto told = [&] {
    const auto set = ok("check_drawing_set");
    return set.dump().find("pipe_material_differs") != std::string::npos;
  };
  const auto state = [&] {
    for (const auto& r : doc::specificationLawRows(m.document()))
      if (r.size() > 3 && r[1] == "給水・給湯管") return r[3];
    return std::string("(no row)");
  };
  specs("引込 ステンレス管、住戸内 架橋ポリエチレン管");
  EXPECT_TRUE(told());
  EXPECT_EQ(state(), "要確認");
  EXPECT_NE(ok("mep_review").dump().find("使用材料表だけにある"), std::string::npos);
  specs("屋内：架橋ポリエチレン管・屋外：硬質塩化ビニル管");
  EXPECT_FALSE(told());
  EXPECT_EQ(state(), "入力済み");
}

// 9: a cliff given for the site's rules is on the site plan, in words: how high, how far, on which side and where; what is
// not given is 未入力.
TEST_F(TableFix, TheCliffGivenIsOnTheSitePlan) {
  levels();
  ok("create_wall", {{"points", {{1000, 1000}, {9000, 1000}, {9000, 7000}, {1000, 7000}, {1000, 1000}}}, {"thickness", 120}, {"height", 2700}});
  const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {14000, 0, 0}, {14000, 12000, 0}, {0, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  const auto note = [&](bool section = false) -> std::string {
    draw::ViewSpec spec = section ? draw::sectionView(gp_Pnt(5000, 4000, 0), gp_Dir(1, 0, 0)) : draw::sitePlanView();
    spec.heightDims = section;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    if (view)
      for (const auto& n : view->calculationNotes)
        if (n.rfind("がけ", 0) == 0) return n;
    return {};
  };
  EXPECT_EQ(note(), "");
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 2100}, {"distance_mm", 2500}, {"side", "above"}}}});
  EXPECT_NE(note().find("高さ 2.1 m"), std::string::npos) << note();
  EXPECT_NE(note(true).find("がけの下端から建物まで 2.5 m、建物はがけの上"), std::string::npos) << note(true);
  EXPECT_NE(note().find("位置 未入力"), std::string::npos) << note();
  ok("set_site_ordinance", {{"cliff", {{"place", "南の隣地との境"}}}});
  EXPECT_NE(note().find("位置 南の隣地との境"), std::string::npos) << note();
  EXPECT_NE(note(true).find("位置：南の隣地との境"), std::string::npos) << note(true);
  EXPECT_EQ(ok("site_ordinance")["inputs"]["cliff"]["place"], "南の隣地との境");
}
