// Structural audit 1, the 土台・アンカーボルト (SillCheck) and the 軒先・屋根ふき材 (EaveCheck): what passed and should not have, and a few
// numbers worked out apart from the app (by the laws' formulas and statics) on houses made up here.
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

struct StructAudit1Sill : testing::Test {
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
  ObjectId bolt(double x) {
    const std::string id = ok("create_box", {{"origin", {x - 6, -6, 200}}, {"width", 12}, {"depth", 12}, {"height", 380}}).at("id");
    ok("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", "anchor_bolt"}});
    return id;
  }
  // One 土台 3000 long on a stem, a column at 1000, a bolt either side.
  ObjectId column;
  void sill(double left, double right, double size = 120) {
    const ObjectId a = member("sill", {0, 0, 540}, {3000, 0, 540}, size, size);
    ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", {a}}, {"stem_width", 120}}}}.dump()));
    column = member("column", {1000, 0, 540}, {1000, 0, 2880}, 105, 105);
    bolt(left), bolt(right);
  }
  static json m12(double washer = 54) {
    return {{"steel", "sd295"}, {"embed_mm", 200}, {"hook", false}, {"shank_mm", 10.7}, {"shear_kn", 8}, {"shear_source", kSource}, {"washer", {{"shape", "square"}, {"size_mm", washer}}}};
  }
  void sillInputs(double hole = 14) {
    ok("set_sill_check", {{"sill", {{"timber", {{"row", "ungraded/sugi"}}}, {"counterbore", 0.85}, {"counterbore_source", kSource}, {"hole_mm", {{"M12", hole}}}}},
                          {"concrete", src({{"fc", 24}})}, {"cone", src({{"per_root_fc", 0.16}})}, {"bolts", {{"M12", m12()}}}});
  }
  void force(json v) { ok("set_sill_check", {{"columns", {{column, src(v)}}}}); }
  json sills() { return json::parse(sillChecks(m.document())); }
  json eaves() { return json::parse(eaveChecks(m.document())); }

  // The wind: Ⅲ, H 5.5 m, V0 34; a roof of 200 N/m2.
  void windInputs() {
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
    ok("set_eave_check", {{"wind", {{"roughness", "III"}, {"source", kSource}, {"height_m", 6}, {"eave_height_m", 5}}}, {"rafter_timber", {{"row", "ungraded/sugi"}}}, {"roof_dead", src({{"n_m2", 200}})},
                          {"joints", {{"all", src({{"n", 5000}})}}}, {"roofing", {{"all", src({{"n_m2", 5000}})}}}});
  }
  // A 切妻 of 4/10 over 3640 x 3640, 軒の出 600, no けらば; the rafter nearest the far gable is `last` deep, the others 60.
  void gable(double last) {
    for (const double y : {0.0, 3640.0}) member("eave_beam", {0, y, 3000}, {3640, y, 3000}, 120, 180);
    for (const double y : {910.0, 2730.0}) member("purlin", {0, y, 3364}, {3640, y, 3364}, 90, 90);
    member("ridge", {0, 1820, 3728}, {3640, 1820, 3728}, 105, 105);
    for (int k = 0; k < 8; ++k) {
      const double x = 105 + 455.0 * k, h = k == 7 ? last : 60;
      member("rafter", {x, -600, 2800}, {x, 1820, 3768}, 45, h);
      member("rafter", {x, 4240, 2800}, {x, 1820, 3768}, 45, h);
    }
    ok("create_roof", {{"outline", json::array({{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}});
  }
  static json row(const json& list, const char* key, const std::string& value) {
    for (const auto& r : list)
      if (r.at(key) == value) return r;
    ADD_FAILURE() << key << " " << value << " " << list.dump().substr(0, 900);
    return json::object();
  }
  static json caseOf(const json& r, const std::string& id) {
    if (r.contains("cases"))
      for (const auto& c : r.at("cases"))
        if (c.at("case") == id) return c;
    return json::object();
  }
  static bool says(const json& list, const std::string& what) { return list.dump().find(what) != std::string::npos; }
};
}  // namespace

// The numbers of an own calculation apart from the app: the beam's reactions by moments, 令89・91条, 告示1450・2464・1024号.
TEST_F(StructAudit1Sill, TheSillAndItsBoltAgreeWithACalculationApart) {
  sill(650, 1850);
  sillInputs();
  force({{"pull_kn", 7.5}, {"joint_kn", 9}});
  const json r = sills(), s = r.at("columns")[0], a = r.at("anchors")[0];
  EXPECT_NEAR(s.at("bending").at("m_knm").get<double>(), 1.859375, 1e-4);
  EXPECT_NEAR(s.at("bending").at("ratio").get<double>(), 0.58099, 1e-4);
  EXPECT_NEAR(s.at("shear").at("q_kn").get<double>(), 5.3125, 1e-3);
  EXPECT_NEAR(s.at("shear").at("ratio").get<double>(), 0.54253, 1e-4);
  EXPECT_NEAR(a.at("bond_kn").get<double>(), 31.0603, 1e-3);
  EXPECT_NEAR(a.at("steel_kn").get<double>(), 24.8586, 1e-3);
  EXPECT_NEAR(a.at("cone_kn").get<double>(), 35.8912, 1e-3);
  EXPECT_NEAR(a.at("ratio").get<double>(), 0.36205, 1e-4);
  EXPECT_NEAR(a.at("washer").at("ratio").get<double>(), 0.81461, 1e-4);
  EXPECT_EQ(s.at("status"), "within");
  EXPECT_EQ(a.at("status"), "within");
}

// Lane structfig1: a column the vertical loads lift by themselves. Apart from the app, T 3 kN, bolts at 350 and 850 mm: M = 3 x 0.35 x 0.85 / 1.2, the
// long-term values of 令第89条 (1.1F/3), 令第90条 (F/1.5) and 告示1024号 (1.1Fcv/3); two columns' pulls that are there at once are added.
TEST_F(StructAudit1Sill, ALiftWithNoPushOnTheWallsHasTheLongTermsStrength) {
  sill(650, 1850);
  sillInputs();
  force({{"pull_kn", 0}, {"joint_kn", 9}});
  EXPECT_EQ(sills().at("columns")[0].at("status"), "not_needed");
  EXPECT_FALSE(sills().at("columns")[0].contains("vertical"));
  SillForces from;
  from.columns[column].vertical = {{"long_always", "長期・常時", 3, false, false}, {"short_snow", "短期・積雪時", 3, true, true}};
  const auto row = [&](const char* list, const std::string& key) {
    const json r = json::parse(sillChecks(m.document(), from));
    for (const auto& c : r.at(list))
      if (c.at("id") == key || c.value("column", std::string()) == key || list == std::string("anchors")) return c;
    ADD_FAILURE() << r.dump().substr(0, 500);
    return json();
  };
  json s = row("columns", column), a = row("anchors", column);
  EXPECT_EQ(s.at("short_status"), "not_needed");
  EXPECT_EQ(s.at("status"), "within") << s.dump();
  EXPECT_NEAR(s.at("vertical")[0].at("ratio").get<double>(), 0.42254, 1e-4) << s.dump();
  EXPECT_NEAR(s.at("vertical")[1].at("ratio").get<double>(), 0.29049, 1e-4);
  const json always = a.at("vertical")[0];
  EXPECT_NEAR(always.at("steel_kn").get<double>(), 16.5724, 1e-3);  // 84.27 x 295 / 1.5
  EXPECT_NEAR(always.at("bond_kn").get<double>(), 15.5301, 1e-3);
  EXPECT_NEAR(always.at("washer_kn").get<double>(), 6.0765, 1e-3);
  EXPECT_NEAR(always.at("ratio").get<double>(), 0.49370, 1e-4);
  EXPECT_EQ(always.at("status"), "not_evaluated");  // the cone has no long-term value
  EXPECT_NE(always.at("missing").dump().find("コーン"), std::string::npos);
  EXPECT_EQ(a.at("vertical")[1].at("status"), "within") << a.dump();
  EXPECT_EQ(a.at("status"), "not_evaluated");
  EXPECT_EQ(a.at("short_status"), "not_needed");
  // over by what is known: 令第89条 decides without the cone
  from.columns[column].vertical = {{"long_always", "長期・常時", 8, false, false}};
  EXPECT_EQ(row("columns", column).at("status"), "over");
  EXPECT_EQ(row("anchors", column).at("status"), "over");
  // another column between the same bolts, at 500 and 700 mm of them
  const auto beside = member("column", {1150, 0, 540}, {1150, 0, 2880}, 105, 105);
  from.columns[column].vertical = {{"long_always", "長期・常時", 1, false, false}}, from.columns[beside].vertical = {{"long_always", "長期・常時", 2, false, false}};
  s = row("columns", column);
  // at the first column: (1 x 0.35 x 0.85 + 2 x 0.35 x 0.70) / 1.2 = 0.65625 kN·m
  EXPECT_NEAR(s.at("vertical")[0].at("ratio").get<double>(), 0.65625e6 / 216240 / (22.2 * 1.1 / 3), 1e-3) << s.dump();
}

// A bolt under the column's own foot: M = T x 0 told 参考値内.
TEST_F(StructAudit1Sill, ABoltUnderTheColumnIsAsked) {
  sill(990, 1850);
  sillInputs();
  force({{"pull_kn", 7.5}, {"joint_kn", 9}});
  const json s = sills().at("columns")[0];
  EXPECT_EQ(s.at("status"), "not_evaluated") << s;
  EXPECT_TRUE(says(s.at("missing"), "柱の下にあります"));
}

// The hole as wide as the 土台: no section is left, and the bending was passed over in silence.
TEST_F(StructAudit1Sill, AHoleAsWideAsTheSillIsOver) {
  sill(650, 1850, 60);
  sillInputs(60);
  force({{"pull_kn", 0.2}, {"joint_kn", 0.3}});
  const json s = sills().at("columns")[0];
  EXPECT_EQ(s.at("bending").at("z_mm3"), 0);
  EXPECT_EQ(s.at("status"), "over") << s;
}

// A joint of 0 kN ((い)) with the 引抜き力 not known: 0 against the bolt is not an answer.
TEST_F(StructAudit1Sill, AJointOfNothingDoesNotPassWhileThePullIsUnknown) {
  sill(650, 1850);
  sillInputs();
  force({{"joint_kn", 0}});
  json a = sills().at("anchors")[0];
  EXPECT_EQ(a.at("status"), "not_evaluated") << a;
  EXPECT_TRUE(says(a.at("missing"), "引抜き力"));
  force({{"joint_kn", 0}, {"pull_kn", 3}});  // known: that is the force
  a = sills().at("anchors")[0];
  EXPECT_DOUBLE_EQ(a.at("demand_kn").get<double>(), 3);
  EXPECT_EQ(a.at("status"), "within") << a;
}

TEST_F(StructAudit1Sill, AWasherWiderThanTheSillIsNotCounted) {
  sill(650, 1850);
  sillInputs();
  ok("set_sill_check", {{"bolts", {{"M12", m12(180)}}}});
  force({{"pull_kn", 7.5}, {"joint_kn", 9}});
  const json a = sills().at("anchors")[0];
  EXPECT_EQ(a.at("status"), "not_evaluated") << a;
  EXPECT_TRUE(says(a.at("missing"), "座金が土台の幅"));
}

// A bearing wall's column with no 土台 under it was only counted, never told as missing.
TEST_F(StructAudit1Sill, AWallColumnWithNoSillIsTold) {
  const auto br = [](int storey, int i, int j, int u, int v) { return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}}; };
  json braces = json::array();
  for (const auto& b : {br(1, 1, 0, 2, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4)}) braces.push_back(b);
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"braces", braces}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  json walls = json::array(), floors = json::array();
  int n = 0;
  for (const auto& [d, a, b] : {std::tuple<const char*, json, json>{"X", {M, 0}, {2 * M, 0}}, {"X", {5 * M, 4 * M}, {6 * M, 4 * M}}, {"Y", {0, 0}, {0, M}}, {"Y", {6 * M, 3 * M}, {6 * M, 4 * M}}})
    walls.push_back({{"id", "w" + std::to_string(++n)}, {"floor", "1"}, {"direction", d}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}});
  for (const char* id : {"1", "2"})
    floors.push_back({{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", 30}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}});
  ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", floors}, {"walls", walls}}}});
  json r = sills();
  EXPECT_TRUE(r.value("missing", json::array()).empty()) << r.at("missing");
  const std::size_t before = r.at("columns").size();
  std::vector<ObjectId> gone;  // the 土台 along y 0
  for (const auto& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "sill") continue;
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    if (std::abs(y0) < 100 && std::abs(y1) < 100) gone.push_back(o.id);
  }
  ASSERT_FALSE(gone.empty());
  ASSERT_TRUE(m.remove(gone));
  r = sills();
  EXPECT_LT(r.at("columns").size(), before);
  EXPECT_TRUE(says(r.value("missing", json::array()), "土台がありません")) << r.value("missing", json::array());
  EXPECT_TRUE(says(r.value("missing", json::array()), "X 910・Y 0"));
}

// 片流れ: a rafter out past the gable has the high side's overhang too, under −1.0 and 0.8 kz (as the low side's corner). By statics apart.
TEST_F(StructAudit1Sill, TheHighCornerOfAShed) {
  member("eave_beam", {-450, 1820, 3000}, {4090, 1820, 3000}, 120, 180);
  member("eave_beam", {-450, 0, 3546}, {4090, 0, 3546}, 120, 180);
  for (const double x : {0.0, 1820.0, 3640.0}) member("column", {x, 1820, 540}, {x, 1820, 2820}, 105, 105), member("column", {x, 0, 540}, {x, 0, 3366}, 105, 105);
  for (int k = -1; k < 9; ++k) member("rafter", {105 + 455.0 * k, -600, 3766}, {105 + 455.0 * k, 2420, 2860}, 45, 90);
  ok("create_roof", {{"outline", json::array({{0, 0}, {3640, 0}, {3640, 1820}, {0, 1820}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 450}, {"fall", {0, 1}}});
  windInputs();
  const json r = eaves();
  const json c = caseOf(row(r.at("members"), "kind", "rafter"), "high");
  ASSERT_TRUE(c.contains("m_out_nm")) << r.at("members");
  EXPECT_NEAR(c.at("m_out_nm").get<double>(), 118.889, 0.05);
  bool found = false;
  for (const auto& j : r.at("joints"))
    if (const json t = caseOf(j, "high"); t.contains("t_n")) found = found || std::abs(t.at("t_n").get<double>() - 1017.86) < 0.3;
  EXPECT_TRUE(found) << r.at("joints");
}

// Rafters of two sections in one plane under the same load: the thin one decides, wherever it stands.
TEST_F(StructAudit1Sill, TheThinRafterAmongThickOnesDecides) {
  gable(45);
  windInputs();
  const json r = row(eaves().at("members"), "kind", "rafter");
  EXPECT_NEAR(caseOf(r, "eave").at("ratio").get<double>(), 0.361 * 1.15, 6e-4) << r;  // 45 x 45; 45 x 60: 0.203 (x 1.15: no 並列材 unless chosen, lane windbeam1)
  EXPECT_EQ(r.at("section"), "45×45");
}

// 1.0003 is over, though it is told as 1.000.
TEST_F(StructAudit1Sill, ARatioAHairOverOneIsOver) {
  gable(60);
  windInputs();
  const double t = caseOf(row(eaves().at("joints"), "kind", "ridge"), "edge").at("t_n").get<double>();
  ASSERT_GT(t, 100);
  ok("set_eave_check", {{"joints", {{"ridge", src({{"n", t / 1.0004}})}}}});
  EXPECT_EQ(row(eaves().at("joints"), "kind", "ridge").at("status"), "over");
}

// What no row stands for is told in "missing" too: the chapter as a whole read 参考値内 with it in the notes only.
TEST_F(StructAudit1Sill, WhatCouldNotBeReadIsMissing) {
  gable(60);
  windInputs();
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3024}}}}});
  json r = eaves();
  EXPECT_FALSE(says(r.at("missing"), "耐風梁")) << r.at("missing");
  const ObjectId b = member("rim_beam", {0, 0, 3000}, {3640, 0, 3000}, 120, 240);
  for (const auto& [x0, y0, x1, y1] : {std::tuple<double, double, double, double>{3640, 0, 3640, 3640}, {3640, 3640, 0, 3640}, {0, 3640, 0, 0}}) member("rim_beam", {x0, y0, 3000}, {x1, y1, 3000}, 120, 240);
  for (const double x : {0.0, 3640.0})
    for (const double y : {0.0, 3640.0}) member("column", {x, y, 540}, {x, y, 2760}, 105, 105);
  ok("create_wall", {{"points", json::array({{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2000}, {"base", 600}});
  r = eaves();
  EXPECT_TRUE(says(r.at("notes"), "耐風梁")) << r.at("notes");
  EXPECT_TRUE(says(r.at("missing"), "耐風梁")) << r.at("missing");
  // an eave height below the beam's own floor: half the wall's load was dropped in silence
  ok("set_eave_check", {{"wind", {{"roughness", "III"}, {"height_m", 6}, {"eave_height_m", 2.5}}}, {"wind_beams", {{b, true}}}});
  r = eaves();
  ASSERT_FALSE(r.at("wind_beams").empty());
  EXPECT_NE(r.at("wind_beams")[0].at("status"), "within");
  EXPECT_TRUE(says(r.at("wind_beams")[0].at("missing"), "軒の高さ")) << r.at("wind_beams");
}
