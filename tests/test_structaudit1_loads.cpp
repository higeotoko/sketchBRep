// The second look at 荷重 (令第84〜86条), 地震力 (令第88条, 昭55建告1793号) and 風圧力 (令第87条, 平12建告1454号): numbers worked out outside
// the app from the texts, and what must not pass in silence (a storey, a wall, a roof or a 小屋組 that is not read; a hidden
// roof; the wind's larger way storey by storey). Every weight the table does not give is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/doc/WindLoad.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct StructAudit1Loads : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl1 = 0, fl2 = 0, eave = 0;
  std::string frame;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  double level(const json& frame, const char* key) const {
    if (!frame.at("levels").contains(key)) return 0;
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  static json rect(double x0, double y0, double x1, double y1) { return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}); }
  static json ring(double x0, double y0, double x1, double y1) { return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}}); }
  void wall(const json& points, double base, double top) {
    ok("create_wall", {{"points", points}, {"type", "exterior_lath_mortar"}, {"height", top - base}, {"base", base}});
  }
  std::vector<std::string> ofKind(const std::string& kind) const {
    std::vector<std::string> out;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind) out.push_back(o.id);
    return out;
  }
  std::string upperWall() const {
    for (const auto& id : ofKind("wall"))
      if (m.document().worldBounds(*m.document().find(id)).CornerMin().Z() > fl1 + 1000) return id;
    return "";
  }
  // 8 x 6 bays, a gable roof of 4/10, walls on the outline, the frame made after the roof; every input the seismic force asks for.
  void house(int storeys) {
    const json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", storeys}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level(first, "first_fl"), fl2 = level(first, "second_fl"), eave = level(first, "eave_top");
    const std::string roof = ok("create_roof", {{"outline", rect(0, 0, 8 * M, 6 * M)}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"kind", "gable"}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    wall(ring(0, 0, 8 * M, 6 * M), fl1, storeys == 2 ? fl2 : eave);
    if (storeys == 2) wall(ring(0, 0, 8 * M, 6 * M), fl2, eave);
    frame = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("frame");
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}}, {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kFake}}}}}});
    const std::string s = ok("create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "福岡県福岡市中央区架空町1番1"}}}});
    ok("set_site_region", {{"accept", {"seismic_z"}}});
    ok("set_seismic_inputs", {{"soft_ground", true}, {"height_m", 7.4}, {"heavy_snow", {{"is", false}, {"source", kFake}}},
                              {"others", {{"roof_frame", {{"value", 5000}, {"source", kFake}}}}}});
  }
  static json row(const json& r, const std::string& direction, const std::string& floor) {
    for (const auto& x : r.at("rows"))
      if (x.at("direction") == direction && x.at("floor") == floor) return x;
    return json::object();
  }
  static double shear(const json& r, const std::string& wind, const std::string& floor) {
    for (const auto& side : r.at("sides"))
      if (side.at("wind") == wind)
        for (const auto& x : side.at("storeys"))
          if (x.at("floor") == floor) return x.at("shear_kn").get<double>();
    return -1;
  }
};
}  // namespace

// The notices' formulas against numbers worked out apart from the app.
TEST_F(StructAudit1Loads, TheFormulasAgreeWithAnOutsideCalculation) {
  EXPECT_NEAR(seismicAi(0.37, seismicPeriodTimber(7.6)), 1.344976, 1e-6);
  EXPECT_NEAR(seismicAi(0.12, seismicPeriodTimber(9.1)), 1.830482, 1e-6);
  EXPECT_NEAR(seismicRt(0.5, 0.4), 0.9875, 1e-12);
  EXPECT_NEAR(seismicRt(0.9, 0.4), 0.711111, 1e-6);
  const auto q = [](const char* id, double h, double v0) {
    const WindRoughness& r = *windRoughness(id);
    const double er = windEr(r, h);
    return windPressure(er * er * windGf(r, h), v0);
  };
  EXPECT_NEAR(q("II", 4, 36), 1382.125, 0.001);
  EXPECT_NEAR(q("III", 7.3, 32), 853.755, 0.001);
  EXPECT_NEAR(q("III", 13, 34), 1194.633, 0.001);
  EXPECT_NEAR(q("IV", 9.9, 34), 713.794, 0.001);
  EXPECT_NEAR(q("IV", 12, 38), 966.948, 0.001);
  EXPECT_NEAR(q("I", 22, 40), 3276.173, 0.001);
}

// A two-storey house: W, αi, Ai and Q from the areas by hand (the roof along its slope, half the walls up and half down, C0 0.3, Z 0.8).
TEST_F(StructAudit1Loads, TheSeismicForceOfAHouseByHand) {
  house(2);
  const json r = ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", "屋根の値に含めた（計算テスト）"}}}}}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  const double x = 7.28, y = 5.46, floor = x * y, round = 2 * (x + y), h1 = (fl2 - fl1) / 1000, h2 = (eave - fl2) / 1000;
  const double w2 = (x + 0.9) * (y + 1.2) * std::sqrt(1.16) * 0.25 + floor * 0.15 + round * h2 / 2 * 0.89 + 2 * (y * y / 2 * 0.4 / 2) * 0.89;  // the two gables above the eaves (lane structaudit2)
  const double w1 = floor * (0.15 + 0.15 + 0.10 + 0.60) + round * (h1 + h2) / 2 * 0.89;
  const double t = 0.222, a = w2 / (w1 + w2), ai = 1 + (1 / std::sqrt(a) - a) * 2 * t / (1 + 3 * t);
  // By hand the walls are taken on their lines; the app takes them to their outer corners, about 0.1 m more at each end: heavier, by
  // no more than 3 %.
  const auto heavier = [](double app, double hand) { return app >= hand - 1e-6 && app <= 1.03 * hand; };
  const json &s1 = r.at("storeys")[0], &s2 = r.at("storeys")[1];
  EXPECT_TRUE(heavier(s2.at("w_kn").get<double>(), w2)) << s2.at("w_kn") << " " << w2;
  EXPECT_TRUE(heavier(s1.at("w_kn").get<double>(), w1)) << s1.at("w_kn") << " " << w1;
  EXPECT_TRUE(heavier(s2.at("qi_kn").get<double>(), 0.8 * 0.3 * ai * w2)) << s2.at("qi_kn") << " " << 0.8 * 0.3 * ai * w2;
  EXPECT_TRUE(heavier(s1.at("qi_kn").get<double>(), 0.8 * 0.3 * (w1 + w2))) << s1.at("qi_kn") << " " << 0.8 * 0.3 * (w1 + w2);
}

// The 2nd storey's walls do not close: it is no storey to the area table. It was left out and the 1st storey alone was 「ok」.
TEST_F(StructAudit1Loads, AnUpperStoreyThatIsNotReadIsNamed) {
  house(2);
  ASSERT_EQ(ok("seismic_load").at("status"), "ok");
  ok("delete", {{"ids", json::array({upperWall()})}});
  const json r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  // (lane structbase2: the storey by its name; the public side reads the walls as an outline with no floor area)
  EXPECT_NE(r.at("missing").dump().find("2FL："), std::string::npos) << r.at("missing").dump();
  for (const auto& s : r.at("storeys")) EXPECT_TRUE(s.at("qi_kn").is_null()) << s.dump().substr(0, 300);
  EXPECT_FALSE(seismicForce(m.document()).ok);
}

// A storey with a wall whose shape is not read has no floor area: the same.
TEST_F(StructAudit1Loads, AStoreyWithAnUnreadWallIsNamed) {
  house(2);
  const std::string base = ok("create_polygon", {{"points", {{2000, 2000, fl2}, {4000, 2000, fl2}, {4000, 2100, fl2}, {2000, 2100, fl2}}}})["id"];
  ok("extrude", {{"id", base}, {"distance", 2400}});
  ok("set_attribute", {{"ids", json::array({base})}, {"key", "kind"}, {"value", "wall"}});
  ASSERT_EQ(ofKind("wall").size(), 9u);
  const json r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("床面積が決まらない階"), std::string::npos) << r.at("missing").dump();
  // The weights by themselves (the wall quantity's Σwi too) name the wall.
  const std::vector<SeismicStorey> storeys = {{"1", "1FL", fl1, 39.75}, {"2", "2FL", fl2, 39.75}};
  const json w = json::parse(seismicStoreyLoads(m.document(), storeys));
  EXPECT_NE(w.at("storeys")[1].at("missing").dump().find("壁の面積が読めません"), std::string::npos) << w.at("storeys")[1].at("missing").dump();
  EXPECT_EQ(w.at("storeys")[0].at("missing").size(), 0u) << w.at("storeys")[0].at("missing").dump();
}

// A wall drawn from the foundation's top, under the 1st floor, was left out whole; a fence on the ground stays out.
TEST_F(StructAudit1Loads, AWallFromUnderTheFirstFloorIsWeighed) {
  house(2);
  const std::vector<SeismicStorey> storeys = {{"1", "1FL", fl1, 39.75}, {"2", "2FL", fl2, 39.75}};
  const auto total = [&](std::size_t s) {
    double a = 0;
    for (const auto& w : seismicWallShares(m.document(), storeys))
      if (w.storey == s) a += w.areaM2;
    return a;
  };
  const double one = total(0), two = total(1);
  wall(json::array({{0, 9000}, {4000, 9000}}), fl1 - 250, fl2);
  EXPECT_NEAR(total(0) - one, 4 * (fl2 - fl1 + 250) / 2 / 1000, 0.02);  // lane structmerge1: from its foot (codereview1), the heavier
  EXPECT_NEAR(total(1), two, 1e-9);
  const double with = total(0);
  wall(json::array({{0, 12000}, {4000, 12000}}), fl1 - 500, fl1 + 1100);
  EXPECT_NEAR(total(0), with, 1e-9);
  // Lane structmerge1: as low a wall inside the house (a 腰壁 in a 土間) is the storey's.
  wall(json::array({{1000, 3000}, {5000, 3000}}), fl1 - 500, fl1 + 1100);
  EXPECT_NEAR(total(0) - with, 4 * 1.6 / 2, 0.02);
}

// No roof, or a roof with no 小屋組 under it: named, unless the storey's その他の荷重 stands for it (then told).
TEST_F(StructAudit1Loads, ARoofOrItsFrameNotInTheModelIsNamed) {
  house(1);
  ASSERT_EQ(ok("seismic_load").at("status"), "ok");
  const std::string name = ok("seismic_load").at("storeys")[0].at("name");
  std::vector<std::string> frame;
  for (const char* kind : {"eave_beam", "roof_beam", "roof_post", "sloped_beam", "hip_rafter", "valley_rafter", "purlin", "ridge"})
    for (const auto& id : ofKind(kind)) frame.push_back(id);
  ASSERT_FALSE(frame.empty());
  ok("delete", {{"ids", frame}});
  json r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("小屋組"), std::string::npos) << r.at("missing").dump();
  ok("delete", {{"ids", ofKind("roof")}});
  r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("屋根がモデルにありません"), std::string::npos) << r.at("missing").dump();
  // Lane structmerge1: its source must say what it is (as codereview3 asks for the 小屋組's).
  r = ok("set_seismic_inputs", {{"storeys", {{name, {{"extra_kn", 20}, {"extra_source", "計算テストの仮の値"}}}}}});
  EXPECT_EQ(r.at("status"), "not_evaluated");
  r = ok("set_seismic_inputs", {{"storeys", {{name, {{"extra_kn", 20}, {"extra_source", "屋根の重さ（計算テストの仮の値）"}}}}}});
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_GT(r.at("storeys")[0].at("w_kn").get<double>(), 25);  // the walls' and the ceiling's are still in it
  EXPECT_NE(r.at("notes").dump().find("屋根がモデルにありません"), std::string::npos) << r.at("notes").dump();
}

// The lean-to's weight goes into a judgement of the wall quantity: a lean-to roof whose shape is not read is named.
TEST_F(StructAudit1Loads, AnUnreadLeanToRoofIsNamed) {
  house(2);
  const std::string lean = ok("create_roof", {{"outline", rect(8 * M, 0, 12 * M, 6 * M)}, {"height", fl2 - 300}, {"pitch", 4}, {"eave", 600}, {"kind", "shed"}, {"fall", {1, 0}}, {"wall_sides", json::array({3})}}).at("id");
  ok("set_roof_type", {{"ids", json::array({lean})}, {"type", "metal_standing_seam"}});
  const std::array<double, 4> upper{0, 8 * M, 0, 6 * M};
  ASSERT_EQ(json::parse(leanToLoad(m.document(), upper, 19.87)).at("missing").dump().find("手で変えられて"), std::string::npos);
  const std::string base = ok("create_polygon", {{"points", {{8 * M, 6 * M, fl2 - 300}, {12 * M, 6 * M, fl2 - 300}, {12 * M, 9 * M, fl2 - 300}, {8 * M, 9 * M, fl2 - 300}}}})["id"];
  ok("extrude", {{"id", base}, {"distance", 100}});
  ok("set_attribute", {{"ids", json::array({base})}, {"key", "kind"}, {"value", "roof"}});
  const json load = json::parse(leanToLoad(m.document(), upper, 19.87));
  EXPECT_EQ(load.at("status"), "not_evaluated");
  EXPECT_NE(load.at("missing").dump().find("手で変えられて"), std::string::npos) << load.at("missing").dump();
}

// Walls drawn up to the eaves only: the gable's triangle under the roof is the building's face to the wind all the same (it was no
// area at all). The wall quantity's 見付面積 is of the same bodies.
TEST_F(StructAudit1Loads, TheGableTriangleMeetsTheWindWithoutItsWall) {
  house(2);
  ok("set_site_region", {{"accept", {"wind_v0"}}});
  const json r = ok("set_wind_load", {{"roughness", "III"}, {"source", kFake}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  const double wide = 5.46, rise = wide / 2 * 0.4, upper = (eave - fl2) / 2 / 1000;
  const double hand = wide * upper + wide * rise / 2;  // the wall's upper half and the triangle; the roof's own edge is over it
  const double area = row(r, "X", "2F").at("area_m2").get<double>();
  EXPECT_GT(area, hand);
  EXPECT_LT(area, hand + 1.5);
  // By hand from q: the leeward 0.4, the windward 0.8 (z/H)^0.4 at the middle of the area, about 6.0 m up.
  const double q = 0.6 * 34 * 34 * std::pow(1.7 * std::pow(6.81 / 450, 0.2), 2) * 2.5;
  EXPECT_NEAR(r.at("q_n_m2").get<double>(), q, 0.5);
  EXPECT_NEAR(row(r, "X", "2F").at("shear_kn").get<double>(), q * area * (0.8 * std::pow(5.7 / 6.81, 0.4) + 0.4) / 1000, 0.3);
}

// The wind from +X is the larger for one storey and from -X for the other: each storey of the table takes its own larger one.
TEST_F(StructAudit1Loads, EachStoreyTakesItsOwnLargerWay) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 4600}}}}});
  const auto box = [&](double x0, double x1, double y0, double y1, double z, double h) {
    ok("create_wall", {{"points", ring(x0, y0, x1, y1)}, {"thickness", 100}, {"height", h}, {"base", z}});
  };
  box(0, 5000, 0, 4000, 600, 4000);
  box(0, 5000, 0, 4000, 4600, 2700);
  ok("create_roof", {{"outline", rect(0, 0, 5000, 4000)}, {"kind", "shed"}, {"fall", {1, 0}}, {"height", 7300}, {"pitch", 4}, {"eave", 100}, {"gable_eave", 100}});
  // A wide lean-to on the high side of the upper roof, falling the other way.
  box(-4000, 0, 0, 14000, 600, 1500);
  ok("create_roof", {{"outline", rect(-4000, 0, 0, 14000)}, {"kind", "shed"}, {"fall", {-1, 0}}, {"height", 2100}, {"pitch", 6}, {"eave", 100}, {"gable_eave", 100}});
  const std::string s = ok("create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
  ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
  const json r = ok("set_wind_load", {{"roughness", "III"}, {"source", kFake}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  const double up1 = shear(r, "+X", "1F"), up2 = shear(r, "+X", "2F"), down1 = shear(r, "-X", "1F"), down2 = shear(r, "-X", "2F");
  ASSERT_LT((up1 - down1) * (up2 - down2), 0) << up1 << " " << down1 << " / " << up2 << " " << down2 << ": the house does not test it";
  EXPECT_DOUBLE_EQ(row(r, "X", "1F").at("shear_kn").get<double>(), (std::max)(up1, down1));
  EXPECT_DOUBLE_EQ(row(r, "X", "2F").at("shear_kn").get<double>(), (std::max)(up2, down2));
  EXPECT_NE(row(r, "X", "1F").at("wind"), row(r, "X", "2F").at("wind"));
  EXPECT_EQ(r.at("rows")[0].at("floor"), "2F");
}

// A hidden roof takes its faces and the building's height away from the wind: no force until it is seen again.
TEST_F(StructAudit1Loads, AHiddenRoofGivesNoWindForce) {
  house(2);
  ok("set_site_region", {{"accept", {"wind_v0"}}});
  json r = ok("set_wind_load", {{"roughness", "III"}, {"source", kFake}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  ok("hide", {{"ids", ofKind("roof")}});
  r = ok("wind_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("隠れている屋根"), std::string::npos) << r.at("missing").dump();
  for (const auto& x : r.at("rows")) EXPECT_TRUE(x.at("shear_kn").is_null()) << x.dump();
  ok("unhide_all");
  EXPECT_EQ(ok("wind_load").at("status"), "ok");
}

// A height typed lower than the model's makes the wind smaller: told.
TEST_F(StructAudit1Loads, AHeightUnderTheModelsIsTold) {
  house(2);
  const json r = ok("set_wind_load", {{"roughness", "III"}, {"height_m", 5}, {"eave_height_m", 4}});
  EXPECT_NE(r.at("notes").dump().find("モデルの"), std::string::npos) << r.at("notes").dump();
  EXPECT_NE(r.at("notes").dump().find("より低い"), std::string::npos) << r.at("notes").dump();
}

// The model's Σwi of the wall quantity (令第46条) and the weight on the ground leave no storey, and no roof, out in silence.
TEST_F(StructAudit1Loads, TheOtherChaptersNameALostStoreyToo) {
  house(2);
  ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto wallRow = [&](json extra = json::object()) {
    json f1 = {{"id", "1"}, {"name", "1FL"}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}};
    f1.update(extra);
    const json in = {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                     {"floors", json::array({f1})}, {"walls", json::array()}};
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r).at("rows").at(0) : json::object();
  };
  EXPECT_EQ(ok("foundation_pressure").at("missing").dump().find("2FL："), std::string::npos);
  ok("delete", {{"ids", json::array({upperWall()})}});
  const json r = wallRow();
  EXPECT_TRUE(r.at("seismic_weight").at("own_kn").is_null()) << r.at("seismic_weight").dump().substr(0, 900);
  EXPECT_NE(r.at("seismic_weight").at("missing").dump().find("2FL："), std::string::npos) << r.at("seismic_weight").at("missing").dump();
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(ok("foundation_pressure").at("missing").dump().find("2FL："), std::string::npos);
}

TEST_F(StructAudit1Loads, TheWallQuantitysWeightNamesAMissingRoof) {
  house(1);
  const auto weight = [&](json extra) {
    json f1 = {{"id", "1"}, {"name", "1FL"}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}};
    f1.update(extra);
    const json in = {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                     {"floors", json::array({f1})}, {"walls", json::array()}};
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r).at("rows").at(0).at("seismic_weight") : json::object();
  };
  EXPECT_TRUE(weight(json::object()).at("own_kn").is_number());
  ok("delete", {{"ids", ofKind("roof")}});
  const json w = weight(json::object());
  EXPECT_TRUE(w.at("own_kn").is_null());
  EXPECT_NE(w.at("missing").dump().find("屋根がモデルにありません"), std::string::npos) << w.at("missing").dump();
  EXPECT_TRUE(weight({{"extra_kn", 20}, {"extra_source", "計算テストの仮の値"}}).at("own_kn").is_null());
  const json given = weight({{"extra_kn", 20}, {"extra_source", "屋根の重さ（計算テストの仮の値）"}});
  ASSERT_TRUE(given.at("own_kn").is_number()) << given.dump().substr(0, 600);  // the person's その他の荷重 stands for it
  EXPECT_GT(given.at("own_kn").get<double>(), 25);
}
