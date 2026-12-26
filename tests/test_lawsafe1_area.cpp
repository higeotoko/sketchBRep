// Lane lawsafe1, chapter Area (法第42条・第43条・第52条・第53条, 令第2条): what the areas, the ratios and the road read on the unsafe
// side, each on a house of the test's own. What is missing or not read never reads as within.
// Every area, width and source here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const char* const kFarRow = "容積率（前面道路の幅員：法第52条第2項）";
const char* const kRatioRow = "建蔽率／容積率（計画と指定）";

struct LawSafe1Area : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void levels(const std::vector<std::pair<std::string, double>>& list) {
    json out = json::array();
    for (const auto& [name, z] : list) out.push_back({{"name", name}, {"elevation", z}});
    ok("set_levels", {{"levels", out}});
  }
  // Four walls closed (wall centres x0..x1, y0..y1); the ids: south, east, north, west.
  json box(double x0, double y0, double x1, double y1, double base, double height = 2700) {
    return ok("create_wall", {{"points", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}}}, {"thickness", 120}, {"base", base}, {"height", height}})["ids"];
  }
  void slab(double x0, double y0, double x1, double y1, double top) {
    ok("create_slab", {{"outline", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, {"top", top}, {"thickness", 150}});
  }
  void outline(const std::string& key, const std::string& words) { ok("set_project_outline", {{"items", {{key, words}}}}); }
  void zone() { ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}}); }
  void siteOf(double x, double y) {
    ok("set_site_boundary", {{"points", {{0, 0}, {x, 0}, {x, y}, {0, y}}}, {"source", "架空の測量図"}});
  }
  void road(json a, json b, double width, double frontage, bool another = false, const std::string& kind = "法42条1項1号道路") {
    json args{{"start", a}, {"end", b}, {"kind", kind}, {"source", "架空の道路台帳"}, {"surface_z", -200}, {"another", another}};
    if (width > 0) args["width_m"] = width;
    if (frontage > 0) args["frontage_m"] = frontage;
    ok("set_site_road", args);
  }
  // 6 x 7 m, two storeys, on a site of 6.5 x 7.6 m: 84 / 49.4 = 170.05 %.
  void house() {
    levels({{"1FL", 0}, {"2FL", 3000}});
    siteOf(6500, 7600);
    box(250, 300, 6250, 7300, 0);
    box(250, 300, 6250, 7300, 3000);
    outline("designated_far", "200");
  }
  static PermitCheck row(const std::vector<PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  static std::vector<std::string> tableRow(const draw::Table& t, const std::string& first) {
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == first) return r;
    return std::vector<std::string>(8);
  }
  std::string areaCell(const std::string& first) { return tableRow(scheduleTable(m.document(), 2), first).back(); }
  std::string farLimitItem() {
    for (const auto& face : permitApplicationFaces(m.document()))
      for (const auto& r : face.table.rows)
        if (r.size() > 1 && has(r[0], "第52条第1項及び第2項")) return r[1];
    return "(no item)";
  }
};
}  // namespace

// A1 (令第2条第1項第3号・第4号): walls stand on 2FL but do not close: its floor area is not known (it was left out, or 0, and the total read as known).
TEST_F(LawSafe1Area, AStoreyWhoseWallsDoNotCloseIsNotLeftOut) {
  for (const bool withSlab : {false, true}) {
    if (withSlab) slab(0, 0, 7280, 3640, 3000);
    else {
      levels({{"1FL", 0}, {"2FL", 3000}});
      box(0, 0, 7280, 3640, 0);
      ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"thickness", 120}, {"base", 3000}, {"height", 2700}});  // no west wall
    }
    const AreaTable t = areaTable(m.document());
    EXPECT_FALSE(legalFloorKnown(t)) << "slab " << withSlab << " total " << t.legalTotal / 1e6;
    EXPECT_FALSE(t.ratioKnown) << withSlab;
    EXPECT_FALSE(t.buildingKnown) << withSlab;
    const PermitCheck c = row(permitPlanChecks(m.document()), "2FL の平面");
    EXPECT_TRUE(c.attention) << withSlab << " [" << c.state << "] " << c.details;
  }
}

// A2 (法第52条第1項・第2項): 170.05 % on a 4 m road in 第一種低層 (160 %): the area table read 「≦ 200 %」.
TEST_F(LawSafe1Area, TheAreaTableHoldsTheRatioAgainstTheRoadsLimit) {
  house();
  road({0, 0, 0}, {6500, 0, 0}, 4.0, 6.5);
  zone();
  ASSERT_EQ(row(permitElevationChecks(m.document()), kFarRow).state, "規定外");
  const std::string cell = areaCell("容積率");
  EXPECT_FALSE(has(cell, "≦")) << cell;
  EXPECT_TRUE(has(cell, "160 %")) << cell;
}

// A3 (法第52条第2項): the road's limit not worked out (no 用途地域 here): neither the 計画概要 nor the 第三面 gives the 指定 as the limit.
TEST_F(LawSafe1Area, TheRoadsLimitNotKnownIsSaid) {
  house();
  road({0, 0, 0}, {6500, 0, 0}, 4.0, 6.5);
  ASSERT_FALSE(roadFloorAreaRatio(m.document()).known);
  const auto ratios = tableRow(scheduleTable(m.document(), 10), kRatioRow);
  EXPECT_TRUE(has(ratios[1] + ratios[2], "要確認")) << ratios[1] << " / " << ratios[2];
  EXPECT_TRUE(has(areaCell("容積率"), "要確認")) << areaCell("容積率");
  EXPECT_NE(farLimitItem(), "200 %");
}

// A4 (令第2条第1項第3号): a garage whose room stands on GL, the house's floor 600 above it with its slab: the garage is floor area too.
TEST_F(LawSafe1Area, ARoomStandingOnTheGroundIsInTheFloorArea) {
  levels({{"GL", 0}, {"1FL", 600}});
  box(0, 0, 8190, 3640, 600);
  ok("create_wall", {{"points", {{5460, 0}, {5460, 3640}}}, {"thickness", 120}, {"base", 600}, {"height", 2700}});
  slab(0, 0, 5460, 3640, 600);
  ok("create_room", {{"at", {2700, 1800}}, {"base", 600}, {"name", "居間"}});
  ok("create_room", {{"at", {6800, 1800}}, {"base", 0}, {"name", "車庫"}});
  const AreaTable t = areaTable(m.document());
  EXPECT_TRUE(!legalFloorKnown(t) || t.legalTotal > 29.8e6) << t.legalTotal / 1e6 << " (29.81 with the garage)";
}

// A5 (法第43条第1項): 1.8 m on the road is under 2 m: not 「入力済み」 without a word.
TEST_F(LawSafe1Area, ASiteTouchingItsRoadByLessThanTwoMetresIsToldSo) {
  siteOf(10000, 12000);
  road({0, 0, 0}, {10000, 0, 0}, 4.0, 1.8);
  PermitCheck c = row(permitSiteChecks(m.document()), "道路・接道");
  EXPECT_TRUE(c.attention) << c.state;
  EXPECT_TRUE(has(c.details, "第43条")) << c.details;
  road({0, 0, 0}, {10000, 0, 0}, 4.0, 2.0);
  c = row(permitSiteChecks(m.document()), "道路・接道");
  EXPECT_FALSE(c.attention) << c.details;
}

// A6 (法第42条第2項, 令第2条第1項第1号ただし書): a 2項道路 without its width: the site's area still holds the setback part, and says so.
TEST_F(LawSafe1Area, ASecondParagraphRoadWithoutAWidthIsToldAtTheSiteArea) {
  siteOf(10000, 12000);
  levels({{"1FL", 0}});
  box(2000, 2000, 8000, 9000, 0);
  road({0, 0, 0}, {10000, 0, 0}, 0, 10, false, "法42条2項道路");
  EXPECT_TRUE(has(areaCell("敷地面積"), "要確認")) << areaCell("敷地面積");
}

// A6: the same road by its other names (the kind is a box one may write in): 120 - 10 x 0.5 = 115 m2.
TEST_F(LawSafe1Area, ASecondParagraphRoadIsReadByItsOtherNames) {
  siteOf(10000, 12000);
  for (const char* kind : {"法42条2項道路", "二項道路", "法42条２項", "みなし道路"}) {
    road({0, 0, 0}, {10000, 0, 0}, 3.0, 10, false, kind);
    const auto g = m.document().siteBoundaryGeometry(m.document().settings().siteBoundary->outline);
    ASSERT_TRUE(g);
    EXPECT_NEAR(g->areaMm2 / 1e6, 115.0, 1e-6) << kind;
  }
}

// A7 (令第2条第1項第2号: 外壁又はこれに代わる柱の中心線): a car port on posts beside the house, its eaves under 1 m.
TEST_F(LawSafe1Area, ARoofOnPostsIsInTheBuildingArea) {
  levels({{"1FL", 0}});
  box(0, 0, 7280, 3640, 0);
  const double house = areaTable(m.document()).buildingArea;
  for (const double x : {8000.0, 11000.0})
    for (const double y : {0.0, 5000.0})
      ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}, {"start", {x, y, 0}}, {"length", 2400}, {"role", "column"}, {"material_class", "timber"}});
  ok("create_roof", {{"outline", {{8000, 0}, {11000, 0}, {11000, 5000}, {8000, 5000}}}, {"kind", "shed"}, {"height", 2400}, {"pitch", 1}, {"eave", 300}, {"gable_eave", 300}});
  const AreaTable t = areaTable(m.document());
  EXPECT_TRUE(!t.buildingKnown || t.buildingArea > house + 14.9e6) << t.buildingArea / 1e6 << " of " << house / 1e6 << " + 15";
}

// A7: the main roof running out over a porch's post is no car port: the building area stays the walls'.
TEST_F(LawSafe1Area, AMainRoofOverAPorchPostIsNotACarPort) {
  levels({{"1FL", 0}});
  box(0, 0, 7280, 3640, 0);
  const double house = areaTable(m.document()).buildingArea;
  ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}, {"start", {7280, -1365, 0}}, {"length", 2700}, {"role", "column"}, {"material_class", "timber"}});
  ok("create_roof", {{"outline", {{0, -1365}, {7280, -1365}, {7280, 3640}, {0, 3640}}}, {"kind", "shed"}, {"height", 2700}, {"pitch", 1}, {"eave", 600}, {"gable_eave", 300}});
  const AreaTable t = areaTable(m.document());
  EXPECT_TRUE(t.buildingKnown);
  EXPECT_NEAR(t.buildingArea, house, 1.0);
}

// A4: a room 1.5 m over 1FL and under 2FL (中2階): no storey holds its floor.
TEST_F(LawSafe1Area, ARoomBetweenTwoStoreysIsNotLeftOut) {
  levels({{"1FL", 0}, {"2FL", 3000}});
  box(0, 0, 7280, 3640, 0);
  box(0, 0, 7280, 3640, 3000);
  ok("create_room", {{"at", {2700, 1800}}, {"base", 0}, {"name", "居間"}});
  ASSERT_TRUE(legalFloorKnown(areaTable(m.document())));
  ok("create_room", {{"at", {2700, 1800}}, {"base", 1500}, {"name", "書斎"}});
  EXPECT_FALSE(legalFloorKnown(areaTable(m.document())));
  EXPECT_TRUE(row(permitPlanChecks(m.document()), "1FL の平面").attention);
}

// A8: 4000 given as metres (it is millimetres): refused; it read as a road of 12 m or more, 「対象外」.
TEST_F(LawSafe1Area, ARoadFourKilometresWideIsRefused) {
  siteOf(10000, 12000);
  const json r = run("set_site_road", {{"start", {0, 0, 0}}, {"end", {10000, 0, 0}}, {"width_m", 4000}, {"frontage_m", 10}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 300);
}

// A9 (法第52条第2項): the widest of two roads without its length: 8 m gives 320 %, 4 m gives 160 %; 170.05 % is not decided.
TEST_F(LawSafe1Area, TheWidestRoadWithoutItsLengthIsNotWithin) {
  house();
  zone();
  road({0, 0, 0}, {6500, 0, 0}, 4.0, 6.5);
  road({6500, 0, 0}, {6500, 7600, 0}, 8.0, 0, true);
  PermitCheck c = row(permitElevationChecks(m.document()), kFarRow);
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_TRUE(c.attention);
  road({6500, 0, 0}, {6500, 7600, 0}, 12.0, 0, true);
  c = row(permitElevationChecks(m.document()), kFarRow);
  EXPECT_EQ(c.state, "要確認") << c.details;
}

// A10 (令第2条第1項第2号・第3号): a balcony made twice as deep by hand: its area is not the one it was made with.
TEST_F(LawSafe1Area, ABalconyReshapedByHandIsNotReadByItsOldSizes) {
  levels({{"1FL", 0}, {"2FL", 3000}});
  const std::string south = box(0, 0, 7280, 3640, 0)[0];
  box(0, 0, 7280, 3640, 3000);
  const std::string id = ok("create_balcony", {{"host", south}, {"at", {3640, -500}}, {"top", 3000}, {"width", 2730}, {"depth", 900}, {"floor_area", "count"}})["id"];
  const AreaTable before = areaTable(m.document());
  ASSERT_TRUE(legalFloorKnown(before));
  ASSERT_GT(before.balconyFloorArea, 0.0);
  ok("scale", {{"ids", json::array({id})}, {"center", {3640, 0, 3000}}, {"factors", {1, 2, 1}}});
  const AreaTable t = areaTable(m.document());
  EXPECT_TRUE(!legalFloorKnown(t) || t.balconyFloorArea > 1.8 * before.balconyFloorArea) << t.balconyFloorArea / 1e6;
}

// A11: a 小屋裏物置 over 1.4 m is 「階として扱う（要確認）」 on stage 3: the 容積率 without its floor is not known.
TEST_F(LawSafe1Area, AnAtticStorageThatIsAStoreyIsNotLeftOutUnsaid) {
  levels({{"1FL", 0}, {"2FL", 3000}});
  box(0, 0, 7280, 3640, 0);
  box(0, 0, 7280, 3640, 3000);
  ASSERT_TRUE(areaTable(m.document()).ratioKnown);
  const auto loft = [&](double high) {
    ok("set_attic_storages", {{"items", json::array({{{"name", "ロフト"}, {"level", "2FL"}, {"outline", {{910, 910}, {4550, 910}, {4550, 2730}, {910, 2730}}},
                                                      {"floor_z", 5700}, {"h_max", high}, {"h_avg", 1100}}})}});
  };
  loft(1400);
  EXPECT_TRUE(areaTable(m.document()).ratioKnown);
  loft(1500);
  EXPECT_FALSE(areaTable(m.document()).ratioKnown);
}

// Owner's decision 29 (docs/406): a roof deck behind parapets over 1,100 is no floor area; what a roof or a floor stands over is
// read as before, and so is a storey whose walls are no parapets though its roof is not drawn yet.
TEST_F(LawSafe1Area, ARoofDeckBehindParapetsIsNotFloorArea) {
  levels({{"1FL", 0}, {"2FL", 3000}, {"RFL", 6000}});
  box(0, 0, 8000, 6000, 0);
  box(0, 0, 8000, 6000, 3000);
  EXPECT_NEAR(areaTable(m.document()).legalTotal / 1e6, 96, 1e-6);
  slab(0, 0, 8000, 6000, 6000);
  const json parapet = box(0, 0, 8000, 6000, 6000, 1200);
  AreaTable t = areaTable(m.document());
  EXPECT_NEAR(t.legalTotal / 1e6, 96, 1e-6);
  EXPECT_TRUE(legalFloorKnown(t));
  EXPECT_NEAR(t.buildingArea / 1e6, 48, 1e-6);
  EXPECT_TRUE(t.buildingKnown);
  bool said = false;
  for (const auto& n : t.legalNotes) said = said || (has(n, "RFL") && has(n, "屋上なので、床面積に入れていない"));
  EXPECT_TRUE(said);
  slab(0, 0, 4000, 6000, 8400);  // over the west half
  t = areaTable(m.document());
  EXPECT_NEAR(t.legalTotal / 1e6, 96 + 24, 1e-6);
  EXPECT_NEAR(t.buildingArea / 1e6, 48, 1e-6);
}
TEST_F(LawSafe1Area, AStoreyWithNoRoofYetIsNotARoofDeck) {
  levels({{"1FL", 0}, {"2FL", 3000}});
  box(0, 0, 8000, 6000, 0);
  box(0, 0, 8000, 6000, 3000);
  box(3000, 2000, 5000, 4000, 3000, 1200);  // a stair behind low walls, in the middle of the 2nd storey
  EXPECT_NEAR(areaTable(m.document()).legalTotal / 1e6, 96, 0.05);
  EXPECT_TRUE(legalFloorKnown(areaTable(m.document())));
}
TEST_F(LawSafe1Area, ARoomNamedInsideParapetsIsStillCounted) {
  levels({{"1FL", 0}, {"2FL", 3000}});
  box(0, 0, 8000, 6000, 0);
  box(0, 0, 8000, 6000, 3000, 1200);
  EXPECT_NEAR(areaTable(m.document()).legalTotal / 1e6, 48, 1e-6);
  ok("create_room", {{"at", {4000, 3000}}, {"base", 3000}, {"name", "寝室"}});
  EXPECT_NEAR(areaTable(m.document()).legalTotal / 1e6, 96, 1e-6);
}

// Lanes codereview4 and lawsafe1 as one: one row and one note for one thing, and no 参考値内 while the narrower road is not measured.
TEST_F(LawSafe1Area, TheTwoLanesSayOneThingOnce) {
  levels({{"1FL", 0}, {"2FL", 3000}});
  box(0, 0, 7280, 3640, 0);
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}}}, {"thickness", 120}, {"base", 3000}, {"height", 2700}});
  int notes = 0;
  for (const auto& n : areaTable(m.document()).legalNotes) notes += has(n, "2FL") && has(n, "壁") && has(n, "床面積");
  EXPECT_EQ(notes, 1);
}
TEST_F(LawSafe1Area, TheDesignatedRatioIsNotWithinWhileARoadIsOpen) {
  house();
  zone();
  road({0, 0, 0}, {6500, 0, 0}, 4.0, 6.5);
  road({6500, 0, 0}, {6500, 7600, 0}, 12.0, 0, true);  // its length not given
  int rows = 0;
  PermitCheck c;
  for (const auto& r : permitElevationChecks(m.document()))
    if (r.item == "容積率（指定容積率：法第52条第1項）") c = r, ++rows;
  EXPECT_EQ(rows, 1);
  EXPECT_EQ(c.state, "要確認") << c.details;
  outline("designated_far", "100");
  EXPECT_EQ(row(permitElevationChecks(m.document()), "容積率（指定容積率：法第52条第1項）").state, "規定外");
}
