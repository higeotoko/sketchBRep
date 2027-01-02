// Lane codereview2 (docs/lanes/codereview2.md): the review of the lanes merged from the evening of 2026-12-24. Something missing that
// read as 「問題なし」, one thing counted in two ways, a refused step that took the others back unsaid.
// Every weight, area and airflow here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SitePassage.h"
#include "sbr/doc/VentilationUnits.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct CodeReview2 : testing::Test {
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
  void box(double base, double height) {
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"base", base}, {"height", height}});
  }
  void use(const std::string& words) { ok("set_project_outline", {{"items", {{"main_use", words}}}}); }
  // tests/test_auditfix2.cpp's rooms: 寝室 -> ホール -> 書斎 with the 換気扇.
  std::string bed, hall, study;
  void rooms(double hallHeight) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {18000, 0}, {18000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    for (const double x : {8000.0, 12000.0}) ok("create_wall", {{"points", {{x, 0}, {x, 6000}}}, {"thickness", 120}, {"height", 2800}});
    bed = ok("create_room", {{"at", {4000, 3000}}, {"name", "寝室"}})["id"];
    hall = ok("create_room", {{"at", {10000, 3000}}, {"name", "ホール"}})["id"];
    study = ok("create_room", {{"at", {15000, 3000}}, {"name", "書斎"}})["id"];
    for (const auto& id : {bed, study}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    if (hallHeight > 0) ok("set_room_finish", {{"id", hall}, {"ceiling_height", hallHeight}});
    ASSERT_TRUE(m.setRoomDaylight(bed, "dwelling", "equipment"));
    ASSERT_TRUE(m.setRoomDaylight(study, "dwelling", "equipment"));
    ok("place_device", {{"kind", "supply_vent"}, {"position", {500, 3000, 2000}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "undercut"}, {"position", {8000, 3000, 0}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "undercut"}, {"position", {12000, 3000, 0}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "exhaust_fan"}, {"position", {17500, 3000, 2300}}, {"airflow", {1, 0}}});
  }
};
}  // namespace

// 令第127条: two storeys with an RFL are two (they were 「階数 3」, so the passage was asked for); a house with a shop is asked about;
// a model with nothing in it is not 「対象外」.
TEST_F(CodeReview2, ThePassagesStoreysAreTheBuildings) {
  use("一戸建ての住宅");
  EXPECT_NE(sitePassageReview(m.document()).applies, "対象外") << "no storey and no floor area";
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}},
                                {{"name", "RFL"}, {"elevation", 6300}}}}});
  box(600, 2900);
  box(3500, 2800);
  const auto r = sitePassageReview(m.document());
  EXPECT_EQ(r.applies, "対象外") << r.reason;
  use("店舗併用住宅");
  EXPECT_EQ(sitePassageReview(m.document()).applies, "未判定");
  use("店舗兼用住宅");
  EXPECT_EQ(sitePassageReview(m.document()).applies, "未判定");
}

// A room under a void, or with one, has its floor (it was left out of the 延べ面積 of a storey without a slab).
TEST_F(CodeReview2, ARoomUnderAVoidIsNotTheVoid) {
  for (const char* name : {"吹抜", "吹抜け", "吹き抜け", "ふきぬけ", "リビング吹抜け", "玄関上吹抜け", "吹抜け1", "吹抜け（階段）"}) EXPECT_TRUE(namedAsVoid(name)) << name;
  for (const char* name : {"居間（上は吹抜け）", "LDK（上部吹抜け）", "吹抜けリビング", "吹抜けのある居間", "吹き抜けホール", "居間"}) EXPECT_FALSE(namedAsVoid(name)) << name;
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  box(600, 2900);
  const double whole = areaTable(m.document()).legalTotal;
  ASSERT_GT(whole, 0);
  ok("create_room", {{"at", {3000, 1800}}, {"base", 600}, {"name", "居間（上は吹抜け）"}});
  EXPECT_NEAR(areaTable(m.document()).legalTotal, whole, 1.0);
}

// The other buildings on the site: 「1棟」 is not none; an area given with the number 0 is in the rates, so it is in the 合計.
TEST_F(CodeReview2, TheOtherBuildingsNumberIsRead) {
  EXPECT_TRUE(otherSiteBuildings(m.document()).known);
  EXPECT_LE(otherSiteBuildings(m.document()).count, 0);
  ok("set_project_outline", {{"items", {{"form_building_other", "0"}}}});
  EXPECT_TRUE(otherSiteBuildings(m.document()).known);
  EXPECT_EQ(otherSiteBuildings(m.document()).count, 0);
  ok("set_project_outline", {{"items", {{"form_building_other", "1棟"}}}});
  EXPECT_FALSE(otherSiteBuildings(m.document()).known);
  ok("set_project_outline", {{"items", {{"form_building_other", "0"}, {"form_building_other_area", "9"}, {"form_building_other_floor", "9"}}}});
  EXPECT_TRUE(otherSiteBuildings(m.document()).known);
  EXPECT_GT(otherSiteBuildings(m.document()).count, 0);
}

// 令第20条の8: a hall on the way with no ceiling height was left out of the need without a word, and 110 m³/h was enough.
TEST_F(CodeReview2, AWayWithoutItsHeightLeavesTheUnitOpen) {
  rooms(0);
  for (const auto& id : {bed, study}) ASSERT_TRUE(m.setRoomVentilation(id, "", 110.0, std::string("第3種換気")));
  const auto open = ventilationUnits(m.document());
  ASSERT_EQ(open.size(), 1u);
  EXPECT_TRUE(has(open[0].problem, "ホール")) << open[0].problem;
  EXPECT_FALSE(open[0].comparable());
  ok("set_room_finish", {{"id", hall}, {"ceiling_height", 2400}});
  const auto whole = ventilationUnits(m.document());
  EXPECT_EQ(whole[0].problem, "");
  EXPECT_FALSE(whole[0].enough());
}

// Rooms shared with a unit that has no airflow yet: not compared, so not 「必要量以上」.
TEST_F(CodeReview2, RoomsSharedWithAnOpenUnitAreNotCompared) {
  VentilationUnitNeed u;
  u.airflow = 50, u.required = 40;
  EXPECT_FALSE(u.sharedOpen());
  u.sharedNames = {"ホール（経路）"};
  EXPECT_TRUE(u.sharedOpen());
  u.groupAirflow = 100, u.groupRequired = 90;
  EXPECT_FALSE(u.sharedOpen());
  EXPECT_TRUE(u.enough());
}

// The sheet falls back on the fans placed when no room has an airflow: the set's check asks the same.
TEST_F(CodeReview2, TheCheckLooksAtTheFansTheSheetLooksAt) {
  rooms(2400);
  EXPECT_TRUE(ventilationFromPlacedFans(m.document()));
  ASSERT_TRUE(m.setRoomVentilation(bed, "", 60.0, std::string("第3種換気")));
  EXPECT_FALSE(ventilationFromPlacedFans(m.document()));
}

// tests/test_auditfix1.cpp's brace through a door: hidden, it is still counted by the 壁量, so its door is still seen.
TEST_F(CodeReview2, AHiddenBraceThroughADoorIsStillNotCounted) {
  const auto br = [](int i, int j, int u, int v) { return json{{"storey", 1}, {"from", {i, j}}, {"to", {u, v}}}; };
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"braces", {br(0, 0, 1, 0), br(5, 4, 6, 4), br(0, 0, 0, 1), br(6, 3, 6, 4)}}}},
                        {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "1FL") == 0) fl = l.elevation;
  const json made = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                                       {"height", 2700}, {"base", fl}});
  const auto wall = [](const char* id, const char* dir, json a, json b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", dir}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}};
  };
  ok("set_wall_calculation",
     {{"inputs", {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                  {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 5}, {"wind_x_m2", 1}, {"wind_y_m2", 1},
                               {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}}},
                  {"walls", {wall("a", "X", {0, 0}, {M, 0}), wall("b", "X", {5 * M, 4 * M}, {6 * M, 4 * M}), wall("c", "Y", {0, 0}, {0, M}),
                             wall("d", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}}}});
  ok("place_openings", {{"host", made.at("ids")[3]}, {"face_normal", {0, -1, 0}}, {"at", {0.5 * M, 0, fl + 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});
  // lane houses6a: the row is enough by the other wall (the owner, 2026-12-26); the wall itself is not counted, and that is said
  const auto notCounted = [&] {
    json ids = json::array();
    const json q = ok("check_wall_quantity");
    for (const auto& w : q.at("walls"))
      if (w.at("id") == "a") EXPECT_TRUE(w.at("effective_m").is_null()) << w.dump();
    for (const auto& r : q.at("rows"))
      if (r.at("direction") == "X")
        for (const auto& w : r.value("walls_left_out", json::array())) ids.push_back(w.at("id"));
    return ids;
  };
  EXPECT_EQ(notCounted(), json::array({"a"}));
  json braces = json::array();
  for (const Object& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "brace") braces.push_back(o.id);
  ASSERT_FALSE(braces.empty());
  ok("hide", {{"ids", braces}});
  EXPECT_EQ(notCounted(), json::array({"a"}));
}

// permit_checks with no arguments: what is not filled in yet is told, not counted as settled.
TEST_F(CodeReview2, WhatIsNotFilledInIsNotSettled) {
  const json left = ok("permit_checks");
  bool openings = false;
  for (const json& stage : left.at("stages"))
    for (const json& r : stage.at("rows")) openings = openings || (r.value("item", "") == "開口" && r.value("state", "") == "未入力");
  EXPECT_TRUE(openings) << left.dump().substr(0, 1500);
}

// A step refused in the middle of its own group (lane codereview3: the groups are nested, so it takes back its own edits alone; it
// took the box made before it too, and answered it as made).
TEST_F(CodeReview2, ABatchSaysWhenARefusalTookItBack) {
  const json made = {{"command", "create_box"}, {"args", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}}}};
  const json refused = {{"command", "set_site_boundary"}, {"args", {{"points", {{0, 0}, {1, 0}}}}}};
  const json r = ok("batch", {{"atomic", false}, {"commands", {made, refused, made}}});
  EXPECT_FALSE(r.at("results")[1].value("ok", true)) << r.dump();
  EXPECT_EQ(m.document().objects().size(), 2u);
  EXPECT_FALSE(m.history().inGroup());
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
  // a plain refusal does not end the batch: the others are made, one undo step
  const json kept = ok("batch", {{"atomic", false}, {"commands", {made, {{"command", "no_such_command"}, {"args", json::object()}}, made}}});
  EXPECT_FALSE(kept.at("results")[1].value("ok", true));
  EXPECT_EQ(m.document().objects().size(), 2u);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
}

// set_site_boundary: a null outline beside the points is not 「clear」; both given are refused.
TEST_F(CodeReview2, TheSitesPointsWinOverANullOutline) {
  const json points = {{0, 0}, {10000, 0}, {10000, 8000}, {0, 8000}};
  const json site = ok("set_site_boundary", {{"outline", nullptr}, {"points", points}, {"source", "架空の測量図"}});
  EXPECT_NEAR(site.value("area_m2", 0.0), 80.0, 1e-6);
  ASSERT_TRUE(m.document().settings().siteBoundary);
  EXPECT_FALSE(run("set_site_boundary", {{"outline", site.at("outline")}, {"points", points}, {"source", "架空の測量図"}}).value("ok", true));
  ok("set_site_boundary", {{"outline", nullptr}});
  EXPECT_FALSE(m.document().settings().siteBoundary);
}

// from_walls among the inputs with the walls to read: read there too (the frame of 10 x 8 bays was made).
TEST_F(CodeReview2, TheWallsToReadAreReadAmongTheInputs) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2900}});
  const json made = ok("generate_frame", {{"inputs", {{"from_walls", {{"walls", walls.at("ids")}}}, {"roof", "gable"}}}});
  ASSERT_TRUE(made.contains("from_walls")) << made.dump().substr(0, 600);
  EXPECT_EQ(made.at("from_walls").at("walls").size(), 4u);
}

// IFC: a 造作 is an IfcFurniture (it was written as a proxy).
TEST_F(CodeReview2, AFurnishingIsAnIfcFurniture) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  box(500, 2800);
  const std::string living = ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}})["id"];
  ok("set_room_finish", {{"id", living}, {"ceiling_height", 2400}});
  ok("place_furnishing", {{"kind", "counter"}, {"position", {1800, 3300, 500}}});
  IfcSummary summary;
  const auto text = ifcText(m, "furniture.ifc", &summary);
  ASSERT_TRUE(text) << text.error();
  EXPECT_TRUE(has(*text, "=IFCFURNITURE(") || has(*text, "= IFCFURNITURE("));
  EXPECT_EQ(summary.proxies, 0);
}

// The same 造作 has the same mark, also when it became the same by a change.
TEST_F(CodeReview2, AFurnishingMadeTheSameTakesItsMark) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  box(500, 2800);
  ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}});
  const auto place = [&](double x) { return ok("place_furnishing", {{"kind", "counter"}, {"position", {x, 3300, 500}}})["id"].get<std::string>(); };
  const auto mark = [&](const std::string& id) {
    const json all = ok("list_furnishings");
    for (const json& f : all.at("furnishings"))
      if (f.at("id") == id) return f.at("mark").get<std::string>();
    return std::string();
  };
  const std::string a = place(1500), b = place(3500), c = place(5500);
  ASSERT_EQ(mark(a), mark(b));
  ASSERT_EQ(mark(a), mark(c));
  ok("change_furnishing", {{"id", b}, {"width", 1200}});
  EXPECT_NE(mark(b), mark(a));
  ok("change_furnishing", {{"id", c}, {"width", 1200}});
  EXPECT_EQ(mark(c), mark(b));
}
