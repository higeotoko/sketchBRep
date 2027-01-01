// Lane wronganswer1 (docs/lanes/wronganswer1.md, docs/406 その 46): answers that came out wrong or said nothing, each on a small
// model where the code before it gave another one. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawnOnce.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SubmissionControl.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/doc/VicinityMap.h"
#include "sbr/doc/Zoning.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* const kFake = "計算テストの仮の値";
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct WrongAnswer1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json level(const char* name, double z) { return {{"name", name}, {"elevation", z}}; }
  static json value(double v) { return {{"n_m2", v}, {"source", kFake}}; }
  std::string member(const char* role, json a, json b, double width, double depth) {
    json args = {{"role", role}, {"start", a}, {"end", b}, {"section", {{"kind", "rectangle"}, {"width", width}, {"depth", depth}}},
                 {"material_class", std::string(role) == "foundation_beam" ? "concrete" : "timber"}};
    if (std::string(role) != "column") args["anchor"] = {{"across", "center"}, {"up", "top"}};
    return ok("create_member", args).value("id", std::string());
  }
  std::string roof(json outline, double height) {
    const std::string id = ok("create_roof", {{"outline", outline}, {"kind", "shed"}, {"height", height}, {"pitch", 2}, {"eave", 300}}).at("id");
    ok("set_roof_type", {{"ids", {id}}, {"type", "metal_standing_seam"}});
    return id;
  }
  PermitCheck row(int stage, const std::string& item) {
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      if (c.item == item) return c;
    return {};
  }
  void outline(json items) { ok("set_project_outline", {{"items", items}}); }
};
}  // namespace

// ---- 3: the beam under an upper column stands on a 受け金物 that carries less than comes to it.
TEST_F(WrongAnswer1, TheBeamUnderAnUpperColumnKnowsItsHardware) {
  ok("set_levels", {{"levels", {level("GL", 0), level("1FL", 540), level("2FL", 3024)}}});
  for (const double y : {0.0, 1820.0}) {
    member("sill", {-60, y, 540}, {3700, y, 540}, 120, 120);
    member("foundation_beam", {-200, y, 420}, {3840, y, 420}, 150, 500);
    for (const double x : {0.0, 3640.0}) member("column", {x, y, 540}, {x, y, 2760}, 120, 120);
    member("floor_beam", {0, y, 3000}, {3640, y, 3000}, 120, 240);
  }
  const std::string shortOne = member("column", {1820, 0, 540}, {1820, 0, 2560}, 120, 120);
  member("column", {910, 0, 3000}, {910, 0, 5600}, 105, 105);
  const json plan = {{0, 0}, {3640, 0}, {3640, 1820}, {0, 1820}};
  ok("create_slab", {{"outline", plan}, {"top", 3000}, {"thickness", 24}});
  roof(plan, 5600);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", kFake}}}}}});
  ok("set_load_inputs", {{"parts", {{"ceiling", value(200)}, {"floor", value(400)}, {"floor_upper", value(400)}, {"floor_beam_upper", value(100)}}}});
  const auto under = [&](double kn) {
    ok("set_frame_joints", {{"ids", {shortOne}}, {"spec", "beam_seat_hardware"}, {"product", "架空の受け金物 U"}, {"source", kFake}, {"capacity_kn", kn}});
    const json all = ok("check_upper_column_beams").at("beams");
    EXPECT_EQ(all.size(), 1u);
    return all.empty() ? json::object() : all[0];
  };
  const json over = under(0.5);
  EXPECT_EQ(over.value("status", std::string()), "over") << over.dump();
  EXPECT_TRUE(has(over.value("text", std::string()), "受け金物「架空の受け金物 U」")) << over.dump();
  EXPECT_TRUE(has(over.value("fix", std::string()), "受け金物")) << over.dump();
  const json holds = under(50);
  EXPECT_EQ(holds.value("status", std::string()), "within") << holds.dump();
}

// ---- 5: a guard lower than a balcony's is told with its height; a full one is not; none at all is told as before.
TEST_F(WrongAnswer1, ALowGuardAtTheStairsEdgeIsToldWithItsHeight) {
  ASSERT_TRUE(loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_n.sbr"));
  const auto edge = [&] {
    std::string out;
    for (const SiteFit& f : siteFits(m.document()))
      if (f.kind == "stair_edge_open") out += f.text + "\n";
    return out;
  };
  gp_Pnt at;
  for (const SiteFit& f : siteFits(m.document()))
    if (f.kind == "stair_edge_open" && has(f.text, "モデルに無い")) at = f.at;
  ASSERT_GT(at.Z(), 0);
  const std::string none = edge();
  for (const double height : {800.0, 1200.0}) {
    FurnishingInput in;
    in.kind = "guard", in.position = at, in.front = gp_Dir(0, -1, 0), in.height = height, in.width = 1800;
    const auto made = placeFurnishing(m, in);
    ASSERT_TRUE(made) << made.error();
    EXPECT_NE(edge(), none);
    EXPECT_EQ(has(edge(), "800 mm：落ちるのを止めるのに足りるか確かめる"), height < 1000) << edge();
    ok("delete", {{"ids", {*made}}});
  }
}

// ---- 6: a line goes along with its wall: the bearing wall across it, set from that line, is as long as its brace.
TEST_F(WrongAnswer1, TheWallAcrossAMovedLineIsMeasuredToIt) {
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl1 = 0, fl2 = 0;
  for (const auto& l : m.document().settings().levels) {
    if (floorLevelStorey(l.name) == 1) fl1 = l.elevation;
    if (floorLevelStorey(l.name) == 2) fl2 = l.elevation;
  }
  ASSERT_GT(fl2, fl1);
  const auto wall = [&](json points, bool outer) {
    json a = {{"points", points}, {"height", fl2 - fl1}, {"base", fl1}};
    if (outer) a["type"] = "exterior_siding";
    else a["thickness"] = 130, a["align"] = "center";
    return ok("create_wall", a).at("ids")[0].get<std::string>();
  };
  wall({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}, true);
  const std::string inner = wall({{0, 2 * M}, {4 * M, 2 * M}}, false);
  wall({{2 * M, 0}, {2 * M, 2 * M}}, false);
  const auto floor = [](const char* id) {
    return json{{"id", id}, {"name", id}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake}, {"floors", {floor("1"), floor("2")}}, {"walls", json::array()}}}});
  const auto add = [&](const char* from, const char* to) {
    return ok("add_bearing_wall", {{"from", from}, {"to", to}, {"storey", 1}, {"kind", "brace_45x90"}, {"verified", true}, {"preview", false}, {"expected_revision", m.history().revision()}}).value("id", std::string());
  };
  add("X2/Y3", "X3/Y3");
  const std::string across = add("X3/Y2", "X3/Y3");
  ok("move", {{"ids", {inner}}, {"vector", {0, 200, 0}}});
  const json seen = ok("fit_bearing_walls");
  ASSERT_EQ(seen.at("items")[0].at("action"), "move_line") << seen.dump().substr(0, 900);
  ok("fit_bearing_walls", {{"preview", false}, {"expected_revision", seen.at("revision")}});
  bool found = false;
  const json all = ok("check_wall_quantity");
  for (const json& w : all.at("walls"))
    if (w.at("id") == across) {
      found = true;
      EXPECT_NEAR(w.at("length_mm").get<double>(), M + 200, 1e-3) << w.dump();
    }
  EXPECT_TRUE(found);
}

// ---- 10: a stair that ends short of the floor.
TEST_F(WrongAnswer1, AStairThatEndsShortOfItsFloorIsTold) {
  ok("set_levels", {{"levels", {level("GL", 0), level("1FL", 500), level("2FL", 3400)}}});
  const std::string id = ok("create_stair", {{"path", {{0, 0}, {0, 3600}}}, {"base", 500}, {"rise", 2900}, {"width", 900}, {"handrail", "both"}}).at("id");
  const auto told = [&] {
    std::string all;
    for (const PermitCheck& c : permitStairChecks(m.document())) all += c.item + " " + c.state + "：" + c.details + "\n";
    return all;
  };
  EXPECT_FALSE(has(told(), "上がった高さが")) << told();
  ok("set_levels", {{"levels", {level("GL", 0), level("1FL", 500), level("2FL", 3460)}}});
  if (!has(told(), "上がった高さが")) {  // (the stair followed the level: put back)
    ok("delete", {{"ids", {id}}});
    ok("create_stair", {{"path", {{0, 0}, {0, 3600}}}, {"base", 500}, {"rise", 2900}, {"width", 900}, {"handrail", "both"}});
  }
  EXPECT_TRUE(has(told(), "2FL より 60 mm 低い")) << told();
}

// ---- A: a roof on beams alone: its timbers have a weight.
TEST_F(WrongAnswer1, ARoofWithNoPurlinIsWeighedByItsTimbers) {
  ok("set_levels", {{"levels", {level("GL", 0), level("1FL", 500)}}});
  const json plan = {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}};
  json ring = plan;
  ring.push_back(plan[0]);
  ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"base", 500}, {"height", 2800}});
  const std::string id = roof(plan, 3300);
  const auto storey = [&] { return json::parse(seismicStoreyLoads(m.document(), {{"1", "1FL", 500, 13}})).at("storeys")[0]; };
  const auto purlin = [&] {
    const json now = storey();
    for (const json& p : now.at("parts"))
      if (p.at("part") == "もや") return p;
    return json::object();
  };
  EXPECT_TRUE(has(purlin().dump(), "要確認")) << purlin().dump();  // no timber at all: 0, and said so
  for (const double y : {0.0, 1820.0, 3640.0}) member("roof_beam", {0, y, 3300}, {3640, y, 3300}, 120, 240);
  const double m3 = 3 * 0.12 * 0.24 * 3.64;
  EXPECT_NEAR(roofTimberOf(m.document(), id).m3, m3, 1e-6);
  EXPECT_TRUE(has(storey().at("missing").dump(), "小屋組の材")) << storey().dump();
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5000}, {"source", kFake}}}}}});
  EXPECT_FALSE(has(storey().at("missing").dump(), "小屋組の材"));
  EXPECT_NEAR(purlin().at("kn").get<double>(), m3 * 5, 0.002) << purlin().dump();
  // The seismic force has every roof's timbers in a row of their own: once.
  double twice = 0;
  const json force = ok("seismic_load");
  for (const json& s : force.at("storeys"))
    for (const json& p : s.at("parts"))
      if ((p.at("part") == "もや" || has(p.at("part"), "小屋組")) && p.at("kn").is_number()) twice += p.at("kn").get<double>();
  EXPECT_NEAR(twice, m3 * 5, 0.002);
  // 母屋 put there by hand is one: its row of 令第84条.
  member("purlin", {1820, -200, 3500}, {1820, 3800, 3500}, 90, 90);
  EXPECT_TRUE(has(purlin().dump(), "令第84条")) << purlin().dump();
}

// ---- B, E: the ratios of a site in two 用途地域 (法第52条第7項・法第53条第2項), and a row within the limit.
struct WrongAnswer1Site : WrongAnswer1 {
  void SetUp() override {
    ok("set_levels", {{"levels", {level("GL", 0), level("1FL", 500)}}});
    ok("set_site_boundary", {{"points", {{-1000, -100}, {7000, -100}, {7000, 12400}, {-1000, 12400}}}, {"source", "架空"}});  // 100 ㎡
    ok("set_site_road", {{"start", {-1000, -100, 0}}, {"end", {7000, -100, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 4.0}, {"frontage_m", 8}, {"source", "架空"}});
    ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空"}});
    outline({{"designated_coverage", "50"}, {"designated_far", "100"}, {"height_limit", "10"}, {"main_use", "一戸建ての住宅"}, {"work_kind", "new"}});
    walls = ok("create_wall", {{"points", {{0, 0}, {5200, 0}, {5200, 10000}, {0, 10000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}, {"base", 500}}).at("ids");
  }
  json walls;
  const char* const coverage = "建蔽率（法第53条）";
};
TEST_F(WrongAnswer1Site, TwoZonesTakeTheirLimitsByTheirAreas) {
  EXPECT_EQ(row(10, coverage).state, "限度を超える");  // 52 % on 50 %
  outline({{"zone_straddle", "two"}});
  EXPECT_EQ(row(10, coverage).state, "要確認") << row(10, coverage).details;
  EXPECT_TRUE(has(row(10, coverage).details, "もう一つの用途地域の部分の面積")) << row(10, coverage).details;
  EXPECT_EQ(row(10, "容積率（前面道路の幅員：法第52条第2項）").state, "要確認");
  // 60 ㎡ at 50 % and 40 ㎡ at 60 %: 54 %. 容積率: 100 % (the 指定, under 4.0 × 4/10 = 160 %) and 200 % cut to 160 %: 124 %.
  outline({{"zone2_district", "residential_1"}, {"zone2_area", "40"}, {"zone2_coverage", "60"}, {"zone2_far", "200"}});
  const StraddledZones zones = straddledZones(m.document());
  EXPECT_TRUE(zones.open.empty()) << zones.open;
  EXPECT_NEAR(zones.coveragePercent, 54, 1e-9);
  EXPECT_NEAR(zones.farPercent, 124, 1e-9);
  EXPECT_EQ(row(10, coverage).state, "参考値内") << row(10, coverage).details;
  EXPECT_TRUE(has(row(10, coverage).details, "法第53条第2項")) << row(10, coverage).details;
  const PermitCheck far = row(10, "容積率（前面道路の幅員：法第52条第2項）");
  EXPECT_EQ(far.state, "参考値内") << far.details;
  EXPECT_TRUE(has(far.details, "124 %") && has(far.details, "法第52条第7項")) << far.details;
  const auto form = permitFormTransfer(m.document(), true);
  EXPECT_EQ(form.values.at("coverage_special"), "54 %");
  EXPECT_EQ(form.values.at("far_special"), "124 %");
  EXPECT_EQ(form.values.at("far_limit"), "100 %／160 %");
  // A part as large as the site is a slip of the pen.
  outline({{"zone2_area", "100"}});
  EXPECT_EQ(row(10, coverage).state, "要確認");
}
TEST_F(WrongAnswer1Site, ARowWithinItsLimitIsSaid) {
  outline({{"designated_coverage", "60"}});
  EXPECT_EQ(row(10, coverage).state, "参考値内");
  EXPECT_TRUE(has(row(10, coverage).details, "1 つの用途地域")) << row(10, coverage).details;
  EXPECT_EQ(row(10, "高さの限度（法第55条）").state, "参考値内");
  outline({{"zone_straddle", "one"}});
  EXPECT_FALSE(has(row(10, coverage).details, "またがる時")) << row(10, coverage).details;
}

// ---- F: a fence standing already, over 2 m.
TEST_F(WrongAnswer1Site, AnExistingFenceOverTwoMetresIsAskedAbout) {
  outline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}});
  const auto fence = [&](const char* status) {
    ok("set_site_fences", {{"fences", {{{"points", {{-900, 0}, {-900, 6000}}}, {"structure", "fence"}, {"status", status}, {"fence_height_mm", 2300}}}}});
    return row(1, "2 m を超える塀（防火・準防火地域）");
  };
  EXPECT_EQ(fence("existing").state, "要確認");
  EXPECT_TRUE(has(fence("existing").details, "既存の塀に今の決まりが掛かるか"));
  EXPECT_FALSE(has(fence("new").details, "既存"));
  EXPECT_EQ(fence("remove").state, "");
}

// ---- G: what does not fit is the head of the control sheet.
TEST_F(WrongAnswer1, TheControlSheetBeginsWithWhatDoesNotFit) {
  ASSERT_TRUE(loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_n.sbr"));
  const auto fits = doesNotFit(m.document());
  ASSERT_FALSE(fits.empty());
  EXPECT_TRUE(has(doesNotFitLine(fits), std::to_string(fits.size()) + " か所"));
  EXPECT_EQ(doesNotFitLine({}), "");
  DrawingSetSpec spec;
  spec.purpose = "submit";
  const auto control = submissionControl(m.document(), DrawingSet{}, spec);
  ASSERT_TRUE(control) << control.error();
  ASSERT_GT(control->rows.size(), fits.size());
  for (std::size_t i = 0; i < control->rows.size(); ++i) EXPECT_EQ(control->rows[i].kind == "このままでは納まらない所", i < fits.size()) << i;
}

// ---- I: under the bathroom.
TEST_F(WrongAnswer1, WhatIsUnderTheBathroomIsUndecidedUntilChosen) {
  EXPECT_EQ(bathFloorWords(m.document()), "");
  ASSERT_TRUE(loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_n.sbr"));
  EXPECT_TRUE(has(bathFloorWords(m.document()), "未決定"));
  outline({{"bath_floor", "unit_on_foundation"}});
  EXPECT_EQ(bathFloorWords(m.document(), true), "浴室の下：ユニットバスを基礎の上に据える（床は組まない）");
  outline({{"bath_floor", "floor_framed"}});
  EXPECT_FALSE(has(bathFloorWords(m.document()), "要確認"));
  EXPECT_TRUE(has(bathFloorWords(m.document(), true), "要確認"));
}

// ---- J: a 付近見取図 without its map is not finished.
TEST_F(WrongAnswer1, AVicinityDrawingWithoutItsMapIsNotFinished) {
  VicinityMap map;
  map.lat = 35.0, map.lon = 139.0;
  double scale = 0;
  const auto view = vicinityView(m.document(), map, std::nullopt, scale);
  EXPECT_TRUE(std::any_of(view.calculationNotes.begin(), view.calculationNotes.end(), [](const std::string& n) { return n.rfind("未入力：地図", 0) == 0; }));
}

// ---- M: a wall held fast keeps its openings.
TEST_F(WrongAnswer1Site, ALockedWallKeepsItsOpenings) {
  const std::string host = walls[0];
  const auto hole = [&] { return ok("list_openings", {{"host", host}}).dump(); };
  ok("place_openings", {{"host", host}, {"count", 1}, {"face_normal", {0, -1, 0}}, {"width", 1690}, {"height", 1100}, {"sill", 900}});
  ok("set_locked", {{"ids", {host}}, {"locked", true}});
  const std::string before = hole();
  const json which = {1};
  EXPECT_FALSE(run("set_opening_size", {{"host", host}, {"openings", which}, {"width", 1000}}).value("ok", true));
  EXPECT_FALSE(run("set_opening_fittings", {{"host", host}, {"openings", which}, {"fitting", {{"type", "window"}}}}).value("ok", true));
  EXPECT_FALSE(run("set_opening_mark", {{"host", host}, {"openings", which}, {"mark", "AW-9"}}).value("ok", true));
  EXPECT_FALSE(run("place_openings", {{"host", host}, {"count", 1}, {"face_normal", {0, -1, 0}}, {"width", 600}, {"height", 600}, {"sill", 900}}).value("ok", true));
  EXPECT_EQ(hole(), before);
  ok("set_locked", {{"ids", {host}}, {"locked", false}});
  ok("set_opening_size", {{"host", host}, {"openings", which}, {"width", 1000}});
  EXPECT_NE(hole(), before);
}
