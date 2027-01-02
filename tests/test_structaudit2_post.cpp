// structaudit2 (KEY Post): the columns' axial force, the 耐風梁 and the axial force of the 横架材, looked at a second time by another eye.
// The houses and the numbers are made up here; what is expected is worked out by hand beside it.
#include <gtest/gtest.h>

#include <cmath>
#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/WindBeamCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructAudit2Post : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  static json src(json v) {
    v["source"] = "計算テストの仮の値";
    return v;
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json wall(const json& points, double base, double height) {
    return ok("create_wall", {{"points", points}, {"type", "exterior_lath_mortar"}, {"height", height}, {"base", base}});
  }
  static json ring(double x, double y) { return json::array({json::array({0, 0}), json::array({x, 0}), json::array({x, y}), json::array({0, y}), json::array({0, 0})}); }
  void levels() { ok("set_levels", {{"levels", json::array({json{{"name", "1FL"}, {"elevation", 600}}, json{{"name", "2FL"}, {"elevation", 3324}}})}}); }

  ObjectId corner[4];  // (0, 0), (3600, 0), (3600, 2000), (0, 2000)
  void house() {       // 3600 x 2000, two storeys, a shed roof, every input but what a test is of
    levels();
    const double xs[4] = {0, 3600, 3600, 0}, ys[4] = {0, 0, 2000, 2000};
    for (const double y : {0.0, 2000.0}) {
      member("sill", {0, y, 540}, {3600, y, 540});
      member("rim_beam", {0, y, 3300}, {3600, y, 3300}, 120, 240);
      member("eave_beam", {0, y, 5600}, {3600, y, 5600}, 120, 240);
    }
    for (const double x : {0.0, 3600.0}) member("rim_beam", {x, 60, 3300}, {x, 1940, 3300}, 120, 240);
    for (int k = 0; k < 4; ++k) {
      corner[k] = member("column", {xs[k], ys[k], 540}, {xs[k], ys[k], 3060}, 105);
      member("column", {xs[k], ys[k], 3300}, {xs[k], ys[k], 5360}, 105);
    }
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}, {"wall_in:exterior_lath_mortar", {{"row", "wall_board"}}}}}});
    ok("set_seismic_inputs", {{"others", {{"roof_frame", src({{"value", 5000}})}}}});  // lane structverify3: the columns ask for it too
    roof(3600, 0, 2000, 5600);
    ok("set_column_post_check", {{"column_timber", {{"row", "ungraded/sugi"}}},
                                 {"snow", src({{"region", "general"}, {"depth_cm", 30}})},
                                 {"tenon", src({{"area_mm2", 0}})},
                                 {"bearing", {{"sill", src({{"fcv", 7.0}})}, {"beam", src({{"fcv", 7.0}})}}},
                                 {"columns", {{"role:column", src({{"k_kn", 1}, {"w_kn", 1}, {"wind_width_mm", 0}, {"roof_press_kn", 0}})}}}});
  }
  void roof(double x, double y0, double y1, double z) {
    const auto id = ok("create_roof", {{"outline", json::array({json::array({0, y0}), json::array({x, y0}), json::array({x, y1}), json::array({0, y1})})},
                                       {"kind", "shed"}, {"height", z}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", json::array({0, 1})}})
                        .at("id");
    ok("set_roof_type", {{"ids", json::array({id})}, {"type", "metal_standing_seam"}});
  }
  json all() { return json::parse(postChecks(m.document())); }
  json column(const std::string& id) {
    const json r = all();  // (kept: a range over a part of a temporary outlives it)
    for (const auto& c : r.at("columns"))
      if (c.at("id") == id) return c;
    ADD_FAILURE() << id;
    return json::object();
  }
  static bool says(const json& list, const std::string& word) { return list.dump().find(word) != std::string::npos; }
};
}  // namespace

// A 下屋 without its roof: the columns were 「以内」 with neither the roof's weight nor its snow, and nothing told so.
TEST_F(StructAudit2Post, ALeanToWithNoRoofLeavesTheColumnsUnjudged) {
  house();
  EXPECT_EQ(column(corner[0]).at("status"), "within") << column(corner[0]).at("missing");
  member("sill", {0, 3820, 540}, {3600, 3820, 540});
  member("eave_beam", {0, 3820, 3300}, {3600, 3820, 3300}, 120, 240);
  for (const double x : {0.0, 3600.0}) {
    member("rim_beam", {x, 2060, 3300}, {x, 3760, 3300}, 120, 240);
    member("column", {x, 3820, 540}, {x, 3820, 3060}, 105);
  }
  wall(ring(3600, 3820), 600, 2600);
  wall(ring(3600, 2000), 3324, 2200);
  const json c = column(corner[2]);
  EXPECT_EQ(c.at("status"), "not_evaluated") << c.at("axial");
  EXPECT_TRUE(says(c.at("missing"), "上の階も屋根も上に無い所")) << c.at("missing");
  EXPECT_FALSE(all().at("member_forces").at(c.at("key").get<std::string>()).contains("gp"));  // nor handed on
  roof(3600, 2000, 3820, 3300);
  EXPECT_FALSE(says(column(corner[2]).at("missing"), "上の階も屋根も上に無い所")) << column(corner[2]).at("missing");
}

// A バルコニー hung on the 胴差: its floor, its live load and its snow came to no column.
TEST_F(StructAudit2Post, ABalconyComesDownToTheColumns) {
  house();
  const json made = wall(json::array({json::array({0, 0}), json::array({3600, 0})}), 3324, 2000);
  const std::string host = made.contains("ids") ? made.at("ids")[0].get<std::string>() : made.at("id").get<std::string>();
  const json before = column(corner[0]), back = column(corner[3]);
  ok("create_balcony", {{"host", host}, {"at", json::array({1800, -500})}, {"width", 2730}, {"depth", 910}, {"top", 3324}});
  json c = column(corner[0]);
  EXPECT_EQ(c.at("status"), "not_evaluated") << c.at("axial");  // its weight is in no table
  EXPECT_TRUE(says(c.at("missing"), "床と手すりの重さ")) << c.at("missing");
  EXPECT_EQ(column(corner[3]).at("status"), "within") << column(corner[3]).at("missing");  // the other side of the house: not its load
  ok("set_seismic_inputs", {{"others", {{"balcony", src({{"value", 800}})}}}});
  c = column(corner[0]);
  EXPECT_EQ(c.at("status"), "within") << c.at("missing");
  // 2.73 × 0.91 m, half to each end of the 胴差: (800 ＋ 1,300) N/m2
  EXPECT_NEAR(c.at("axial").at("g_kn").get<double>() - before.at("axial").at("g_kn").get<double>(), 2.73 * 0.91 / 2 * 0.8, 0.02);
  EXPECT_NEAR(c.at("axial").at("p_kn").get<double>() - before.at("axial").at("p_kn").get<double>(), 2.73 * 0.91 / 2 * 1.3, 0.02);
  EXPECT_GT(c.at("axial").at("snow_m2").get<double>(), before.at("axial").at("snow_m2").get<double>() + 0.1);  // past the eaves
  EXPECT_NEAR(column(corner[3]).at("axial").at("gp_kn").get<double>(), back.at("axial").at("gp_kn").get<double>(), 0.002);
  EXPECT_TRUE(all().at("balance").at("ok").get<bool>());
}

// A 小屋裏物置 on the 桁: the two values are those of the earthquake's chapter.
TEST_F(StructAudit2Post, AnAtticStorageComesDownToTheColumns) {
  house();
  const double before = column(corner[0]).at("axial").at("gp_kn").get<double>();
  const json outline = json::array({json::array({600, 500}), json::array({3000, 500}), json::array({3000, 1500}), json::array({600, 1500})});
  ok("set_attic_storages", {{"items", json::array({json{{"name", "ロフト"}, {"level", "2FL"}, {"outline", outline}, {"floor_z", 5900}, {"h_max", 1300}, {"h_avg", 1000}}})}, {"source", "断面図"}});
  json c = column(corner[0]);
  EXPECT_EQ(c.at("status"), "not_evaluated") << c.at("axial");
  EXPECT_TRUE(says(c.at("missing"), "小屋裏物置")) << c.at("missing");
  ok("set_seismic_inputs", {{"others", {{"attic_floor", src({{"value", 400}})}, {"attic_live", src({{"value", 600}})}}}});
  c = column(corner[0]);
  EXPECT_EQ(c.at("status"), "within") << c.at("missing");
  EXPECT_NEAR(c.at("axial").at("gp_kn").get<double>() - before, 2.4 * 1.0 * 1.0 / 4, 0.005);  // 2.4 m2 × 1,000 N/m2, a quarter to each corner
}

// The wall between the eaves and the roof, not drawn: on the 桁 along it, as 建物の重さと地震力 weighs it; with no beam there it is told.
TEST_F(StructAudit2Post, TheWallAboveTheEavesComesDownToTheColumns) {
  house();
  const auto applied = [&] { return all().at("balance").at("applied_g_kn").get<double>(); };
  const auto undrawn = [&] {
    double a = 0;
    for (const auto& w : wallsUnderRoofs(m.document(), {{"1", "1FL", 600, 7.2}, {"2", "2FL", 3324, 7.2}})) a += w.areaM2;
    return a;
  };
  const double before = applied(), far_ = column(corner[3]).at("axial").at("g_kn").get<double>();
  EXPECT_NEAR(undrawn(), 0, 1e-9);  // no wall under it: an open side
  wall(json::array({json::array({0, 0}), json::array({3600, 0})}), 3324, 2276);  // the high side, up to the 桁
  EXPECT_NEAR(undrawn(), 3.6 * 0.6, 0.15);  // 2,000 mm at 3/10
  const double unit = loadTableRow("wall_frame")->value + loadValueFor(m.document(), "wall_out:exterior_lath_mortar").value + loadValueFor(m.document(), "wall_in:exterior_lath_mortar").value;
  EXPECT_NEAR(applied() - before, (3.6 * 2.276 + undrawn()) * unit / 1000, 0.03);
  EXPECT_EQ(column(corner[0]).at("status"), "within") << column(corner[0]).at("missing");
  EXPECT_NEAR(column(corner[3]).at("axial").at("g_kn").get<double>(), far_, 0.002);
  EXPECT_TRUE(all().at("balance").at("ok").get<bool>());
  wall(json::array({json::array({0, 0}), json::array({0, 2000})}), 3324, 2276);  // the 妻: no beam at the eaves along it
  EXPECT_EQ(column(corner[0]).at("status"), "not_evaluated");
  EXPECT_TRUE(says(column(corner[0]).at("missing"), "軒から屋根までの壁")) << column(corner[0]).at("missing");
}

// 「多雪区域でない」 with 1 m of snow or more: the long-term 0.7S was gone in silence.
TEST_F(StructAudit2Post, AMetreOfSnowIsNoGeneralRegion) {
  house();
  ok("set_column_post_check", {{"snow", src({{"region", "general"}, {"depth_cm", 150}})}});
  json c = column(corner[0]);
  EXPECT_NE(c.at("status"), "within");
  EXPECT_TRUE(says(c.at("missing"), "1 m 以上")) << c.at("missing");
  EXPECT_TRUE(says(c.at("cases"), "long_snow"));
  ok("set_column_post_check", {{"snow", src({{"region", "general"}, {"depth_cm", 99}})}});
  c = column(corner[0]);
  EXPECT_FALSE(says(c.at("missing"), "1 m 以上")) << c.at("missing");
  EXPECT_FALSE(says(c.at("cases"), "long_snow"));
}

// kN/m2 or metres typed where N/m2 and mm are asked: nearly no load, nearly no buckling, 「以内」.
TEST_F(StructAudit2Post, ValuesInAnotherUnitAreRefused) {
  levels();
  member("column", {0, 0, 540}, {0, 0, 3060}, 105);
  const auto refused = [&](const char* part, const json& value) {
    json args = json::object();
    args[part] = value;
    EXPECT_FALSE(run("set_column_post_check", args).value("ok", true)) << args.dump();
  };
  refused("live", src({{"n_m2", 1.3}}));
  refused("live", src({{"n_m2", 0}}));
  refused("wind", src({{"q_n_m2", 1.2}}));
  refused("columns", json::object({{"role:column", src({{"length_x_mm", 2.7}})}}));
  ok("set_column_post_check", {{"live", src({{"n_m2", 1300}})}, {"wind", src({{"q_n_m2", 900}})}, {"columns", {{"role:column", src({{"length_x_mm", 2700}})}}}});
}

// A 吹抜け beside a 下屋: the beam under the upper outer wall has rooms on both sides below and was in no check, and nothing told so.
TEST_F(StructAudit2Post, AVoidBesideALeanToIsAsked) {
  levels();
  for (const double y : {0.0, 3640.0, 5460.0}) {
    for (const double x : {0.0, 1820.0, 3640.0, 5460.0}) member("column", {x, y, 540}, {x, y, 3060}, 105);
  }
  member("rim_beam", {0, 0, 3300}, {5460, 0, 3300}, 120, 240);
  const auto beam = member("rim_beam", {0, 3640, 3300}, {5460, 3640, 3300}, 120, 240);
  member("rim_beam", {0, 5460, 3300}, {5460, 5460, 3300}, 120, 240);
  for (const double x : {0.0, 3640.0, 5460.0}) member("rim_beam", {x, 60, 3300}, {x, 3580, 3300}, 120, 240);
  for (const double x : {0.0, 5460.0}) member("rim_beam", {x, 3700, 3300}, {x, 5400, 3300}, 120, 240);
  member("floor_sheathing", {0, 1820, 3324}, {3640, 1820, 3324}, 3640, 24);
  wall(ring(5460, 5460), 600, 2000);
  wall(ring(5460, 3640), 3324, 2000);
  const auto asked = [&] { return says(json::parse(windBeamSpans(m.document(), "{}")).at("missing"), "外側が下屋"); };
  EXPECT_TRUE(asked()) << windBeamSpans(m.document(), "{}");
  ok("set_eave_check", {{"wind_beams", {{beam, false}}}});  // the person: the lean-to holds it
  EXPECT_FALSE(asked());
  ok("set_eave_check", {{"wind_beams", {{beam, nullptr}}}});
  EXPECT_TRUE(asked());
  member("floor_sheathing", {3640, 1820, 3324}, {5460, 1820, 3324}, 3640, 24);  // no 吹抜け
  EXPECT_FALSE(asked());
}
