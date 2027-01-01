// docs/lanes/energy2b.md (lane energy2b): A3-2 段2, the envelope's reference calculation (UA・ηAH・ηAC) from the input
// table of 段1: the coefficients as the sources give them, a box house worked out by hand, the rounding, what is
// missing (未評価), the parts by heat loss, the stage 9 row, table 19, the drawing set and the AI's envelope_performance.
#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using namespace sbr::doc;

namespace {

EnvelopePart general(const std::string& part, const std::string& name, double area, const std::string& direction,
                     const std::string& adjacent, const std::string& method, double thickness, double conductivity) {
  EnvelopePart p;
  p.part = part;
  p.id = name;
  p.name = name;
  p.areaM2 = area;
  p.direction = direction;
  p.adjacent = adjacent;
  p.method = method;
  p.material = "断熱材";
  p.thickness = thickness;
  p.conductivity = conductivity;
  p.placement = "fill";
  p.ventilated = part == "wall";
  return p;
}

EnvelopePart window(const std::string& name, double area, const std::string& direction, double u, double eta) {
  EnvelopePart p;
  p.part = "window";
  p.id = "wall S";
  p.openingId = name;
  p.name = name;
  p.areaM2 = area;
  p.direction = direction;
  p.adjacent = "outside";
  p.uValue = u;
  p.solarGain = eta;
  p.shade = "none";
  return p;
}

// The box of the hand calculation (docs/lanes/energy2b.md 確かめ, the same numbers in python): 6 地域, 8 × 6 m, walls
// 3 m (高性能グラスウール 16K 105 mm λ 0.038, 柱・間柱間, 通気層), two south windows 1.6 × 1.2 (U 2.33, η 0.40, no
// overhang), floor 44 m² (押出法ポリスチレンフォーム 65 mm λ 0.028, 剛床, 床裏), an earth floor 4 m² with 4 m of perimeter
// 400 mm over the ground, ceiling 48 m² (155 mm λ 0.038, 桁・梁間, 小屋裏).
EnvelopeInputs box() {
  EnvelopeInputs in;
  in.northGiven = true;
  in.region = "6";
  in.parts = {general("wall", "wall N", 24.00, "N", "outside", "pillar", 105, 0.038),
              general("wall", "wall S", 20.16, "S", "outside", "pillar", 105, 0.038),
              general("wall", "wall E", 18.00, "E", "outside", "pillar", 105, 0.038),
              general("wall", "wall W", 18.00, "W", "outside", "pillar", 105, 0.038),
              window("S1", 1.92, "S", 2.33, 0.40),
              window("S2", 1.92, "S", 2.33, 0.40),
              general("floor", "floor", 44.00, "bottom", "close", "rigid", 65, 0.028),
              general("ceiling", "ceiling", 48.00, "top", "open", "beam", 155, 0.038)};
  EnvelopePart earth;
  earth.part = "earth_floor";
  earth.id = earth.name = "玄関";
  earth.areaM2 = 4.00;
  earth.perimeterM = 4.0;
  earth.heightOverGround = 400.0;
  earth.earthTopGiven = true;
  earth.direction = "bottom";
  earth.adjacent = "outside";
  in.parts.push_back(earth);
  return in;
}

const EnvelopeHeatRow& rowNamed(const EnvelopePerformance& p, const std::string& name) {
  for (const auto& r : p.rows)
    if (r.part.name == name) return r;
  static EnvelopeHeatRow none;
  ADD_FAILURE() << "no row " << name;
  return none;
}

}  // namespace

// The values as written in the sources (spot checks of each table and formula).
TEST(EnvelopePerformance, CoefficientsAsInTheSources) {
  // 第二節 付録B 表1
  EXPECT_DOUBLE_EQ(envelopeTemperatureFactor("outside", 6), 1.0);
  EXPECT_DOUBLE_EQ(envelopeTemperatureFactor("open", 6), 1.0);
  EXPECT_DOUBLE_EQ(envelopeTemperatureFactor("close", 6), 0.7);
  EXPECT_DOUBLE_EQ(envelopeTemperatureFactor("separator_zero", 6), 0.0);
  EXPECT_DOUBLE_EQ(envelopeTemperatureFactor("separator", 3), 0.05);
  EXPECT_DOUBLE_EQ(envelopeTemperatureFactor("separator", 4), 0.15);
  EXPECT_LT(envelopeTemperatureFactor("separator", 0), 0.0);  // the region decides
  // 第二節 付録C 表1・表2
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(true, "S", 6), 0.936);
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(false, "S", 6), 0.434);
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(true, "N", 1), 0.260);
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(true, "S", 7), 1.023);
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(false, "NW", 8), 0.411);
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(false, "SE", 3), 0.487);
  EXPECT_LT(envelopeOrientationFactor(true, "S", 8), 0.0);  // 8 地域: no 暖房期
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(true, "top", 6), 1.0);
  EXPECT_DOUBLE_EQ(envelopeOrientationFactor(false, "bottom", 6), 0.0);
  // 第三節 §6.2.1 表13・表14
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(0), 0.99);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(999), 0.99);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(1000), 1.58);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-50), 0.98);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-51), 1.47);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-500), 1.47);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-501), 1.70);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-2000), 1.95);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-5000), 2.43);
  EXPECT_DOUBLE_EQ(groundPerimeterPsi(-5001), 3.24);
  // 基準省令 第1条第1項第2号イ(1) の表
  EXPECT_DOUBLE_EQ(*uaStandard(1), 0.46);
  EXPECT_DOUBLE_EQ(*uaStandard(4), 0.75);
  EXPECT_DOUBLE_EQ(*uaStandard(6), 0.87);
  EXPECT_FALSE(uaStandard(8));
  EXPECT_FALSE(etaACStandard(4));
  EXPECT_DOUBLE_EQ(*etaACStandard(5), 3.0);
  EXPECT_DOUBLE_EQ(*etaACStandard(6), 2.8);
  EXPECT_DOUBLE_EQ(*etaACStandard(8), 6.7);
  // 第四節 付録B.4: y1 200, y2 1000, z 500
  EXPECT_NEAR(overhangFactor(true, "S", 6, 200, 1000, 500), 0.01 * (5 + 20 * 1600.0 / 500), 1e-12);    // (2a) 0.69
  EXPECT_NEAR(overhangFactor(true, "E", 6, 200, 1000, 500), 0.01 * (10 + 15 * 1400.0 / 500), 1e-12);   // (2b) 0.52
  EXPECT_NEAR(overhangFactor(false, "S", 6, 200, 1000, 500), 0.01 * (24 + 9 * 1600.0 / 500), 1e-12);   // (3a) 0.528
  EXPECT_NEAR(overhangFactor(false, "SE", 6, 200, 1000, 500), 0.01 * (16 + 24 * 1400.0 / 500), 1e-12); // (3b) 0.832
  EXPECT_NEAR(overhangFactor(false, "S", 8, 200, 1000, 500), 0.01 * (16 + 19 * 1400.0 / 500), 1e-12);  // (3c) 0.692
  EXPECT_DOUBLE_EQ(overhangFactor(true, "S", 6, 200, 1000, 0), 0.72);  // no overhang
  EXPECT_DOUBLE_EQ(overhangFactor(false, "S", 6, 200, 1000, 0), 0.93);
  EXPECT_DOUBLE_EQ(overhangFactor(true, "S", 6, 5000, 1000, 100), 0.72);  // the caps
  EXPECT_DOUBLE_EQ(overhangFactor(false, "N", 6, 5000, 1000, 100), 0.93);
}

// The box, against the hand calculation (python, docs/lanes/energy2b.md): U of the 面積比率法, Σ A·U·H + L·Ψ·H, A_env with
// the earth floor, UA 0.428757 → 0.43, ηAH 0.943289 → 0.9 (切り下げ), ηAC 0.898115 → 0.9 (切り上げ); the floor loses most. Lane handcheck1: the ceiling under the 小屋裏 is
// in the summer's sun as a top (+ 0.034 × 0.292611 × 48 ÷ 180 × 100 = 0.265301), and has none in the winter (both the safe side).
TEST(EnvelopePerformance, HandMadeBoxAsWorkedOutByHand) {
  const EnvelopePerformance p = envelopePerformanceOf(box(), 6);
  EXPECT_NEAR(rowNamed(p, "wall N").u, 0.433480, 1e-6);  // 0.17/(0.22+0.105/0.12) + 0.83/(0.22+0.105/0.038)
  EXPECT_NEAR(rowNamed(p, "floor").u, 0.502469, 1e-6);   // 0.15/(0.30+0.065/0.12) + 0.85/(0.30+0.065/0.028)
  EXPECT_NEAR(rowNamed(p, "ceiling").u, 0.292611, 1e-6); // 0.13/(0.18+0.155/0.12) + 0.87/(0.18+0.155/0.038)
  EXPECT_DOUBLE_EQ(rowNamed(p, "floor").h, 0.7);
  EXPECT_NEAR(rowNamed(p, "玄関").q, 4.0 * 0.99, 1e-9);
  EXPECT_NEAR(p.aEnv, 180.00, 1e-9);
  EXPECT_NEAR(p.sumQ, 77.176300, 1e-5);
  EXPECT_NEAR(p.ua.raw, 0.428757, 1e-6);
  ASSERT_TRUE(p.ua.value);
  EXPECT_DOUBLE_EQ(*p.ua.value, 0.43);
  EXPECT_EQ(p.ua.status, "meets");
  EXPECT_DOUBLE_EQ(*p.ua.standard, 0.87);
  EXPECT_NEAR(p.etaAH.raw, 0.943289, 1e-6);
  EXPECT_DOUBLE_EQ(*p.etaAH.value, 0.9);
  EXPECT_EQ(p.etaAH.status, "no_standard");
  EXPECT_NEAR(p.etaAC.raw, 0.898115, 1e-6);
  EXPECT_DOUBLE_EQ(*p.etaAC.value, 0.9);
  EXPECT_EQ(p.etaAC.status, "meets");
  // the larger heat loss first: floor 15.48, ceiling 14.05, wall N 10.40 ...; the shares add up to 100
  ASSERT_GE(p.rows.size(), 3u);
  EXPECT_EQ(p.rows[0].part.name, "floor");
  EXPECT_EQ(p.rows[1].part.name, "ceiling");
  EXPECT_EQ(p.rows[2].part.name, "wall N");
  double shares = 0;
  for (const auto& r : p.rows) shares += r.share;
  EXPECT_NEAR(shares, 100.0, 1e-9);
  EXPECT_NEAR(p.rows[0].share, 15.476 / 77.1763 * 100, 1e-3);
  // the ceiling under a 小屋裏: 方位係数 1.0 (上面) in summer, 0 in winter; the floor over a 床裏 takes no sun; the window's η = f × ηd
  EXPECT_DOUBLE_EQ(rowNamed(p, "ceiling").nuC, 1.0);
  EXPECT_DOUBLE_EQ(rowNamed(p, "ceiling").nuH, 0.0);
  EXPECT_NEAR(rowNamed(p, "S1").etaC, 0.93 * 0.40, 1e-12);
  EXPECT_NEAR(rowNamed(p, "S1").etaH, 0.72 * 0.40, 1e-12);
  EXPECT_NEAR(rowNamed(p, "wall S").etaC, 0.034 * rowNamed(p, "wall S").u, 1e-12);
  // the sources' versions go with the result
  bool versions = false;
  for (const auto& s : p.sources) versions |= s.find("Ver.13（2026.04）") != std::string::npos;
  EXPECT_TRUE(versions);
  EXPECT_NE(envelopePerformanceSummary(p).find("参考値（計算書ではない）"), std::string::npos);
}

// The rounding of 第二節 §8: UA up to 1/100 (0.87 stays 0.87, 0.871 is 0.88 over 0.87), ηAC up and ηAH down to 1/10.
TEST(EnvelopePerformance, RoundingAndTheComparison) {
  EnvelopeInputs in;
  in.northGiven = true;
  EnvelopePart w = window("W", 10.0, "N", 0.87, 0.5);
  in.parts = {w};
  EnvelopePerformance p = envelopePerformanceOf(in, 6);
  EXPECT_DOUBLE_EQ(*p.ua.value, 0.87);
  EXPECT_EQ(p.ua.status, "meets");
  in.parts[0].uValue = 0.871;
  p = envelopePerformanceOf(in, 6);
  EXPECT_DOUBLE_EQ(*p.ua.value, 0.88);
  EXPECT_EQ(p.ua.status, "exceeds");
  // ηAC: 0.93 × 0.5 × 0.341 × 100 = 15.8565 → 15.9; ηAH: 0.72 × 0.5 × 0.261 × 100 = 9.396 → 9.3
  EXPECT_DOUBLE_EQ(*p.etaAC.value, 15.9);
  EXPECT_DOUBLE_EQ(*p.etaAH.value, 9.3);
  EXPECT_EQ(p.etaAC.status, "exceeds");
  // 8 地域: no UA standard, no 暖房期
  p = envelopePerformanceOf(in, 8);
  EXPECT_EQ(p.ua.status, "no_standard");
  EXPECT_EQ(p.etaAH.status, "not_evaluated");
  EXPECT_EQ(p.etaAC.status, "exceeds");  // 0.93 × 0.5 × 0.325 × 100 = 15.1 > 6.7
  // no region: worked out (no 住戸 next door), not compared
  p = envelopePerformanceOf(in, 0);
  EXPECT_EQ(p.ua.status, "not_compared");
  EXPECT_EQ(p.etaAC.status, "not_evaluated");  // 方位係数 needs the region
}

// What is missing makes the value 未評価 and says what, in words; UA does not wait for the sun's inputs.
TEST(EnvelopePerformance, MissingInputsInWords) {
  EnvelopeInputs in = box();
  in.parts[6].method.clear();      // the floor's 工法
  in.parts[4].solarGain = -1.0;    // a window's η
  in.parts[5].uValue = -1.0;       // a window's U
  EnvelopePerformance p = envelopePerformanceOf(in, 6);
  EXPECT_EQ(p.ua.status, "not_evaluated");
  EXPECT_FALSE(p.ua.value);
  const auto has = [](const std::vector<std::string>& v, const std::string& w) {
    for (const auto& s : v)
      if (s.find(w) != std::string::npos) return true;
    return false;
  };
  EXPECT_TRUE(has(p.ua.missing, "床 floor（下面）：工法・断熱の位置が無い")) << p.ua.missing.size();
  EXPECT_TRUE(has(p.ua.missing, "窓 S2（南）：熱貫流率 U が無い"));
  EXPECT_TRUE(has(p.etaAC.missing, "窓 S1（南）：日射熱取得率 η が無い"));
  EXPECT_FALSE(has(p.etaAC.missing, "床 floor"));  // over a 床裏: no sun, no U needed for it
  // the parts not worked out come last, unranked
  EXPECT_FALSE(p.rows.back().heatEvaluated);
  // the glass's η without the frame; with the frame ηd = ηg × 0.72 (木・樹脂)
  in = box();
  in.parts[4].solarGain = -1.0;
  in.parts[4].glassSolarGain = 0.5;
  p = envelopePerformanceOf(in, 6);
  EXPECT_TRUE(has(p.etaAC.missing, "枠の種類が無い"));
  EXPECT_EQ(p.ua.status, "meets");  // UA is still worked out
  in.parts[4].frame = "wood_resin";
  p = envelopePerformanceOf(in, 6);
  EXPECT_NEAR(rowNamed(p, "S1").etaC, 0.93 * 0.5 * 0.72, 1e-12);
  // insulation without λ or R; a floor made from a room; an earth floor without its top; no north
  in = box();
  in.parts[0].conductivity = 0;
  in.parts[6].fromRoom = true;
  in.parts[8].earthTopGiven = false;
  in.parts[1].direction.clear();
  in.northGiven = false;
  p = envelopePerformanceOf(in, 6);
  EXPECT_TRUE(has(p.ua.missing, "λ か熱抵抗 R が無い"));
  EXPECT_TRUE(has(p.ua.missing, "床ツールの床が無い"));
  EXPECT_TRUE(has(p.ua.missing, "土間の高さが無い"));
  EXPECT_TRUE(has(p.etaAC.missing, "方位が無い（敷地の北"));
  // the method of a fill with the insulation outside does not fit; 外張断熱 takes R × 0.9; 和障子 ΔR 0.18; "other": none
  in = box();
  in.parts[0].placement = "outside";
  p = envelopePerformanceOf(in, 6);
  EXPECT_TRUE(has(p.ua.missing, "充填断熱の行なのに、断熱が外張り"));
  in.parts[0].method = "outside";
  in.parts[4].shading = "shoji";
  in.parts[6].method = "other";
  p = envelopePerformanceOf(in, 6);
  EXPECT_NEAR(rowNamed(p, "wall N").u, 1.0 / (0.22 + 0.9 * 0.105 / 0.038), 1e-12);
  EXPECT_NEAR(rowNamed(p, "S1").u, 0.5 * 2.33 + 0.5 / (1 / 2.33 + 0.18), 1e-12);
  EXPECT_TRUE(has(p.ua.missing, "工法が「その他」"));
}

namespace {
// The model of the 段1 tests (lane energy1): GL −500, 1FL 0; 8000 × 6000 walls 3000 high, an inner wall; two south
// windows 1600 × 1200; a floor; rooms 玄関 (earth floor) and LDK; 6 地域, north 0.
struct EnvelopeModel : testing::Test {
  Modeler modeler;
  CommandApi api{modeler};
  std::string south, slab, entrance, ldk;
  json walls;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    south = walls[0];
    ok("create_wall", {{"points", {{2000, 0}, {2000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    entrance = ok("create_room", {{"at", {1000, 3000}}, {"name", "玄関"}})["id"];
    ldk = ok("create_room", {{"at", {5000, 3000}}, {"name", "LDK"}})["id"];
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  }
  void fill() {
    ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
    ok("set_opening_performance", {{"host", south}, {"u_value", 2.33}, {"solar_gain", 0.40}, {"source", "架空のカタログ"}});
    ok("set_room_finish", {{"id", entrance}, {"floor_offset", -180}});
  }
  std::map<std::string, std::string> stage9() {
    std::map<std::string, std::string> out;
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array())) out[r["item"]] = r["state"];
    return out;
  }
};
}  // namespace

// From the model: 未評価 with what is missing until the inputs are in; then UA from the rows of envelope_inputs, the
// same as Σ A·U·H / A_env worked out here again from the AI's rows; the stage 9 row, table 19 and its rows to the parts.
TEST_F(EnvelopeModel, FromTheModelToTheStageNineRowAndTheTable) {
  json p = ok("envelope_performance");
  EXPECT_EQ(p["ua"]["status"], "not_evaluated");
  EXPECT_FALSE(p["ua"]["missing"].empty());
  EXPECT_EQ(stage9()["外皮の参考計算（UA・ηAC）"], "未評価");
  fill();
  // lane lawsafe1 E4: UA of a house with no roof is not evaluated
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}})["id"];
  ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.020},
                     {"placement", "fill"}, {"source", "架空のカタログ"}});
  p = ok("envelope_performance");
  ASSERT_EQ(p["ua"]["status"], "meets") << p.dump(1);
  // again from the rows the AI reads: Σ q, A_env, UA rounded up
  double q = 0, area = 0;
  for (const json& r : p["rows"]) {
    area += r["area_m2"].get<double>();
    ASSERT_TRUE(r["heat_evaluated"].get<bool>()) << r.dump();
    if (r["part"] == "earth_floor") {
      EXPECT_DOUBLE_EQ(r["psi"].get<double>(), 0.99);  // 320 mm over GL: 表13
      // docs/lanes/energy3.md: the outer sides H 1.0, the side to the LDK's 床裏 its own row with H 0.7
      EXPECT_DOUBLE_EQ(r["h"].get<double>(), r["adjacent"] == "outside" ? 1.0 : 0.7);
      q += r["perimeter_m"].get<double>() * 0.99 * r["h"].get<double>();
    } else {
      q += r["area_m2"].get<double>() * r["u"].get<double>() * r["h"].get<double>();
    }
  }
  EXPECT_NEAR(p["sum_q_w_per_k"].get<double>(), q, 1e-9);
  EXPECT_NEAR(p["a_env_m2"].get<double>(), area, 1e-6);
  EXPECT_DOUBLE_EQ(p["ua"]["value"].get<double>(), std::ceil(q / area * 100 - 1e-9) / 100);
  // ranked by heat loss
  double last = 1e9;
  for (const json& r : p["rows"]) {
    EXPECT_LE(r["q_w_per_k"].get<double>(), last + 1e-12);
    last = r["q_w_per_k"].get<double>();
  }
  EXPECT_EQ(p["rows"][0]["rank"], 1);
  // input_row is the envelope_inputs row of the same part
  const json in = ok("envelope_inputs");
  for (const json& r : p["rows"]) EXPECT_EQ(in["parts"][r["input_row"].get<std::size_t>()]["id"], r["id"]);
  EXPECT_EQ(stage9()["外皮の参考計算（UA・ηAC）"], "参考値");
  // table 19: the results on top, then the parts in the same order; its targets and input rows line up
  const sbr::draw::Table t = scheduleTable(modeler.document(), 19);
  ASSERT_EQ(t.rows.size(), 3 + p["rows"].size());
  EXPECT_EQ(t.rows[0][1], "UA");
  EXPECT_EQ(t.rows[3][0], "1");
  EXPECT_NE(t.notes.front().find("参考値（計算書ではない）"), std::string::npos);
  const auto targets = envelopePerformanceTargets(modeler.document());
  const auto inputRows = envelopePerformanceInputRows(modeler.document());
  ASSERT_EQ(targets.size(), t.rows.size());
  EXPECT_EQ(targets[3], p["rows"][0]["id"].get<std::string>());
  EXPECT_EQ(inputRows[3], p["rows"][0]["input_row"].get<int>());
  EXPECT_NE(tableCsv(t).find("熱の逃げ W/K"), std::string::npos);
  EXPECT_FALSE(ok("export_schedule", {{"replace", true}, {"path", ::testing::TempDir() + "/envelope_performance.dxf"}, {"table", "envelope_performance"}}).is_null());
}

// 仕様基準: no row, nothing in the drawing set; 性能基準: the row and the sheet (after the input tables).
TEST_F(EnvelopeModel, OnlyOnThePerformanceRoute) {
  const auto names = [&] {
    DrawingSetSpec spec;
    spec.sections = false;
    const auto set = drawingSet(modeler.document(), spec);
    EXPECT_TRUE(set) << set.error();
    return set ? set->names : std::vector<std::string>{};
  };
  const auto has = [](const std::vector<std::string>& n, const std::string& w) {
    for (const auto& x : n)
      if (x.find(w) != std::string::npos) return true;
    return false;
  };
  EXPECT_TRUE(stage9().count("外皮の参考計算（UA・ηAC）"));
  EXPECT_TRUE(has(names(), "外皮の参考計算"));
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  EXPECT_FALSE(stage9().count("外皮の参考計算（UA・ηAC）"));
  EXPECT_FALSE(has(names(), "外皮の参考計算"));
}

// A window under an eave: f from 付録B.4 with the y1・y2・z the input table took from the shape.
TEST_F(EnvelopeModel, OverhangFromTheShape) {
  fill();
  ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}});
  const json in = ok("envelope_inputs");
  json win;
  for (const json& r : in["parts"])
    if (r["part"] == "window" && r.contains("z_mm")) win = r;
  ASSERT_FALSE(win.is_null()) << in.dump();
  const double y1 = win["y1_mm"], y2 = win["y2_mm"], z = win["z_mm"];
  const json p = ok("envelope_performance");
  for (const json& r : p["rows"])
    if (r["part"] == "window" && r["index"] == win["index"]) {
      EXPECT_NEAR(r["eta_c"].get<double>(), overhangFactor(false, "S", 6, y1, y2, z) * 0.40, 1e-9) << r.dump();
      EXPECT_NEAR(r["eta_h"].get<double>(), overhangFactor(true, "S", 6, y1, y2, z) * 0.40, 1e-9);
      EXPECT_NE(r["eta_basis"].get<std::string>().find("付録B.4"), std::string::npos);
    }
}
