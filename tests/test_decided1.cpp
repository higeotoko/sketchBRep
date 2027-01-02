// docs/lanes/decided1.md: what had been decided, or written down as left, and was not in the code.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <gp_Pnt.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetNotes.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }

struct Decided1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void site() {
    const json s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}}).at("id");
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
  }
};
}  // namespace

// docs/406 その 41 (the owner): 「SD295」 is worked out as 295, with a word on the notice's table still having the former names.
TEST_F(Decided1, TheBarOfTodaysNameIsWorkedOutAs295) {
  const json r = ok("set_ground_stress", {{"rebar", {{"grade", "SD295"}, {"source", "確認用"}}}});
  EXPECT_EQ(r.at("rebar").at("f_n_mm2"), 295) << r.at("rebar").dump();
  const json same = ok("set_ground_stress", {{"rebar", {{"grade", "SD295A"}, {"source", "確認用"}}}});
  EXPECT_EQ(r.at("rebar").at("rows"), same.at("rebar").at("rows"));
  EXPECT_TRUE(has(r.dump(), "SD295A・SD295B")) << r.dump().substr(0, 3000);
  EXPECT_FALSE(has(same.dump(), "SD295A・SD295B"));
  // a name the table has in no form stays not evaluated
  EXPECT_TRUE(ok("set_ground_stress", {{"rebar", {{"grade", "SD490"}, {"source", "確認用"}}}}).at("rebar").at("f_n_mm2").is_null());
}

// A stair in a group of the person's own: the floor's hole stood where the stair had been.
TEST_F(Decided1, TheFloorsHoleGoesWithAStairMovedInItsGroup) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 600}, {"", "2FL", 3500}}));
  const std::string stair = ok("create_stair", {{"path", {{1000, 1000}, {4600, 1000}}}, {"base", 600}, {"top", 3500}, {"width", 780}}).at("id");
  const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}}}, {"top", 3500}, {"thickness", 24}}).at("id");
  ok("open_floor_for_stair", {{"stair", stair}, {"slabs", {slab}}});
  const auto solidAt = [&](double y) {  // the board over the stair's upper steps
    BRepExtrema_DistShapeShape apart(BRepPrimAPI_MakeBox(gp_Pnt(3800, y - 50, 3450), gp_Pnt(3900, y + 50, 3550)).Shape(), m.document().worldShape(*m.document().find(slab)));
    return apart.IsDone() && apart.Value() < 1e-6;
  };
  ASSERT_FALSE(solidAt(1000));
  ASSERT_TRUE(solidAt(3500));
  const auto group = m.group({stair});
  ASSERT_TRUE(group) << group.error();
  ok("move", {{"ids", {*group}}, {"vector", {0, 2500, 0}}});
  EXPECT_TRUE(solidAt(1000));
  EXPECT_FALSE(solidAt(3500));
  ASSERT_TRUE(m.undo());  // one step
  EXPECT_FALSE(solidAt(1000));
  EXPECT_TRUE(solidAt(3500));
}

// 告示266号 2: CO2 is the refrigerant named; 「自然冷媒」 may be another (R290).
TEST_F(Decided1, AnotherNaturalRefrigerantIsNotTakenAsCo2) {
  site();
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  const auto verdict = [&](const char* name) {
    ok("set_equipment", {{"items", json::array({{{"kind", "hot_water"}, {"name", name}}})}});
    for (const auto& r : energySpecChecklist(m.document()).rows)
      if (has(r[1], "給湯設備")) return r[4];
    return std::string("(none)");
  };
  EXPECT_EQ(verdict("自然冷媒ヒートポンプ給湯機（R290）"), "要確認");
  EXPECT_EQ(verdict("自然冷媒（CO2）ヒートポンプ給湯機"), "適");
  EXPECT_EQ(verdict("エコキュート"), "適");
}

// 149.6 was written 「150 mm で、150 mm に足りません」.
TEST_F(Decided1, AGoingJustShortIsWrittenToTheTenth) {
  const json r = ok("create_stair", {{"path", {{0, 0}, {149.6 * 13, 0}}}, {"base", 0}, {"rise", 2800}, {"width", 800}, {"risers", 14}});
  const std::string why = r.at("why_not_ok").dump();
  EXPECT_TRUE(has(why, "149.6 mm で、150 mm に足りません")) << r.dump().substr(0, 1500);
}

// A one-storey house whose model still has the level 2FL over its eaves: the wind was cut at half way up to that level.
TEST_F(Decided1, ALevelWithNoStoreyOnItTakesNoWind) {
  site();
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 100}, {"height", 2700}, {"base", 600}});
  const auto force = [&](bool upper) {
    json levels = {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}};
    if (upper) levels.push_back({{"name", "2FL"}, {"elevation", 3500}});
    ok("set_levels", {{"levels", levels}});
    const json r = ok("set_wind_load", {{"roughness", "III"}, {"source", "確認用"}});
    double x = 0;
    for (const auto& row : r.at("rows"))
      if (row.at("floor") == "1F" && row.at("direction") == "X") x = row.at("shear_kn");
    if (upper) {
      EXPECT_EQ(r.at("storeys").size(), 1u) << r.at("storeys").dump();
      EXPECT_TRUE(has(r.at("notes").dump(), "2階")) << r.at("notes").dump();
    }
    return x;
  };
  const double alone = force(false);
  ASSERT_GT(alone, 0);
  EXPECT_NEAR(force(true), alone, 1e-6);
  // walls on it: a storey
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 100}, {"height", 2700}, {"base", 3500}});
  EXPECT_EQ(ok("wind_load").at("storeys").size(), 2u);
}

// The height of a 筋かい's wall given before the storey became higher (告示1100号 第二: over 3,200 mm by 3.5 x the bay / the height).
TEST_F(Decided1, ABracesHeightLeftBehindIsJudgedWithTheFrames) {
  const auto br = [](int i, int j, int u, int v) { return json{{"storey", 1}, {"from", {i, j}}, {"to", {u, v}}}; };
  const double top = 600 + 3700;
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"levels", {{"first_fl", 600}, {"second_fl", top}}},
                                    {"braces", {br(0, 0, 1, 0), br(5, 4, 6, 4), br(0, 0, 0, 1), br(6, 3, 6, 4)}}}},
                        {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto wall = [](const char* id, const char* direction, json start, json end, double h) {
    return json{{"id", id}, {"floor", "1"}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start}, {"end", end}, {"height_mm", h}, {"bay_mm", M}, {"verified", true}};
  };
  const auto floor = [](const char* id) {
    return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", 20}, {"wind_x_m2", 2}, {"wind_y_m2", 2}, {"walls_complete", true},
                {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  const auto row = [&](double h) {
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", {floor("1"), floor("2")}},
                                            {"walls", {wall("a", "X", {0, 0}, {M, 0}, h), wall("b", "X", {5 * M, 4 * M}, {6 * M, 4 * M}, h),
                                                       wall("c", "Y", {0, 0}, {0, M}, h), wall("d", "Y", {6 * M, 3 * M}, {6 * M, 4 * M}, h)}}}}});
    const json all = ok("check_wall_quantity");
    for (const auto& r : all.at("rows"))
      if (r.at("floor") == "1" && r.at("direction") == "X") return r;
    return json::object();
  };
  // Lane structaudit2: a height lower than the frame's (3744) leaves the wall out of what is given; what it is by the frame's height is told beside.
  const json old = row(2700), right = row(3744);
  EXPECT_TRUE(old.at("existing_m").is_null()) << old.dump();
  EXPECT_EQ(old.at("status"), "not_evaluated");
  ASSERT_TRUE(right.at("existing_m").is_number()) << right.dump();
  bool told = false;
  for (const auto& one : old.value("model_check", json::object()).value("differs", json::array())) told |= one.at("key") == "height_mm" && has(one.at("text"), "筋かい");
  EXPECT_TRUE(told) << old.dump();
  EXPECT_NEAR(old.value("model_check", json::object()).value("existing_m", 0.0), right.at("existing_m").get<double>(), 0.05);
}
