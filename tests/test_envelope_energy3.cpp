// docs/lanes/energy3.md (lane energy3): A3-2 段2 の続き and 段4. The parts that left UA 未評価: the earth floor's top from
// a mat foundation's slab, the 基礎壁 (第三節 §6.2 → §5.1.2, worked out by hand here), 基礎断熱 for the whole house, the
// walls' levels of 第二節 付録A 表1 (床レベル・基礎天端・天井高さ), an upper floor over the outside air; and the 省エネ適判's
// documents (施行規則 第3条) held up, with the 機器表's 位置・制御方法.
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using namespace sbr::doc;

namespace {
// GL −500, 1FL 0, 2FL 3000. Walls 8000 × 6000, 3000 high from 0, an inner wall at x 2000: 浴室 (west, 2000 × 6000) and
// LDK. A mat foundation drawn as boxes: its slab (top −300, 200 over GL) and a stem (top −100), the stem 150 wide (the
// foundation's inputs). 6 地域, north 0, 性能基準.
struct Energy3Model : testing::Test {
  Modeler modeler;
  CommandApi api{modeler};
  std::string south, bath, ldk, stem, mat;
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
    bath = ok("create_room", {{"at", {1000, 3000}}, {"name", "浴室"}})["id"];
    ldk = ok("create_room", {{"at", {5000, 3000}}, {"name", "LDK"}})["id"];
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
  }
  // The mat foundation (boxes with the foundation's kinds; the stem's width in its root's inputs).
  void foundation() {
    const std::string root = ok("create_box", {{"origin", {20000, 20000, 0}}, {"width", 10}, {"depth", 10}, {"height", 10}})["id"];
    mat = ok("create_box", {{"origin", {0, 0, -450}}, {"width", 8000}, {"depth", 6000}, {"height", 150}})["id"];
    stem = ok("create_box", {{"origin", {-75, -75, -450}}, {"width", 150}, {"depth", 6150}, {"height", 350}})["id"];
    ASSERT_TRUE(modeler.setAttributeValues("kind", {{mat, "foundation_slab"}, {stem, "foundation_stem"}}));
    ASSERT_TRUE(modeler.setAttributeValues("foundation_owner", {{mat, root}, {stem, root}}));
    ASSERT_TRUE(modeler.setAttributeValues("foundation_plan", {{root, json{{"inputs", {{"stem_width", 150}}}}.dump()}}));
  }
  // 床断熱: the floor tool's floor with its insulation and 工法.
  std::string floor() {
    const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    ok("set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
    return slab;
  }
  // Lane lawsafe1 E4: a roof with its insulation: UA of a house with no roof is not evaluated.
  void insulatedRoof() {
    const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}}})["id"];
    ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.020},
                       {"placement", "fill"}, {"source", "架空のカタログ"}});
  }
  static std::vector<json> parts(const json& in, const std::string& part) {
    std::vector<json> out;
    for (const json& p : in["parts"])
      if (p["part"] == part) out.push_back(p);
    return out;
  }
  std::map<std::string, std::string> stage9() {
    std::map<std::string, std::string> out;
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array())) out[r["item"]] = r["state"];
    return out;
  }
};
}  // namespace

// 床断熱 with the bath's earth floor: its top from the mat's slab (no 床の高さ given), and the 基礎壁 along its perimeter by
// direction, from the slab top (higher than GL) to the stem's top: 200 high. U by hand (§5.1.2, 表3.1 外壁 0.11 + 0.04,
// コンクリート 150 ÷ 1.6): bare 1 ÷ 0.24375 = 4.10256; with 50 mm λ 0.028 (R 1.78571) 0.492740.
TEST_F(Energy3Model, EarthFloorTopFromTheSlabAndTheFoundationWalls) {
  floor();
  json in = ok("envelope_inputs");
  json earth = parts(in, "earth_floor").at(0);
  EXPECT_NE(earth["missing"].dump().find("土間の高さ"), std::string::npos);  // no foundation yet, no 床の高さ: unknown
  EXPECT_TRUE(parts(in, "foundation_wall").empty());
  foundation();
  in = ok("envelope_inputs");
  earth = parts(in, "earth_floor").at(0);
  EXPECT_DOUBLE_EQ(earth["height_over_ground_mm"].get<double>(), 200.0);
  EXPECT_NE(earth["earth_top_basis"].get<std::string>().find("べた基礎の耐圧盤"), std::string::npos);
  EXPECT_EQ(in["foundation"]["scope"], "earth");  // the stems carry no insulation
  // the bath's side to the LDK's 床裏 (x 2000, 6 m): its own row, 外気に通じる床裏, area 0 (research-energy2 §10-1)
  const std::vector<json> earths = parts(in, "earth_floor");
  ASSERT_EQ(earths.size(), 2u) << in.dump(1);
  EXPECT_EQ(earths[1]["adjacent"], "close");
  EXPECT_NEAR(earths[1]["perimeter_m"].get<double>(), 6.0, 0.05);
  EXPECT_DOUBLE_EQ(earths[1]["area_m2"].get<double>(), 0.0);
  EXPECT_NEAR(earths[0]["perimeter_m"].get<double>(), 10.0, 0.05);
  std::map<std::string, json> byDirection;
  for (const json& w : parts(in, "foundation_wall")) byDirection[w["direction"]] = w;
  ASSERT_EQ(byDirection.size(), 3u) << in.dump(1);  // W 6000, S 2000, N 2000 along the outer walls
  EXPECT_NEAR(byDirection["W"]["length_m"].get<double>(), 6.0, 0.05);
  EXPECT_NEAR(byDirection["S"]["length_m"].get<double>(), 2.0, 0.05);
  EXPECT_DOUBLE_EQ(byDirection["W"]["height_mm"].get<double>(), 200.0);
  EXPECT_NEAR(byDirection["W"]["area_m2"].get<double>(), 1.2, 0.011);
  EXPECT_DOUBLE_EQ(byDirection["W"]["concrete_mm"].get<double>(), 150.0);
  EXPECT_EQ(byDirection["W"]["id"], stem);

  insulatedRoof();
  json p = ok("envelope_performance");
  ASSERT_EQ(p["ua"]["status"], "meets") << p.dump(1);
  const auto rowOf = [&](const json& perf, const std::string& part, const std::string& direction) {
    for (const json& r : perf["rows"])
      if (r["part"] == part && r["direction"] == direction) return r;
    return json();
  };
  json w = rowOf(p, "foundation_wall", "W");
  ASSERT_FALSE(w.is_null());
  for (const json& r : p["rows"])
    if (r["part"] == "earth_floor") EXPECT_DOUBLE_EQ(r["h"].get<double>(), r["adjacent"] == "outside" ? 1.0 : 0.7);
  EXPECT_NEAR(w["u"].get<double>(), 1.0 / (0.15 + 0.15 / 1.6), 1e-9);
  EXPECT_DOUBLE_EQ(w["h"].get<double>(), 1.0);
  EXPECT_NE(w["u_basis"].get<std::string>().find("断熱が無いとして"), std::string::npos);
  EXPECT_NEAR(w["eta_c"].get<double>(), 0.034 * w["u"].get<double>(), 1e-12);  // 外気: ν applies
  const double before = p["ua"]["raw"].get<double>();
  // the stems' insulation (set_insulation on the stem)
  ok("set_insulation", {{"ids", {stem}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 50}, {"conductivity", 0.028},
                        {"placement", "outside"}, {"source", "架空のカタログ"}});
  p = ok("envelope_performance");
  w = rowOf(p, "foundation_wall", "W");
  EXPECT_NEAR(w["u"].get<double>(), 1.0 / (0.15 + 0.09375 + 0.05 / 0.028), 1e-9);
  EXPECT_NEAR(w["u"].get<double>(), 0.492740, 1e-6);
  EXPECT_LT(p["ua"]["raw"].get<double>(), before);
  // Σq again from the rows (the 基礎壁 in A_env, the earth floor by its perimeter)
  double q = 0, area = 0;
  for (const json& r : p["rows"]) {
    area += r["area_m2"].get<double>();
    q += r["part"] == "earth_floor" ? r["perimeter_m"].get<double>() * r["psi"].get<double>() * r["h"].get<double>()
                                    : r["area_m2"].get<double>() * r["u"].get<double>() * r["h"].get<double>();
  }
  EXPECT_NEAR(p["sum_q_w_per_k"].get<double>(), q, 1e-9);
  EXPECT_NEAR(p["a_env_m2"].get<double>(), area, 1e-6);
  // the stems with insulation and an insulated floor: still 床断熱 (earth floors only)
  EXPECT_EQ(ok("envelope_inputs")["foundation"]["scope"], "earth");
  // table 17 shows the 基礎壁 with its length and height
  const sbr::draw::Table t = scheduleTable(modeler.document(), 17);
  bool shown = false;
  for (const auto& row : t.rows)
    if (row[0] == "基礎壁" && row[10].find("高さ 200 mm") != std::string::npos) shown = true;
  EXPECT_TRUE(shown);
}

// 基礎断熱 (the stems insulated, no insulated floor): the lowest floor is inside (no floor rows), every room of the 1st
// floor is an earth floor, the walls start at the foundation's top (−100: +100 on the 3000 of the shape), the 基礎壁 run
// round the house. Given back as "earth", the floor row comes back.
TEST_F(Energy3Model, WholeHouseFoundationInsulation) {
  foundation();
  const double southArea = [&] {
    const json all = ok("envelope_inputs");
    for (const json& p : all["parts"])
      if (p["id"] == south && p["part"] == "wall") return p["area_m2"].get<double>();
    return -1.0;
  }();
  ok("set_insulation", {{"ids", {stem}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 50}, {"conductivity", 0.028},
                        {"placement", "inside"}, {"source", "架空のカタログ"}});
  json in = ok("envelope_inputs");
  EXPECT_EQ(in["foundation"]["scope"], "whole");
  EXPECT_FALSE(in["foundation"]["scope_given"].get<bool>());
  EXPECT_TRUE(parts(in, "floor").empty()) << in.dump(1);
  EXPECT_EQ(parts(in, "earth_floor").size(), 2u);  // both rooms, no 床裏 sides (the floor is inside)
  for (const json& e : parts(in, "earth_floor")) EXPECT_EQ(e["adjacent"], "outside");
  double around = 0;
  for (const json& w : parts(in, "foundation_wall")) around += w["length_m"].get<double>();
  EXPECT_NEAR(around, 28.0, 0.1);
  for (const json& p : in["parts"])
    if (p["id"] == south && p["part"] == "wall") {
      EXPECT_NEAR(p["area_m2"].get<double>(), southArea + 8.0 * 0.1, 0.02);  // 8 m × 100 mm more
      EXPECT_NE(p["height_basis"].get<std::string>().find("基礎天端"), std::string::npos);
    }
  insulatedRoof();
  const json p = ok("envelope_performance");
  EXPECT_EQ(p["ua"]["status"], "meets") << p.dump(1);
  // the row of the stem says the scope, and the person turns it to 土間床等の所だけ
  EXPECT_EQ(envelopeObjectInput(modeler.document(), stem).foundationGuess, "whole");
  ok("set_envelope_inputs", {{"items", {{{"id", stem}, {"foundation", "earth"}}}}});
  in = ok("envelope_inputs");
  EXPECT_EQ(in["foundation"]["scope"], "earth");
  EXPECT_TRUE(in["foundation"]["scope_given"].get<bool>());
  EXPECT_FALSE(parts(in, "floor").empty());
  // refused as a whole: a wrong value, or the scope on a wall
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", stem}, {"foundation", "half"}}}}}).value("ok", true));
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", south}, {"foundation", "whole"}}}}}).value("ok", true));
}

// 天井断熱: the wall is measured up to the insulated ceiling's height (付録A 表1 天井高さレベル), not the shape's 3000.
TEST_F(Energy3Model, WallsUpToTheInsulatedCeiling) {
  floor();
  const auto wallArea = [&] {
    const json all = ok("envelope_inputs");
    for (const json& p : all["parts"])
      if (p["id"] == south && p["part"] == "wall") return p;
    return json();
  };
  const double before = wallArea()["area_m2"].get<double>();
  EXPECT_NEAR(before, 8.0 * 3.0, 0.3);
  ok("set_room_finish", {{"id", ldk}, {"ceiling_height", 2400}});
  ok("set_room_finish", {{"id", bath}, {"ceiling_height", 2400}});
  const json made = ok("make_ceilings", {{"rooms", {ldk, bath}}});
  std::vector<std::string> ceilings;
  for (const auto& o : modeler.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "ceiling") ceilings.push_back(o.id);
  ASSERT_FALSE(ceilings.empty()) << made.dump();
  ok("set_insulation", {{"ids", ceilings}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 155}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "架空のカタログ"}, {"position", "ceiling"}});
  const json after = wallArea();
  EXPECT_NEAR(after["area_m2"].get<double>(), before - 8.0 * 0.6, 0.05) << after.dump();
  EXPECT_NE(after["height_basis"].get<std::string>().find("天井断熱"), std::string::npos);
}

// An upper room over no lower room: its floor is over the outside air (8000 × 2000 of 2F past the 1st floor).
TEST_F(Energy3Model, UpperFloorOverTheOutside) {
  floor();
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 8000}, {0, 8000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}, {"base", 3000}});
  ok("create_room", {{"at", {4000, 4000}}, {"name", "寝室"}, {"base", 3000}});
  json in = ok("envelope_inputs");
  json over;
  for (const json& p : parts(in, "floor"))
    if (p["adjacent"] == "outside") over = p;
  ASSERT_FALSE(over.is_null()) << in.dump(1);
  EXPECT_NEAR(over["area_m2"].get<double>(), 16.0, 0.05);
  EXPECT_NE(over["missing"].dump().find("下が外気"), std::string::npos);
  EXPECT_EQ(ok("envelope_performance")["ua"]["status"], "not_evaluated");
  // the floor tool's floor there with its insulation: worked out over the air (Rse 0.04, H 1.0)
  const std::string slab2 = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 8000}, {0, 8000}}}, {"top", 3000}, {"thickness", 200}})["id"];
  ok("set_insulation", {{"ids", {slab2}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 100},
                        {"conductivity", 0.028}, {"placement", "fill"}, {"source", "架空のカタログ"}});
  ok("set_envelope_inputs", {{"items", {{{"id", slab2}, {"method", "rigid"}}}}});
  EXPECT_EQ(envelopeObjectInput(modeler.document(), slab2).adjacentGuess, "outside");
  const json p = ok("envelope_performance");
  json row;
  for (const json& r : p["rows"])
    if (r["id"] == slab2) row = r;
  ASSERT_FALSE(row.is_null()) << p.dump(1);
  EXPECT_DOUBLE_EQ(row["h"].get<double>(), 1.0);
  EXPECT_NEAR(row["area_m2"].get<double>(), 16.0, 0.05);
  EXPECT_NE(row["u_basis"].get<std::string>().find("Rse 0.04"), std::string::npos);
}

// A row not worked out says what to give and with which command.
TEST_F(Energy3Model, EveryMissingRowSaysHowToFillIt) {
  const json p = ok("envelope_performance");
  int withFix = 0;
  for (const json& r : p["rows"])
    if (!r["heat_missing"].empty() || !r["solar_missing"].empty()) {
      ASSERT_TRUE(r.contains("fix")) << r.dump();
      EXPECT_FALSE(r["fix"].empty()) << r.dump();
      ++withFix;
    }
  EXPECT_GT(withFix, 0);
}

// 段4: the 省エネ適判's documents. The 機器表 needs 位置・制御方法 (表（は）); given, its rows are 明示あり; the stage 9 row
// only on the 性能基準; the 機器表's columns only then (or once given), so the 仕様基準's sheets stay as they were.
TEST_F(Energy3Model, EnergyDocumentsAndTheEquipmentTable) {
  json r = ok("energy_document_review");
  EXPECT_TRUE(r["required"].get<bool>());
  EXPECT_TRUE(r["drawing_set_checked"].get<bool>());
  const auto rowOf = [](const json& review, const std::string& document, const std::string& head) {
    for (const json& x : review["rows"])
      if (x["document"] == document && x["matter"].get<std::string>().rfind(head, 0) == 0) return x;
    return json();
  };
  EXPECT_EQ(rowOf(r, "機器表", "空気調和設備")["state"], "missing");
  EXPECT_EQ(rowOf(r, "機器表", "節湯器具")["state"], "if_used");
  EXPECT_EQ(rowOf(r, "設計内容説明書", "")["state"], "outside");
  EXPECT_EQ(rowOf(r, "各階平面図", "縮尺及び方位")["state"], "shown");
  EXPECT_EQ(stage9()["省エネ適判の図書（規則第3条）"], "未入力");
  ok("set_equipment", {{"items", {{{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"value", "区分（い）"}},
                                  {{"kind", "ventilation"}, {"name", "第三種換気"}, {"value", "比消費電力 0.1"}},
                                  {{"kind", "hot_water"}, {"name", "ヒートポンプ給湯機"}, {"value", "JIS効率 3.8"}},
                                  {{"kind", "lighting"}, {"name", "LED"}, {"value", "全て LED"}}}}});
  r = ok("energy_document_review");
  json ac = rowOf(r, "機器表", "空気調和設備");
  EXPECT_EQ(ac["state"], "missing");
  EXPECT_NE(ac["fix"].get<std::string>().find("位置"), std::string::npos);
  EXPECT_NE(ac["fix"].get<std::string>().find("制御方法"), std::string::npos);
  EXPECT_EQ(ac["command"], "set_equipment");
  // the 機器表 has the columns on the 性能基準, 未入力 until given
  sbr::draw::Table t = equipmentTable(modeler.document());
  ASSERT_EQ(t.headers.size(), 7u);
  EXPECT_EQ(t.headers[3], "位置");
  EXPECT_EQ(t.rows[0][4], "未入力");
  ok("set_equipment", {{"items", {{{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"value", "区分（い）"}, {"location", "LDK 壁付け"}, {"control", "リモコン（温度・時間）"}},
                                  {{"kind", "ventilation"}, {"name", "第三種換気"}, {"value", "比消費電力 0.1"}, {"location", "浴室 天井"}, {"control", "24時間連続運転"}},
                                  {{"kind", "hot_water"}, {"name", "ヒートポンプ給湯機"}, {"value", "JIS効率 3.8"}, {"location", "屋外 北側"}, {"control", "リモコン"}},
                                  {{"kind", "lighting"}, {"name", "LED"}, {"value", "全て LED"}, {"location", "各室 天井"}, {"control", "壁スイッチ"}}}}});
  const json listed = ok("list_equipment");
  EXPECT_EQ(listed["items"][0]["location"], "LDK 壁付け");
  EXPECT_EQ(listed["items"][1]["control"], "24時間連続運転");
  r = ok("energy_document_review");
  for (const char* head : {"空気調和設備", "空気調和設備以外の機械換気設備", "照明設備", "給湯器"})
    EXPECT_EQ(rowOf(r, "機器表", head)["state"], "shown") << head;
  EXPECT_EQ(rowOf(r, "配置図", "エネルギー消費性能確保設備の位置")["state"], "shown");
  t = equipmentTable(modeler.document());
  EXPECT_EQ(t.rows[0][3], "LDK 壁付け");
  EXPECT_EQ(t.rows[0][4], "リモコン（温度・時間）");
  // a wrong kind or a line break: refused, nothing changes
  EXPECT_FALSE(call("set_equipment", {{"items", {{{"kind", "heating_cooling"}, {"name", "x"}, {"control", "a\nb"}}}}}).value("ok", true));
  EXPECT_EQ(ok("list_equipment")["items"].size(), 4u);
  ok("set_equipment", {{"items", {{{"kind", "water_saving"}, {"name", "節湯水栓"}, {"location", "台所・洗面"}}}}});
  EXPECT_EQ(rowOf(ok("energy_document_review"), "機器表", "節湯器具")["state"], "shown");
  // 仕様基準: no stage 9 row, the review says no 適判 is needed. Lane energydoc: the 機器表 keeps 位置・制御方法 (規則第1条の3
  // 表二（八十五の二）asks the 仕様基準's 機器表 for them too), 「未入力」 when not given.
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  EXPECT_FALSE(stage9().count("省エネ適判の図書（規則第3条）"));
  EXPECT_FALSE(ok("energy_document_review")["required"].get<bool>());
  ok("set_equipment", {{"items", {{{"kind", "heating_cooling"}, {"name", "ルームエアコン"}}}}});
  EXPECT_EQ(equipmentTable(modeler.document()).headers.size(), 7u);
  EXPECT_EQ(equipmentTable(modeler.document()).rows.at(0).at(4), "未入力");
}
