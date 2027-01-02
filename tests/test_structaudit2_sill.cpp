// Structural audit 2, the 土台・アンカーボルト (SillCheck) and the 軒先・屋根ふき材 (EaveCheck): what was told 参考値内 and should not have
// been. The numbers are worked out apart from the app (statics and the laws' formulas) on small models made up here.
#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <tuple>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EaveCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SillCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const char* kSource = "手計算の例";
constexpr double M = 910;

struct StructAudit2Sill : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  static json src(json v) {
    v["source"] = kSource;
    return v;
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void bolt(double x) {
    const std::string id = ok("create_box", {{"origin", {x - 6, -6, 200}}, {"width", 12}, {"depth", 12}, {"height", 380}}).at("id");
    json ids = json::array();
    ids.push_back(id);
    ok("set_attribute", {{"ids", ids}, {"key", "kind"}, {"value", "anchor_bolt"}});
  }
  // One 土台 120 x 120, 3000 long, on a stem; its bolts and the columns on it (105 square).
  std::vector<ObjectId> columns;
  void sill(const std::vector<double>& bolts, const std::vector<double>& posts) {
    const ObjectId a = member("sill", {0, 0, 540}, {3000, 0, 540}, 120, 120);
    json from = json::array();
    from.push_back(a);
    ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", from}, {"stem_width", 120}}}}.dump()));
    for (const double x : posts) columns.push_back(member("column", {x, 0, 540}, {x, 0, 2880}, 105, 105));
    for (const double x : bolts) bolt(x);
  }
  // すぎ, 座彫り 0.85, a hole of 14: Z 216240 mm3, 14.8 N/mm2; the washer 54 square: 11.048 kN.
  void inputs(const char* steel = "sd295") {
    const json m12 = {{"steel", steel}, {"embed_mm", 200}, {"hook", true}, {"shear_kn", 8}, {"shear_source", kSource}, {"washer", {{"shape", "square"}, {"size_mm", 54}}}};
    ok("set_sill_check", {{"sill", {{"timber", {{"row", "ungraded/sugi"}}}, {"counterbore", 0.85}, {"counterbore_source", kSource}, {"hole_mm", {{"M12", 14}}}}},
                          {"concrete", src({{"fc", 24}})}, {"cone", src({{"per_root_fc", 0.16}})}, {"bolts", {{"M12", m12}}}});
  }
  void force(std::size_t column, double pull, double joint) {
    json all = json::object();
    all[columns.at(column)] = src({{"pull_kn", pull}, {"joint_kn", joint}});
    ok("set_sill_check", {{"columns", all}});
  }
  // The wall calculation's first storey with walls along X at y 0.
  void walls(const std::vector<std::pair<double, double>>& list) {
    json rows = json::array(), floors = json::array();
    for (const auto& [a, b] : list)
      rows.push_back({{"id", "w" + std::to_string(rows.size() + 1)}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {a, 0}}, {"end", {b, 0}}, {"height_mm", 2700}, {"verified", true}});
    floors.push_back({{"id", "1"}, {"name", "1階"}, {"area_m2", 20}, {"weight_kn", 30}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 7280}}, {"y", {0, 2730}}}}});
    ok("set_wall_calculation", {{"inputs", {{"height_m", 4.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", floors}, {"walls", rows}}}});
  }
  json sills() { return json::parse(sillChecks(m.document())); }
  json eaves() { return json::parse(eaveChecks(m.document())); }

  void windInputs() {  // Ⅲ, H 5.5 m, V0 34; a roof of 200 N/m2
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
    json whole = json::object();
    for (const char* k : {"rafter", "purlin", "ridge", "eave_beam"}) whole[k] = src({{"factor", 1}});
    ok("set_eave_check", {{"wind", {{"roughness", "III"}, {"source", kSource}, {"height_m", 6}, {"eave_height_m", 5}}}, {"rafter_timber", {{"row", "ungraded/sugi"}}}, {"roof_dead", src({{"n_m2", 200}})}, {"sections", whole},
                          {"joints", {{"all", src({{"n", 5000}})}}}, {"roofing", {{"all", src({{"n_m2", 5000}})}}}});
  }
  // A 切妻 of 4/10 over 5460 x 3640, 軒の出 600, けらばの出 450; the 軒桁 `past` the gable, rafters every 455 at 105 + 455 k.
  void gable(double past, int first, int last, const char* plate = "eave_beam") {
    for (const double y : {0.0, 3640.0}) member(plate, {-past, y, 3000}, {5460 + past, y, 3000}, 120, 180);
    for (const double y : {910.0, 2730.0}) member("purlin", {-450, y, 3364}, {5910, y, 3364}, 90, 90);
    member("ridge", {-450, 1820, 3728}, {5910, 1820, 3728}, 105, 105);
    for (int i = 0; i < 4; ++i) {
      const double x = 1820.0 * i;
      for (const double y : {0.0, 3640.0}) member("column", {x, y, 540}, {x, y, 2820}, 105, 105);
      member("roof_beam", {x, 60, 3000}, {x, 3580, 3000}, 120, 180);
      for (const double y : {910.0, 2730.0}) member("roof_post", {x, y, 3000}, {x, y, 3274}, 90, 90);
      member("roof_post", {x, 1820, 3000}, {x, 1820, 3623}, 90, 90);
    }
    for (int k = first; k <= last; ++k) {
      const double x = 105 + 455.0 * k;
      member("rafter", {x, -600, 2800}, {x, 1820, 3768}, 45, 90);
      member("rafter", {x, 4240, 2800}, {x, 1820, 3768}, 45, 90);
    }
    ok("create_roof", {{"outline", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  }
  static json row(const json& list, const char* key, const std::string& value) {
    for (const auto& r : list)
      if (r.at(key) == value) return r;
    ADD_FAILURE() << key << " " << value << " " << list.dump().substr(0, 900);
    return json::object();
  }
  static json caseOf(const json& r, const std::string& id) {
    for (const auto& c : r.value("cases", json::array()))
      if (c.at("case") == id) return c;
    ADD_FAILURE() << id << " " << r.dump().substr(0, 900);
    return json::object();
  }
  static bool says(const json& list, const std::string& what) { return list.dump().find(what) != std::string::npos; }
};
}  // namespace

// Two columns whose nearest bolt is the same one: 7.5 + 7.5 kN on a washer of 11.05 kN; each row alone read 参考値内.
TEST_F(StructAudit2Sill, TwoColumnsOnOneBoltAreAdded) {
  sill({200, 1500, 2800}, {1045, 1955});
  inputs();
  force(0, 7.5, 7.5), force(1, 7.5, 7.5);
  json r = sills();
  ASSERT_EQ(r.at("anchors").size(), 2u);
  for (const auto& a : r.at("anchors")) {
    EXPECT_NEAR(a.at("washer").at("ratio").get<double>(), 7.5 / 11.0482, 1e-3);
    EXPECT_NEAR(a.at("together").at("demand_kn").get<double>(), 15, 1e-6);
    EXPECT_EQ(a.at("status"), "not_evaluated") << a;
    EXPECT_TRUE(says(a.at("missing"), "足し合わせる"));
  }
  // small enough together: within
  force(0, 4, 4), force(1, 4, 4);
  r = sills();  // kept: a range-for over a member of a temporary walks through what is gone
  for (const auto& a : r.at("anchors")) EXPECT_EQ(a.at("status"), "within") << a;
  // the two ends of one wall: no push lifts both
  force(0, 7.5, 7.5), force(1, 7.5, 7.5);
  walls({{1045, 1955}});
  r = sills();
  ASSERT_EQ(r.at("anchors").size(), 2u);
  for (const auto& a : r.at("anchors")) {
    EXPECT_NEAR(a.at("together").at("demand_kn").get<double>(), 7.5, 1e-6);
    EXPECT_EQ(a.at("status"), "within") << a;
  }
}

// Two columns between the same two bolts: 4 kN at 1000 and at 1600 of 2600: 2.462 + 1.538 = 4.000 kN·m, 18.50 over 14.8 N/mm2.
TEST_F(StructAudit2Sill, TwoColumnsBetweenTheSameBoltsBendTheSillTogether) {
  sill({200, 2800}, {1200, 1800});
  inputs();
  force(0, 4, 4), force(1, 4, 4);
  const json made = sills();
  for (const auto& c : made.at("columns")) {
    EXPECT_NEAR(c.at("bending").at("ratio").get<double>(), 0.7691, 1e-3);
    EXPECT_NEAR(c.at("together").at("m_knm").get<double>(), 4, 1e-3);
    EXPECT_NEAR(c.at("together").at("q_kn").get<double>(), 4, 1e-3);
    EXPECT_NEAR(c.at("together").at("ratio").get<double>(), 1.2498, 1e-3);
    EXPECT_EQ(c.at("status"), "not_evaluated") << c;
  }
}

// A 土台 held by one bolt 300 from its end, the column 300 past it: the bolt has 2 T (moments about the end that bears).
TEST_F(StructAudit2Sill, TheSillsLeverOnItsOnlyBolt) {
  sill({300}, {600});
  inputs();
  force(0, 7.5, 7.5);
  const json r = sills(), a = r.at("anchors")[0];
  EXPECT_EQ(r.at("columns")[0].at("status"), "within") << r.at("columns")[0];
  EXPECT_NEAR(a.at("together").at("lever").get<double>(), 2, 1e-3);
  EXPECT_NEAR(a.at("together").at("demand_kn").get<double>(), 15, 0.01);
  EXPECT_EQ(a.at("status"), "not_evaluated") << a;
}

// 9 kN of 15.59 up and 7.95 kN of 9.00 along at the same time: √(0.577² + 0.883²) = 1.055, each within on its own.
TEST_F(StructAudit2Sill, TensionAndShearAtTheSameTime) {
  sill({650, 1850}, {1000});
  inputs("bolt_black");
  json own = sills().at("input").at("bolts").at("M12");  // the same F, of a steel whose row is not known: F/√3
  own["steel"] = "own", own["f"] = 185, own["f_source"] = "試験の例";
  ok("set_sill_check", {{"bolts", {{"M12", own}}}});
  force(0, 7.5, 9);
  EXPECT_EQ(sills().at("anchors")[0].at("status"), "within") << sills().at("anchors")[0];  // no shear known: the line's row asks for it
  ok("set_sill_check", {{"lines", {{"X@0", src({{"q_kn", 15.9}})}}}});
  const json r = sills(), a = r.at("anchors")[0];
  EXPECT_EQ(r.at("lines")[0].at("status"), "within") << r.at("lines")[0];
  EXPECT_NEAR(a.at("together").at("shear_kn").get<double>(), 7.95, 1e-3);
  EXPECT_NEAR(a.at("together").at("steel_ratio").get<double>(), 1.0552, 1e-3);
  EXPECT_EQ(a.at("status"), "not_evaluated") << a;
  EXPECT_TRUE(says(a.at("missing"), "同時に受ける"));

  // Lane structfig1: 令第90条 表一. 黒皮: no value for the shear: not evaluated, and why. 仕上げ 4.6: 180 N/mm² × 84.27 = 15.17 kN.
  own["steel"] = "bolt_black", own.erase("f"), own.erase("f_source");
  ok("set_sill_check", {{"bolts", {{"M12", own}}}});
  json b = sills().at("anchors")[0];
  EXPECT_EQ(b.at("status"), "not_evaluated") << b;
  EXPECT_TRUE(says(b.at("missing"), "黒皮ボルト"));
  EXPECT_TRUE(b.at("together").at("steel_ratio").is_null());
  own["steel"] = "bolt_4_6";
  ok("set_sill_check", {{"bolts", {{"M12", own}}}});
  b = sills().at("anchors")[0];
  EXPECT_NEAR(b.at("together").at("steel_shear_kn").get<double>(), 180 * 84.27 / 1000, 2e-3);
  EXPECT_NEAR(b.at("together").at("steel_ratio").get<double>(), std::hypot(9 / (240 * 0.08427), 7.95 / (180 * 0.08427)), 1e-3);
  EXPECT_EQ(b.at("status"), "within") << b;
}

// Lane structfig1: 令第90条 表一・告示第1451号 第一, 短期 (× 1.5), at the edges of the notice's three ranges.
TEST_F(StructAudit2Sill, TheShearOfTheAnchorsSteel) {
  EXPECT_FALSE(anchorShearShort("bolt_black", 185));
  EXPECT_DOUBLE_EQ(*anchorShearShort("bolt_4_6", 240), 180);
  EXPECT_DOUBLE_EQ(*anchorShearShort("bolt_5_6", 300), 180);
  EXPECT_NEAR(*anchorShearShort("bolt_5_6", 180 * std::sqrt(3.0) + 0.01), 180, 0.01);
  EXPECT_NEAR(*anchorShearShort("bolt_5_6", 420), 420 / std::sqrt(3.0), 1e-9);
  EXPECT_NEAR(*anchorShearShort("ss400", 235), 235 / std::sqrt(3.0), 1e-9);
  EXPECT_NEAR(*anchorShearShort("bolt_4_6", 240) * 157 / 1000, 28.3, 0.05);  // M16
}

// The 土台 400 lower than the columns' feet: no column was on it, no row was made, and nothing was told.
TEST_F(StructAudit2Sill, WallColumnsFarFromAnySillAreTold) {
  const ObjectId a = member("sill", {0, 0, 140}, {3000, 0, 140}, 120, 120);
  EXPECT_FALSE(a.empty());
  for (const double x : {1045.0, 1955.0}) columns.push_back(member("column", {x, 0, 540}, {x, 0, 2880}, 105, 105));
  walls({{1045, 1955}});
  json r = sills();  // placed by hand: on no tag of the frame's, so the N value has no row for them
  EXPECT_TRUE(r.at("columns").empty());
  EXPECT_TRUE(says(r.value("missing", json::array()), "土台がありません")) << r.value("missing", json::array());
  EXPECT_TRUE(says(r.value("missing", json::array()), "X 1045・Y 0"));
  for (const auto& id : columns) ok("set_tag", {{"id", id}, {"tag", "1階軸組"}});  // the frame's: by the N value's rows, each told once
  r = sills();
  EXPECT_EQ(r.at("skipped").at("walls_off_sill"), 2);
  EXPECT_TRUE(says(r.value("missing", json::array()), "X 1955・Y 0"));
}

// A wall on a 土台 of its own with no bolt: the bolts of another stretch of the line were counted for it.
TEST_F(StructAudit2Sill, ABoltFartherAlongTheLineDoesNotHoldTheWall) {
  sill({650, 1850}, {});
  member("sill", {5000, 0, 540}, {7000, 0, 540}, 120, 120);
  inputs();
  walls({{5000, 5910}});
  ok("set_sill_check", {{"lines", {{"X@0", src({{"q_kn", 5}})}}}});
  json l = row(sills().at("lines"), "key", "X@0");
  EXPECT_NEAR(l.at("ratio").get<double>(), 5.0 / 16, 1e-3);
  EXPECT_EQ(l.at("status"), "not_evaluated") << l;
  EXPECT_TRUE(says(l.at("missing"), "離れた土台"));
  bolt(5500);
  l = row(sills().at("lines"), "key", "X@0");
  EXPECT_EQ(l.at("status"), "within") << l;
}

// Out at the けらば with the 軒桁 stopped at the wall, the rafters hang on the 母屋 with 1510 of overhang: 3.466 m of roof, not 0.980.
TEST_F(StructAudit2Sill, ThePurlinCarriesTheCornerWhenThePlateStops) {
  gable(0, -1, 12);
  windInputs();
  json p;
  const json r = eaves();
  for (const auto& one : r.at("members"))
    if (one.at("kind") == "purlin" && one.at("place").get<std::string>().find("Y 910") != std::string::npos) p = one;
  ASSERT_FALSE(p.is_null()) << r.at("members");
  EXPECT_NEAR(caseOf(p, "verge").at("m_out_nm").get<double>(), 469.38, 0.5);
  EXPECT_NEAR(p.at("width_mm").get<double>(), 980, 1);
}

// No rafter out in the けらば's overhang: 450 mm of roof with nothing under it, and every row was 参考値内.
TEST_F(StructAudit2Sill, AVergeWithNoRafterIsTold) {
  gable(450, 0, 11);
  windInputs();
  const json r = eaves(), one = row(r.at("members"), "kind", "rafter");
  EXPECT_EQ(one.at("status"), "not_evaluated") << one;
  EXPECT_TRUE(says(r.at("missing"), "けらばの先")) << r.at("missing");
}

// The last rafter (345 from the edge) holds 1.258 times the others' width: a joint at 0.9 for the others is not enough there.
TEST_F(StructAudit2Sill, TheLastRaftersWidthIsLookedAt) {
  gable(450, -1, 12);
  windInputs();
  EXPECT_FALSE(says(eaves().at("missing"), "端の垂木")) << eaves().at("missing");
  const double t = caseOf(row(eaves().at("joints"), "kind", "eave"), "corner").at("t_n").get<double>();
  ASSERT_GT(t, 100);
  ok("set_eave_check", {{"joints", {{"eave", src({{"n", t / 0.9}})}}}});
  const json r = eaves();
  EXPECT_EQ(row(r.at("joints"), "kind", "eave").at("status"), "within");
  EXPECT_EQ(row(r.at("members"), "kind", "rafter").at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "1.13")) << r.at("missing");
}

// The rafters' lowest beam placed as a 小屋梁: it had no row, and nothing told of it.
TEST_F(StructAudit2Sill, ABeamOfAnotherKindUnderTheRaftersIsTold) {
  gable(450, -1, 12, "roof_beam");
  windInputs();
  const json r = eaves();
  EXPECT_TRUE(says(r.at("missing"), "小屋梁（Y 0）")) << r.at("missing");
}

// 風圧力の割増し is on the roofing as on the members.
TEST_F(StructAudit2Sill, TheIncreaseIsOnTheRoofingToo) {
  gable(450, -1, 12);
  windInputs();
  const double before = row(eaves().at("roofing"), "kind", "edge").at("w_n_m2").get<double>();
  ok("set_eave_check", {{"increase", src({{"value", 1.5}})}});
  EXPECT_NEAR(row(eaves().at("roofing"), "kind", "edge").at("w_n_m2").get<double>(), 1.5 * before, 0.2);
}
