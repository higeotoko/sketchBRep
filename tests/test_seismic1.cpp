// Lane seismic1 (docs/lanes/seismic1.md): the building's weight by storey and the 地震力 of 令第88条 (Qi = Z·Rt·Ai·C0·ΣW) with
// 昭和55年告示第1793号. Houses: 平屋, two storeys, with a lean-to, with a 吹抜け, with a 小屋裏物置. Every weight the table does not give
// is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct Seismic1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl1 = 0, fl2 = 0, eave = 0;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << " " << args.dump();
    return r.value("error", std::string());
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
  std::string roof(const json& outline, double height, json more) {
    json a = {{"outline", outline}, {"height", height}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    a.update(more);
    const std::string id = ok("create_roof", a).at("id");
    ok("set_roof_type", {{"ids", json::array({id})}, {"type", "metal_standing_seam"}});
    return id;
  }
  // 8 x 6 bays (下屋: the 2nd floor on the west 8 of 12 bays), gable roof, outer walls on every storey, the frame made after the roof.
  void house(int storeys, bool leanTo = false) {
    json inputs = {{"x_bays", leanTo ? 12 : 8}, {"y_bays", 6}, {"storeys", storeys}};
    if (leanTo) inputs["second_floor"] = {{"x", {0, 8}}, {"y", {0, 6}}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level(first, "first_fl");
    fl2 = level(first, "second_fl");
    eave = level(first, "eave_top");
    roof(rect(0, 0, 8 * M, 6 * M), eave, {{"kind", "gable"}});
    if (leanTo) roof(rect(8 * M, 0, 12 * M, 6 * M), fl2, {{"kind", "shed"}, {"fall", {1, 0}}, {"wall_sides", json::array({3})}});
    wall(ring(0, 0, 8 * M, 6 * M), fl1, storeys == 2 ? fl2 : eave);
    if (storeys == 2) wall(ring(0, 0, 8 * M, 6 * M), fl2, eave);
    if (leanTo) wall(json::array({{8 * M, 0}, {12 * M, 0}, {12 * M, 6 * M}, {8 * M, 6 * M}}), fl1, fl2);
    ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  void site(const std::string& address) {
    const std::string s = ok("create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", address}}}});
    ok("set_site_region", {{"accept", {"seismic_z"}}});
  }
  void loads() {
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                      {"floor_upper", {{"row", "floor_board"}}},
                                      {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kFake}}}}}});
  }
  json rest(json more = json::object()) {
    json a = {{"soft_ground", false}, {"height_m", 7}, {"heavy_snow", {{"is", false}, {"source", kFake}}},
              {"others", {{"roof_frame", {{"value", 5000}, {"source", kFake}}}}}};
    a.merge_patch(more);
    return ok("set_seismic_inputs", a);
  }
  static double sum(const json& storey) {
    double kn = 0;
    for (const auto& p : storey.at("parts")) kn += p.at("kn").is_number() ? p.at("kn").get<double>() : 0.0;
    return kn;
  }
  static json part(const json& storey, const std::string& name) {
    for (const auto& p : storey.at("parts"))
      if (p.value("part", std::string()).rfind(name, 0) == 0) return p;
    return json();
  }
};
}  // namespace

// The notice's formulas at their edges: Rt's three stretches (continuous at Tc and 2Tc), Tc by the ground, Ai, T.
TEST_F(Seismic1, TheNoticesFormulas) {
  EXPECT_DOUBLE_EQ(seismicTc(1), 0.4);
  EXPECT_DOUBLE_EQ(seismicTc(2), 0.6);
  EXPECT_DOUBLE_EQ(seismicTc(3), 0.8);
  EXPECT_DOUBLE_EQ(seismicTc(4), 0.0);
  EXPECT_DOUBLE_EQ(seismicRt(0.39, 0.4), 1.0);
  EXPECT_DOUBLE_EQ(seismicRt(0.4, 0.4), 1.0);
  EXPECT_NEAR(seismicRt(0.6, 0.4), 1 - 0.2 * 0.25, 1e-12);
  EXPECT_NEAR(seismicRt(0.8, 0.4), 0.8, 1e-12);  // 1.6·Tc/T = 0.8 = 1 − 0.2
  EXPECT_NEAR(seismicRt(1.6, 0.4), 0.4, 1e-12);
  EXPECT_DOUBLE_EQ(seismicAi(1.0, 0.21), 1.0);
  EXPECT_NEAR(seismicAi(0.25, 0.2), 1 + (2 - 0.25) * 0.4 / 1.6, 1e-12);
  EXPECT_NEAR(seismicPeriodTimber(7), 0.21, 1e-12);
}

// 平屋: one storey, αi = 1, Ai = 1, Q = Z·C0·W; no upper floor and no live load; every storey's W the sum of its parts.
TEST_F(Seismic1, AOneStoreyHouse) {
  house(1);
  loads();
  site("横浜市青葉区架空町8番1");
  const json r = rest();
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  ASSERT_EQ(r.at("storeys").size(), 1u);
  const json& s = r.at("storeys")[0];
  EXPECT_NEAR(s.at("w_kn").get<double>(), sum(s), 0.02);
  EXPECT_DOUBLE_EQ(s.at("alpha").get<double>(), 1.0);
  EXPECT_DOUBLE_EQ(s.at("ai").get<double>(), 1.0);
  EXPECT_NEAR(s.at("qi_kn").get<double>(), 0.2 * s.at("w_kn").get<double>(), 1e-9);
  EXPECT_TRUE(part(s, "積載").is_null()) << s.dump();
  EXPECT_TRUE(part(s, "床").is_null()) << s.dump();
  EXPECT_NEAR(part(s, "天井").at("amount").get<double>(), 8 * 6 * M * M / 1e6, 0.02);
  EXPECT_GT(part(s, "小屋組の横架材").at("amount").get<double>(), 0.1);
}

// Two storeys: the chain W → ΣW → αi → Ai → Ci → Qi as the 令 and the 告示 write it, Z of 福岡市 (0.8), and the C++ answer the same.
TEST_F(Seismic1, TwoStoreysAndTheZone) {
  house(2);
  loads();
  site("福岡県福岡市中央区架空町1番1");
  const json r = rest();
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  ASSERT_EQ(r.at("storeys").size(), 2u);
  const json &s1 = r.at("storeys")[0], &s2 = r.at("storeys")[1];
  EXPECT_DOUBLE_EQ(r.at("factors").at("z").at("value").get<double>(), 0.8);
  const double w1 = s1.at("w_kn"), w2 = s2.at("w_kn");
  EXPECT_NEAR(w1, sum(s1), 0.03);
  EXPECT_NEAR(w2, sum(s2), 0.03);
  EXPECT_NEAR(s1.at("sum_kn").get<double>(), w1 + w2, 1e-9);
  const double t = 0.21, a = w2 / (w1 + w2), ai = 1 + (1 / std::sqrt(a) - a) * 2 * t / (1 + 3 * t);
  EXPECT_NEAR(s2.at("ai").get<double>(), ai, 1e-9);
  EXPECT_GT(ai, 1.0);
  EXPECT_NEAR(s2.at("qi_kn").get<double>(), 0.8 * 1.0 * ai * 0.2 * w2, 1e-9);
  EXPECT_NEAR(s1.at("qi_kn").get<double>(), 0.8 * 0.2 * (w1 + w2), 1e-9);
  EXPECT_NEAR(s1.at("pi_kn").get<double>() + s2.at("pi_kn").get<double>(), s1.at("qi_kn").get<double>(), 1e-9);
  // The live load for the earthquake (令第85条 (は) 600), on the storey under the floor.
  EXPECT_DOUBLE_EQ(part(s1, "積載").at("unit_weight").get<double>(), 600);
  EXPECT_TRUE(part(s2, "積載").is_null());
  // The soil is not given: T = 0.21 s is under the shortest Tc, so Rt = 1 and it says why.
  EXPECT_NE(r.at("factors").at("rt").value("text", std::string()).find("未入力でも"), std::string::npos);
  const SeismicForce f = seismicForce(m.document());
  ASSERT_TRUE(f.ok);
  ASSERT_EQ(f.storeys.size(), 2u);
  EXPECT_DOUBLE_EQ(*f.storeys[1].qi, s2.at("qi_kn").get<double>());
  EXPECT_DOUBLE_EQ(*f.storeys[0].sumW, s1.at("sum_kn").get<double>());
  EXPECT_NE(r.value("notice", std::string()).find("参考値"), std::string::npos);
}

// A part with no weight: named with its amount, that storey has no W and the building no ΣW, αi or Q; the other storey's W stays.
TEST_F(Seismic1, AMissingWeightIsNamedAndNoTotalIsGiven) {
  house(2);
  loads();
  json r = ok("seismic_load");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  std::string missing = r.at("missing").dump();
  for (const char* w : {"小屋組の横架材", "㎥", "地震地域係数 Z", "令第88条第2項の区域", "多雪区域"}) EXPECT_NE(missing.find(w), std::string::npos) << w << "\n" << missing;
  site("横浜市青葉区架空町8番1");
  r = rest({{"others", nullptr}});
  EXPECT_EQ(r.at("status"), "not_evaluated");
  ASSERT_EQ(r.at("missing").size(), 1u) << r.at("missing").dump();
  EXPECT_TRUE(r.at("storeys")[0].at("w_kn").is_number());
  EXPECT_TRUE(r.at("storeys")[1].at("w_kn").is_null());
  for (const auto& s : r.at("storeys"))
    for (const char* k : {"sum_kn", "alpha", "ai", "ci", "qi_kn", "pi_kn"}) EXPECT_TRUE(s.at(k).is_null()) << k;
  // 0 with a source (「in another value already」) is an answer.
  r = rest({{"others", {{"roof_frame", {{"value", 0}, {"source", "屋根の値に含めた（計算テスト）"}}}}}});
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  // The insulation the walls are given is a part of its own.
  json ids = json::array();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") ids.push_back(o.id);
  ok("set_insulation", {{"ids", ids}, {"material", "グラスウール"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", kFake}});
  r = ok("seismic_load");
  EXPECT_NE(r.at("missing").dump().find("壁の断熱材（グラスウール 105 mm"), std::string::npos) << r.at("missing").dump();
  r = ok("set_seismic_inputs", {{"others", {{"insulation_wall", {{"value", 20}, {"source", kFake}}}}}});
  EXPECT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  // The same m2 as the walls' (lane gable2: the gables not drawn too).
  const json& s2 = r.at("storeys")[1];
  EXPECT_NEAR(part(s2, "壁の断熱材").at("amount").get<double>(), part(s2, "壁").at("amount").get<double>() + part(s2, "壁（描いていない妻の壁）").at("amount").get<double>(), 0.01);
}

// 下屋: its roof, its ceiling and its 小屋組 are the 1st storey's, though its 小屋束 stands above the 2nd floor's level.
TEST_F(Seismic1, TheLeanToIsTheFirstStoreys) {
  house(2, true);
  loads();
  site("横浜市青葉区架空町8番1");
  const json r = rest();
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  const json &s1 = r.at("storeys")[0], &s2 = r.at("storeys")[1];
  EXPECT_FALSE(part(s1, "屋根").is_null());
  EXPECT_FALSE(part(s2, "屋根").is_null());
  EXPECT_NEAR(part(s1, "天井").at("amount").get<double>(), 12 * 6 * M * M / 1e6, 0.02);
  EXPECT_NEAR(part(s2, "天井").at("amount").get<double>(), 8 * 6 * M * M / 1e6, 0.02);
  EXPECT_NEAR(part(s1, "積載").at("amount").get<double>(), 8 * 6 * M * M / 1e6, 0.02);
  // The m3 of the 小屋組 over each part of the plan, by the members' own volumes.
  double leanM3 = 0, mainM3 = 0;
  int leanPosts = 0;
  for (const auto& o : m.document().objects()) {
    const std::string kind = o.attributes.count("kind") ? o.attributes.at("kind") : "";
    if (kind != "roof_post" && kind != "roof_beam" && kind != "eave_beam" && kind != "sloped_beam") continue;
    const Bnd_Box b = m.document().worldBounds(o);
    const bool lean = (b.CornerMin().X() + b.CornerMax().X()) / 2 > 8 * M + 100;
    (lean ? leanM3 : mainM3) += geom::volume(m.document().worldShape(o)) / 1e9;
    leanPosts += lean && kind == "roof_post" ? 1 : 0;
  }
  EXPECT_GT(leanPosts, 0) << "the lean-to's frame has no post: this house does not test it";
  EXPECT_NEAR(part(s1, "小屋組の横架材").at("amount").get<double>(), leanM3, 1e-3);
  EXPECT_NEAR(part(s2, "小屋組の横架材").at("amount").get<double>(), mainM3, 1e-3);
}

// 吹抜け: no floor, no live load there; the ceiling over it is the upper storey's, not the lower's: the ceilings' total is the same.
TEST_F(Seismic1, AVoidHasNoFloorAndItsCeilingIsTheUpperStoreys) {
  house(2);
  loads();
  site("横浜市青葉区架空町8番1");
  ok("create_slab", {{"outline", rect(0, 0, 6 * M, 6 * M)}, {"top", fl2}, {"thickness", 28}});  // the east 2 bays open
  const json r = rest();
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  const json &s1 = r.at("storeys")[0], &s2 = r.at("storeys")[1];
  const double whole = 8 * 6 * M * M / 1e6, floor = 6 * 6 * M * M / 1e6;
  EXPECT_NEAR(part(s1, "積載").at("amount").get<double>(), floor, 0.05);
  EXPECT_NEAR(part(s1, "天井").at("amount").get<double>(), floor, 0.05);
  EXPECT_NEAR(part(s2, "天井").at("amount").get<double>(), whole, 0.05);
}

// 小屋裏物置: its floor and what is kept on it, on the storey under it; not a storey of its own. A balcony and its live load (令第85条
// (八) → 600) on the storey under its floor.
TEST_F(Seismic1, AnAtticStorageAndABalcony) {
  house(2);
  loads();
  site("横浜市青葉区架空町8番1");
  std::string upper;
  for (const auto& l : m.levels())
    if (l.elevation == fl2) upper = l.name;
  ok("set_attic_storages", {{"items", json::array({{{"name", "小屋裏物置"}, {"level", upper}, {"outline", rect(2 * M, 2 * M, 5 * M, 4 * M)}, {"floor_z", eave + 200},
                                                    {"h_max", 1300}, {"h_avg", 1000}, {"access", "ladder"}}})}, {"source", kFake}});
  json r = rest();
  std::string missing = r.at("missing").dump();
  EXPECT_NE(missing.find("小屋裏物置の床"), std::string::npos) << missing;
  EXPECT_NE(missing.find("小屋裏物置の積載荷重"), std::string::npos) << missing;
  r = rest({{"others", {{"attic_floor", {{"value", 300}, {"source", kFake}}}, {"attic_live", {{"value", 600}, {"source", kFake}}}}}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  ASSERT_EQ(r.at("storeys").size(), 2u);
  EXPECT_NEAR(part(r.at("storeys")[1], "小屋裏物置の床").at("kn").get<double>(), 0.3 * 6 * M * M / 1e6, 1e-3);
  EXPECT_TRUE(part(r.at("storeys")[0], "小屋裏物置の床").is_null());
  std::string host;
  for (const auto& o : m.document().objects())
    if (host.empty() && o.attributes.count("kind") && o.attributes.at("kind") == "wall" && m.document().worldBounds(o).CornerMin().Z() > fl1 + 1000) host = o.id;
  ASSERT_FALSE(host.empty());
  ok("create_balcony", {{"host", host}, {"at", {4 * M, -500}}, {"width", 2730}, {"depth", 910}, {"top", fl2 - 50}});
  r = ok("seismic_load");
  EXPECT_NE(r.at("missing").dump().find("バルコニーの床と手すり"), std::string::npos) << r.at("missing").dump();
  EXPECT_EQ(r.at("missing").dump().find("バルコニーの積載"), std::string::npos) << r.at("missing").dump();
  r = ok("set_seismic_inputs", {{"others", {{"balcony", {{"value", 700}, {"source", kFake}}}}}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_DOUBLE_EQ(part(r.at("storeys")[0], "バルコニーの積載").at("unit_weight").get<double>(), 600);
  EXPECT_NEAR(part(r.at("storeys")[0], "バルコニーの床").at("amount").get<double>(), 2.73 * 0.91, 0.01);
}

// A wall drawn through both storeys weighs as the two walls it stands for.
TEST_F(Seismic1, AWallThroughTwoStoreysIsTakenStoreyByStorey) {
  house(2);
  std::vector<SeismicStorey> storeys = {{"1", "1FL", fl1, 40}, {"2", "2FL", fl2, 40}};
  const auto total = [&](std::size_t s) {
    double a = 0;
    for (const auto& w : seismicWallShares(m.document(), storeys))
      if (w.storey == s) a += w.areaM2;
    return a;
  };
  const double one = total(0), two = total(1);
  wall(json::array({{0, 9000}, {4000, 9000}}), fl1, eave);
  const double h1 = (fl2 - fl1) / 1000, h2 = (eave - fl2) / 1000;
  EXPECT_NEAR(total(0) - one, 4 * (h1 + h2) / 2, 0.02);
  EXPECT_NEAR(total(1) - two, 4 * h2 / 2, 0.02);
}

// 多雪区域: the snow load of each storey's roof is asked for and added (令第88条第1項); elsewhere it is not.
TEST_F(Seismic1, TheSnowLoadIsAddedInAHeavySnowArea) {
  house(1);
  loads();
  site("横浜市青葉区架空町8番1");
  const double dry = rest().at("storeys")[0].at("w_kn");
  json r = rest({{"heavy_snow", {{"is", true}, {"source", kFake}}}});
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("積雪荷重"), std::string::npos);
  const std::string name = r.at("storeys")[0].at("name");
  r = rest({{"heavy_snow", {{"is", true}, {"source", kFake}}}, {"storeys", {{name, {{"snow_kn", 30}, {"snow_source", kFake}, {"extra_kn", 2}, {"extra_source", kFake}}}}}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_NEAR(r.at("storeys")[0].at("w_kn").get<double>(), dry + 32, 1e-6);
  r = rest();  // not a 多雪区域 again: the snow stays typed, not added
  EXPECT_NEAR(r.at("storeys")[0].at("w_kn").get<double>(), dry + 2, 1e-6);
}

// The ground matters once T reaches 0.4 s; C0 is 0.3 in the 令第88条第2項 区域; the wall quantity's values are used from there and the same thing
// typed twice with another value is told.
TEST_F(Seismic1, TheSoilTheAreaAndTheWallQuantitysValues) {
  house(2);
  loads();
  site("横浜市青葉区架空町8番1");
  json r = rest({{"height_m", 14}});  // T = 0.42
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("地盤の種別"), std::string::npos);
  r = rest({{"height_m", 14}, {"soil", {{"type", 1}, {"source", kFake}}}, {"soft_ground", true}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_NEAR(r.at("factors").at("rt").at("value").get<double>(), 1 - 0.2 * 0.05 * 0.05, 1e-9);
  EXPECT_DOUBLE_EQ(r.at("factors").at("c0").at("value").get<double>(), 0.3);
  const auto floor = [](std::string id, std::string name) {
    return json{{"id", id}, {"name", name}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}, {"extra_kn", 3}, {"extra_source", kFake}};
  };
  ok("set_wall_calculation", {{"inputs", {{"height_m", 7.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake},
                                          {"floors", {floor("1", "1FL"), floor("2", "2FL")}}, {"walls", json::array()}}}});
  r = ok("seismic_load");
  std::string missing = r.at("missing").dump();
  EXPECT_NE(missing.find("建築物の高さ h が 2 つ"), std::string::npos) << missing;
  EXPECT_NE(missing.find("違います"), std::string::npos) << missing;
  r = ok("set_seismic_inputs", {{"height_m", nullptr}, {"soft_ground", nullptr}});
  ASSERT_EQ(r.at("status"), "ok") << r.at("missing").dump();
  EXPECT_DOUBLE_EQ(r.at("factors").at("height").at("value").get<double>(), 7.5);
  EXPECT_DOUBLE_EQ(part(r.at("storeys")[0], "その他").at("kn").get<double>(), 3);
}

// The inputs: refused in words, kept in the file, one undo step, and read back.
TEST_F(Seismic1, TheInputsAreCheckedKeptAndUndone) {
  EXPECT_NE(refused("set_seismic_inputs", {{"soil", {{"type", 4}, {"source", "x"}}}}).find("第三種"), std::string::npos);
  EXPECT_NE(refused("set_seismic_inputs", {{"soil", {{"type", 2}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", -5}, {"source", "x"}}}}}}).find("0 以上"), std::string::npos);
  EXPECT_NE(refused("set_seismic_inputs", {{"others", {{"chimney", {{"value", 5}, {"source", "x"}}}}}}).find("roof_frame"), std::string::npos);
  EXPECT_NE(refused("set_seismic_inputs", {{"height_m", -1}}).find("高さ"), std::string::npos);
  EXPECT_EQ(m.document().settings().seismicInputs, "{}");
  const auto revision = m.history().revision();
  ok("set_seismic_inputs", {{"soil", {{"type", 2}, {"source", kFake}}}, {"soft_ground", true}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  ok("set_seismic_inputs", {{"soft_ground", nullptr}});  // the soil stays
  const std::string kept = m.document().settings().seismicInputs;
  EXPECT_NE(kept.find("soil"), std::string::npos);
  EXPECT_EQ(kept.find("soft_ground"), std::string::npos);
  const auto path = std::filesystem::temp_directory_path() / "sbr_seismic1.sbr";
  ASSERT_TRUE(m.saveCopy(path.string()));
  Modeler other;
  ASSERT_TRUE(other.load(path.string()));
  EXPECT_EQ(other.document().settings().seismicInputs, kept);
  std::filesystem::remove(path);
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().seismicInputs, "{}");
}
