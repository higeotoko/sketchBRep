// Lane permitread2 (docs/lanes/permitread2.md): what was found reading the examples' 提出用 sheets one by one as a plan examiner
// does, each on a house of the test's own.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <cstdio>
#include <optional>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"
#include "ExampleHouse.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct PermitRead2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A house of 8 x 5 m on a site of 14 x 13 m, GL at 0, the ground 65 mm under it at every point.
  void house(const std::string& zone, const std::string& district, double tall = 3000) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"base", 600}, {"height", tall}});
    const std::string site = ok("create_polygon", {{"points", {{-3000, -4000, 0}, {11000, -4000, 0}, {11000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    ok("set_site_height_conditions", {{"zone", zone}, {"district", district}, {"source", "架空の都市計画図"}});
    const std::string contact = ok("create_polygon", {{"points", {{0, 0, 0}, {8000, 0, 0}, {8000, 5000, 0}, {0, 5000, 0}}}})["id"];
    ok("set_site_ground", {{"outline", contact}, {"datum", "道路の中心"}, {"source", "架空の測量図"}, {"datum_z", -265},
                           {"samples", {{0, 0, 200}, {8000, 0, 200}, {8000, 5000, 200}, {0, 5000, 200}}}});
  }
  void study(double ground, bool district) {
    ok("set_height_study", {{"ground_z", ground}, {"north_rise_m", 5}, {"district", district}, {"single_north_road", false},
                            {"boundaries", {{{11000, 9000, 0}, {-3000, 9000, 0}}}}});
  }
  // The words of the sheets whose name has `part`, the notes' line breaks (and their indents) taken out.
  std::string sheet(const std::string& part) {
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(set) << set.error();
    std::string out;
    if (set)
      for (std::size_t i = 0; i < set->names.size(); ++i)
        if (has(set->names[i], part))
        {
          for (const auto& item : set->sheets[i].items) out += item.text;
          // Lane plainelev1: the elevations, the sections and the 矩計図 do not print what is to be looked at; it is kept with the sheet
          // and told by check_drawing_set (left_off_sheet).
          for (const auto& aside : set->sheets[i].asideNotes) out += aside;
        }
    for (const char* space : {" ", "　", "\n"})
      for (std::size_t at = 0; (at = out.find(space, at)) != std::string::npos;) out.erase(at, std::string(space).size());
    return out;
  }
};
}  // namespace

// 例題H: 法55条's 10 m stood on the study's ground (z 0) while the building's height beside it is from the 平均地盤面 (z -65).
TEST_F(PermitRead2, TheAbsoluteHeightIsFromTheAverageGround) {
  house("low_1", "none");
  ok("set_project_outline", {{"items", {{"height_limit", "10"}}}});
  study(0, false);
  draw::ViewSpec view = draw::sectionView(gp_Pnt(4000, 2500, 0), gp_Dir(1, 0, 0));
  appendLowRiseHeightEnvelope(m.document(), view);
  ASSERT_EQ(view.heightEnvelope.size(), 1u);
  EXPECT_NEAR(view.heightEnvelope[0].a.Y(), 9935, 1e-6);
}

// 例題H: the limits of the study, 65 mm on the light side, on the section and the site plan without a word (the check alone said it).
TEST_F(PermitRead2, AStudyFromAnotherGroundSaysSoOnTheSheets) {
  house("low_1", "yokohama_1");
  study(0, true);
  // Lane siteplan1: the study's point and its ground are on the 計画概要's row, no more on the 配置図.
  for (const char* title : {"B-B 断面図", "計画概要"}) {
    EXPECT_TRUE(has(sheet(title), "平均地盤面より65mm高い")) << title << ": " << sheet(title);
    EXPECT_TRUE(has(sheet(title), "要確認")) << title;
  }
  study(-65, true);
  for (const char* title : {"B-B 断面図", "計画概要"}) EXPECT_FALSE(has(sheet(title), "平均地盤面より65mm")) << title;
}

// Every example (規則第1条の3 表二（一）「基礎・地盤説明書」：基礎の底部に作用する荷重の数値及びその算出方法、木ぐい及び常水面の位置): the
// sheet had no row of either, given or not.
TEST_F(PermitRead2, TheFoundationSheetHasTheLoadUnderTheFoundation) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 561}}}}});
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                          {"expected_revision", m.history().revision()}});
  ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", made.at("frame")}, {"top_z", 400}}}, {"preview", false},
                             {"expected_revision", m.history().revision()}});
  std::string text = sheet("基礎・地盤説明書");
  EXPECT_TRUE(has(text, "基礎の底部に作用する荷重")) << text;
  EXPECT_TRUE(has(text, "未入力：基礎より上の建物の重さ")) << text;
  EXPECT_TRUE(has(text, "木ぐい・常水面の位置")) << text;
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", "架空の調査"}});
  ok("set_ground_stress", {{"loads", {{"building_long_kn", 200}, {"foundation_kn", 120}, {"source", "架空の荷重の計算書"}}}});
  text = sheet("基礎・地盤説明書");
  EXPECT_TRUE(has(text, "320kN÷")) << text;
  EXPECT_TRUE(has(text, "架空の荷重の計算書")) << text;
  // 「支持地盤の種別及び位置」 (例題F・J・K・N: the kind alone).
  EXPECT_FALSE(has(text, "支持地盤の位置")) << text;  // (no soil given: its own row says 未入力)
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"soil", "関東ローム"}, {"source", "架空の調査"}});
  EXPECT_TRUE(has(sheet("基礎・地盤説明書"), "支持地盤の位置未入力")) << text;
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"soil", "砂質地盤（GL－0.5 m）"}, {"source", "架空の調査"}});
  EXPECT_TRUE(has(sheet("基礎・地盤説明書"), "支持地盤の位置砂質地盤（GL－0.5m）")) << text;
}

// 例題E・F・N (規則第1条の3 表二（二十八）「各部分の高さの限度」): the sections told the road slant and the 高度地区 and had not a
// word of 法56条1項二号 (隣地) and 三号 (北側), which the zone has.
TEST_F(PermitRead2, TheSectionSaysTheSlantsItDoesNotDraw) {
  const auto study = [&](const json& more) {
    json args = {{"ground_z", -65}, {"district", true}, {"single_north_road", false}, {"boundaries", {{{11000, 9000, 0}, {-3000, 9000, 0}}}}};
    args.update(more);
    ok("set_height_study", args);
  };
  house("mid_high_1", "yokohama_3", 6000);
  study(json::object());
  std::string text = sheet("B-B 断面図");
  EXPECT_TRUE(has(text, "隣地斜線（法56条1項二号）：最高の高さ6.665m≦立上り20m")) << text;
  EXPECT_TRUE(has(text, "北側斜線（同三号）：最高の高さ6.665m≦立上り10m")) << text;
  // One of them in the study: drawn and told there, not here.
  study({{"north_rise_m", 10}});
  text = sheet("B-B 断面図");
  EXPECT_FALSE(has(text, "北側斜線（同三号）")) << text;
  // A low-rise zone has no 隣地斜線; its 北側斜線 is over the 高度地区's stricter slant.
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "yokohama_1"}, {"source", "架空の都市計画図"}});
  study(json::object());
  text = sheet("B-B 断面図");
  EXPECT_TRUE(has(text, "隣地斜線（法56条1項二号）：この用途地域には無し")) << text;
  EXPECT_TRUE(has(text, "北側斜線（同三号、立上り5m・勾配1.25）：高度地区の北側の斜線の方がどこでも低い")) << text;
  // No study of it and nothing stricter: not given, said so.
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"height_limit", "10"}}}});
  ok("set_height_study", {{"ground_z", -65}, {"road", {{"edge_z", 5000}, {"slope", 1.25}, {"width_m", 4}, {"distance_m", 20}}}});
  text = sheet("B-B 断面図");
  EXPECT_TRUE(has(text, "北側斜線（同三号、立上り5m・勾配1.25）：高さの検討に未入力")) << text;
}

// 例題J・K: 「ほかの限度…一番低い所の高さ：北側斜線 +28,250」, the height only where it is under the other limits (past the road
// slant's reach), read as the 北側斜線's own lowest (12.5 m at the site's north).
TEST_F(PermitRead2, AHeightOfALimitThatRulesOnlyFarOffSaysSo) {
  house("low_1", "none");
  ok("set_project_outline", {{"items", {{"height_limit", "10"}}}});
  study(-65, false);
  const draw::ViewSpec at = draw::sectionView(gp_Pnt(4000, 2500, 0), gp_Dir(1, 0, 0));
  draw::ViewSpec view = at;
  view.heightDims = true;
  view.heightEnvelope = {{gp_Pnt2d(-3000, 4000), gp_Pnt2d(3000, 4000), "道路斜線"}, {gp_Pnt2d(3000, 28250), gp_Pnt2d(4000, 29000), "北側斜線"}};
  const auto made = draw::makeView(m.document(), view);
  ASSERT_TRUE(made) << made.error();
  std::string text;
  for (const auto& n : made->calculationNotes) text += n + "\n";
  EXPECT_TRUE(has(text, "北側斜線（ほかの制限より低くなる所だけで +28,515 から）")) << text;
}

// 施行令第28条: a 便所 with neither a window nor a fan, and not a word of it on the sheets (the work screen alone said it).
TEST_F(PermitRead2, AToiletWithoutAWindowIsToldOnTheDaylightTable) {
  house("low_1", "none");
  const std::string wall = ok("create_wall", {{"points", {{2000, 0}, {2000, 2500}, {0, 2500}}}, {"thickness", 120}, {"base", 600}, {"height", 2400}})["ids"][0];
  ok("create_room", {{"at", {1000, 1000}}, {"base", 600}, {"name", "便所"}});
  const std::string living = ok("create_room", {{"at", {5000, 2500}}, {"base", 600}, {"name", "居間"}})["id"];
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}});
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {1000, 2300, 600}}});
  std::string text = sheet("採光・換気計算表");
  EXPECT_TRUE(has(text, "要確認：便所")) << text;
  EXPECT_TRUE(has(text, "直接外気に接する窓がありません（施行令第28条）。換気扇もありません")) << text;
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {1000, 1200, 2700}}, {"airflow", {-1, 0}}});
  text = sheet("採光・換気計算表");
  EXPECT_TRUE(has(text, "換気扇1か所")) << text;
}

// 例題J・K: 「記載のある図書」 of the air conditioners and the lights named the 各階平面図, which draws neither.
TEST_F(PermitRead2, TheEnergyStatementNamesTheSheetTheLightsAreOn) {
  house("low_1", "none");
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
  const auto t = energyDesignStatement(m.document());
  int lights = 0, air = 0, fans = 0;
  for (const auto& r : t.rows) {
    if (r.size() < 6) continue;
    const bool light = r[1].rfind("照明設備", 0) == 0, cooler = r[1] == "暖房設備" || r[1] == "冷房設備", fan = r[1] == "換気設備";
    lights += light, air += cooler, fans += fan;
    if (light || cooler) {
      EXPECT_FALSE(has(r[5], "平面図")) << r[1] << r[5];
    }
    if (fan) {
      EXPECT_TRUE(has(r[5], "各階平面図")) << r[5];  // (its fans and inlets are on them)
    }
  }
  EXPECT_EQ(lights, 1);
  EXPECT_EQ(air, 2);
  EXPECT_EQ(fans, 1);
}

// 例題K: 「18.22㎡×19.0cm/㎡÷100=3.47m」, which comes to 3.46: the factor is written as the wall table has it, to 2 decimals.
TEST_F(PermitRead2, TheSidePartsFormulaComesToItsOwnResult) {
  const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                   {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 72.88}, {"weight_kn", 141.6}, {"wind_x_m2", 30}, {"wind_y_m2", 6},
                                {"walls_complete", true}, {"plan", {{"x", {0, 9110}}, {"y", {0, 8000}}}}}}},
                   {"walls", {{{"id", "a"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {2000, 0}},
                               {"height_mm", 2700}, {"verified", true}}}}};
  ok("set_wall_calculation", {{"inputs", in}});
  const json report = json::parse(*construction::checkWallQuantity(m.document()));
  int read = 0;
  for (const auto& row : report["quarter_balance"])
    for (const auto& s : row["strips"]) {
      const std::string basis = s.value("required_basis", std::string());
      double area = 0, lw = 0, result = 0;
      ASSERT_EQ(std::sscanf(basis.c_str(), "%lfm²×%lfcm/m²÷100=%lfm", &area, &lw, &result), 3) << basis;
      EXPECT_NEAR(lw, s["lw_cm_m2"].get<double>(), 0.005 + 1e-9) << basis;
      ++read;
    }
  EXPECT_EQ(read, 4);
}

// Every example (規則第1条の3 表二（十七）, 法第37条): the concrete and the bars, and no word of the standard they meet.
TEST_F(PermitRead2, TheFoundationSheetHasTheStandardsOfItsMaterials) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 561}}}}});
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                          {"expected_revision", m.history().revision()}});
  const auto foundation = [&](const json& bars) {
    const json f = ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", made.at("frame")}, {"top_z", 400}, {"rebar", bars}}}, {"preview", false},
                                              {"expected_revision", m.history().revision()}});
    const std::string text = sheet("基礎・地盤説明書");
    ok("undo");
    return text;
  };
  json bars = {{"bottom", {{"bar", "D13"}, {"count", 1}}}, {"grade", "SD295"}, {"concrete_fc", 24}, {"source", "架空の構造図"}};
  std::string text = foundation(bars);
  EXPECT_TRUE(has(text, "基礎のコンクリート")) << text;
  EXPECT_TRUE(has(text, "基礎の鉄筋SD295")) << text;
  EXPECT_TRUE(has(text, "適合する日本産業規格未入力")) << text;
  // As a person writes them: read, not put in.
  bars["grade"] = "SD295（JIS G 3112）";
  bars["source"] = "架空の構造図、JIS A 5308 レディーミクストコンクリート";
  text = foundation(bars);
  EXPECT_FALSE(has(text, "適合する日本産業規格未入力")) << text;
  EXPECT_TRUE(has(text, "適合する規格JISG3112")) << text;
  EXPECT_TRUE(has(text, "適合する規格JISA5308")) << text;
}

// 例題J (告示1359号 第2 柱書き): 「外壁で小屋裏と防火上有効に遮る」 on the elevations, and the sections' wall ending under the rafters.
TEST_F(PermitRead2, TheSectionsSayWhatShieldsTheEaves) {
  house("low_1", "none");
  ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}}}, {"kind", "gable"}, {"height", 3600}, {"pitch", 4}, {"eave", 600}});
  ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_mortar"}, {"source", "仕様書"}});
  EXPECT_FALSE(has(sheet("矩計図"), "面戸"));
  ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_shielded"}, {"source", "仕様書"}});
  EXPECT_TRUE(has(sheet("矩計図"), "要確認：軒裏は「外壁で小屋裏・天井裏と防火上有効に遮る」の仕様")) << sheet("矩計図");
}

// 例題E (規則第1条の3 表二（九）「採光に有効な部分の面積及びその算出方法」): every factor 1.00 as a person gave it, and no working.
TEST_F(PermitRead2, AGivenDaylightFactorHasTheModelsWorkingBesideIt) {
  house("low_1", "none");
  ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  const std::string living = ok("create_room", {{"at", {4000, 2500}}, {"base", 600}, {"name", "居間"}})["id"];
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}});
  std::string south;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") {
      const auto b = m.document().worldBounds(o);
      if (b.CornerMax().Y() < 200) south = o.id;
    }
  ASSERT_FALSE(south.empty());
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4000, -60, 2000}}, {"width", 1650}, {"height", 1100}, {"sill", 900},
                        {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_daylight", {{"host", south}, {"factor", 1.0}, {"basis", "架空の根拠"}});
  const std::string text = sheet("採光・換気計算表");
  EXPECT_TRUE(has(text, "から施行令第20条2項の式で出る値以下（安全側）")) << text;
  EXPECT_TRUE(has(text, "1.00（D")) << text;
}

// 例題H: the stem lowered under the 玄関's door told by the door's middle (「X4〜X5」), the door reaching over the bay before it too.
TEST_F(PermitRead2, ALoweredStemIsPlacedFromEndToEnd) {
  constexpr double M = 910;
  ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2400}});
  std::string north;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall" && m.document().worldBounds(o).CornerMin().Y() > 4 * M - 300)
      north = o.id;
  ASSERT_FALSE(north.empty());
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {4.25 * M, 4 * M, 1600}}, {"width", 1250}, {"height", 2000}, {"sill", 0}});
  const auto make = [&](const char* command, json args) {
    args["preview"] = false, args["expected_revision"] = m.history().revision();
    return ok(command, args);
  };
  const std::string id = make("generate_frame", {{"from_walls", true}}).at("frame");
  const json made = make("generate_frame", {{"replace", id}, {"inputs", {{"earth_floors", json::array({{{"x", {3, 6}}, {"y", {3, 4}}}})}}}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == made.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  make("generate_foundation", {{"inputs", {{"frame", id}, {"earth_floors", json::array({{{"outline", {{3 * M, 3 * M}, {6 * M, 3 * M}, {6 * M, 4 * M}, {3 * M, 4 * M}}},
                                                                                        {"top_z", fl - 180}}})}}}});
  std::string text;
  for (const auto& r : foundationGroundStudy(m.document()).rows)
    if (has(r.item, "玄関の戸の下で下げた立上り")) text += r.value + "\n";
  EXPECT_TRUE(has(text, "X4〜X6")) << text;
}

// 例題H (断熱範囲図（2FL） and its B-B section): the roof's × over the open porch under it, the section's 断熱ライン stopping at the wall.
TEST_F(PermitRead2, ThePorchUnderTheRoofIsOutsideTheInsulation) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {0, 3640}, {3640, 3640}, {3640, 5000}, {5460, 5000}, {5460, 0}, {0, 0}}},
                                        {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  const std::string north = walls.at("ids")[1];
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {2730, 3640, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {5460, 0}, {5460, 5000}, {0, 5000}}}, {"kind", "shed"}, {"height", 3300},
                                              {"pitch", 2}, {"fall", {-1, 0}}, {"eave", 450}, {"gable_eave", 400}}).at("id");
  ok("set_insulation", {{"ids", {roof}}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 180}, {"placement", "fill"}, {"source", "架空"}});
  draw::ViewSpec plan = draw::planView(1700.0);
  plan.insulation = true;
  plan.paperScale = 100;
  const auto told = [&] {
    const auto made = draw::makeView(m.document(), plan);
    EXPECT_TRUE(made) << made.error();
    std::string text;
    if (made)
      for (const auto& n : made->calculationNotes) text += n + "\n";
    EXPECT_TRUE(has(text, "屋根の断熱")) << text;
    return has(text, "の上は、断熱の範囲に入りません");
  };
  EXPECT_FALSE(told());
  ok("make_porch", {{"host", north}, {"opening", 1}, {"width", 1820}, {"depth", 1300}, {"steps", 0}});
  EXPECT_TRUE(told());
  // A room over the porch (an upper storey standing out): the roof's insulation is over that room.
  ok("create_slab", {{"outline", {{0, 3640}, {5460, 3640}, {5460, 5000}, {0, 5000}}}, {"thickness", 28}, {"top", 3000}});
  EXPECT_FALSE(told());
}

// 例題E・N: the plan's △ hundreds of mm off the column, 「柱の芯から 92.5」 on the 接合金物の一覧, nothing between them.
TEST_F(PermitRead2, TheAnchorsTriangleIsAMarkNotAPlace) {
  sbr::test::exampleHouse(m, "f");
  const auto told = [&](const json& specs) {
    ok("set_structural_specs", specs);
    auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
    spec.paperScale = 50;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    EXPECT_TRUE(v && v->symbols.count("hold_down_anchor"));
    std::string text;
    if (v)
      for (const auto* words : {&v->calculationNotes, &v->leftOutWords})  // lane plainframe1 (10): the check's list too
        for (const auto& n : *words) text += n + "\n";
    return text;
  };
  const std::string open = told({{"joints", "架空の仕様"}, {"source", "架空の仕様書"}});
  EXPECT_TRUE(has(open, "図の△は柱の脇の目印で、柱からの離れは接合金物の一覧の値。")) << open;
  const std::string given = told({{"hold_down_offset_mm", 100}, {"source", "架空の仕様書"}});
  EXPECT_TRUE(has(given, "図の△は柱の脇の目印で、離れはこの値")) << given;
  EXPECT_FALSE(has(given, "柱からの離れは接合金物の一覧の値")) << given;
}

// 例題K・F: the measure against decay and termites 未入力 on the 使用構造材料一覧表, 入力済み on the 構造詳細図（仕様）.
TEST_F(PermitRead2, TheMaterialsTableHasTheDecayMeasureGiven) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  ok("create_member", {{"section", "TIMBER-105x105"}, {"role", "sill"}, {"start", {0, 0, 500}}, {"end", {3640, 0, 500}}});
  const auto notes = [&] {
    std::string text;
    for (const auto& n : structuralMaterialTable(m.document()).notes) text += n;
    return text;
  };
  EXPECT_TRUE(has(notes(), "含水率・防腐防蟻の空欄は未入力です")) << notes();
  ok("set_structural_specs", {{"decay", "架空の防腐剤を塗布"}, {"source", "架空の仕様書"}});
  EXPECT_TRUE(has(notes(), "構造詳細図（仕様）のとおり（架空の防腐剤を塗布）")) << notes();
  EXPECT_FALSE(has(notes(), "防腐防蟻の空欄は未入力")) << notes();
}
