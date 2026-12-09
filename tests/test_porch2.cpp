// Lane porch2 (docs/lanes/porch2.md, 例題I 抜-6・抜-7・抜-8): posts under the house's own roof, the slope (スロープ), how they
// count (令2条1項2号: the posts' and the building's walls' centre lines with the wall's, 神奈川県取扱基準 図2-9), the slope's
// law rows (令26条・23条・25条, read on e-Gov 2026-12-09), the porches' post footings and terrace foundations in the
// foundation plan with a pile under a terrace, and the interior stems' own size. On houses of the tests' own (an L with a
// wing standing out by the porch, a plain box), not an example's.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationOutdoor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Porch2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string north;  // the main block's north wall (with the door)
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // An L: the main block 5460 x 3640 and a wing on its north-east (X 3640..5460, Y 3640..5000), as a bathroom stands out;
  // a door 800 x 2000 in the main block's north wall (X 2730). GL 0, 1FL 600. With `roof`: one shed roof over all of
  // X 0..5460 × Y 0..5000 (the porch's and the slope's place included), eaves 450, verges 400.
  void house(bool roof) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 3640}, {3640, 3640}, {3640, 5000}, {5460, 5000}, {5460, 0}, {0, 0}})},
                                      {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    north = w.at("ids")[1];
    ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {2730, 3640, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    if (roof)
      ok("create_roof", {{"outline", json::array({{0, 0}, {5460, 0}, {5460, 5000}, {0, 5000}})}, {"kind", "shed"}, {"height", 3300},
                         {"pitch", 2}, {"fall", {-1, 0}}, {"eave", 450}, {"gable_eave", 400}});
  }
  json porch(const std::string& id) {
    const json all = ok("porches");
    for (const auto& p : all.at("porches"))
      if (p.at("id") == id) return p;
    return json();
  }
  double building() { return ok("area_table").at("building_area").get<double>() * 1e6; }
  json row(int stage, const std::string& item) {
    const json all = ok("permit_checks", {{"stage", stage}}).at("rows");
    for (const auto& r : all)
      if (r.at("item") == item) return r;
    return json();
  }
  // The porch in front of the door, X 1820..3640, out to Y 5000 (the wing's north wall line), a post at its west front
  // corner; the slope down westwards from it with a post at X 0 on its outer edge.
  std::pair<std::string, std::string> porchAndSlope() {
    std::string porchId = ok("make_porch", {{"host", north}, {"opening", 1}, {"width", 1820}, {"depth", 1300}, {"steps", 0}}).at("id");
    const double behind = porch(porchId).at("behind").get<double>();
    porchId = ok("change_porch", {{"id", porchId}, {"depth", 1360 - behind}, {"posts", json::array({{{"at", {1820, 5000}}}})}}).at("id");
    const json slope = ok("make_slope", {{"porch", porchId}, {"side", "right"}, {"rails", "outer"}, {"posts", json::array({{{"at", {0, 5000}}}})}});
    return {porchId, slope.at("id")};
  }
};
}  // namespace

// Under the roof: the porch's post, the slope's post and the wing's west wall, with the wall line, enclose X 0..3640 ×
// Y 3640..5000 (what 例題I's 原図 counts as 「A」 3.88 × 1.365); beyond the posts the roof's overhang (under 1 m) is nothing.
TEST_F(Porch2, PostsUnderTheRoofEncloseWithTheBuildingsWall) {
  house(true);
  const double base = building();
  EXPECT_NEAR(base, 5460.0 * 3640 + 1820.0 * 1360, 2.0);
  const auto [porchId, slopeId] = porchAndSlope();
  const json p = porch(porchId), s = porch(slopeId);
  EXPECT_FALSE(p.value("roof", std::string()).empty()) << p.dump();
  EXPECT_EQ(s.value("type", std::string()), "slope");
  EXPECT_EQ(s.value("gradient", std::string()), "1/12");
  EXPECT_NEAR(s.value("length", 0.0), 420.0 * 12, 1.0);  // the landing at GL+420 (the door's foot − 180)
  EXPECT_TRUE(p.at("problems").empty() && s.at("problems").empty()) << p.dump() << s.dump();
  // The porch takes X 1820..3640 (to the wing's wall), the slope X 0..1820 (its post to the porch's).
  EXPECT_NEAR(p.at("building_area").value("counted_m2", 0.0), 1820.0 * 1360 / 1e6, 1e-4) << p.dump();
  EXPECT_NEAR(s.at("building_area").value("counted_m2", 0.0), 1820.0 * 1360 / 1e6, 1e-4) << s.dump();
  EXPECT_NEAR(building(), base + 3640.0 * 1360, 5.0);
  EXPECT_NE(p.at("building_area").value("text", std::string()).find("主屋の屋根の下"), std::string::npos);
  EXPECT_EQ(p.at("floor_area").value("counted_m2", -1.0), 0.0);
  EXPECT_EQ(s.at("floor_area").value("counted_m2", -1.0), 0.0);
  // The rows: stage 6 counts them, stage 10 has the slope's law row.
  EXPECT_EQ(row(6, "スロープ 1 の建築面積").value("state", std::string()), "入れる");
  const json law = row(10, "スロープ 1（法令）");
  ASSERT_FALSE(law.is_null());
  EXPECT_EQ(law.value("state", std::string()), "要確認");  // 粗面 not given; the region's ordinance not known
  const std::string d = law.value("details", std::string());
  EXPECT_NE(d.find("令26条1項一号"), std::string::npos);
  EXPECT_NE(d.find("1 m 以下で、同条4項により適用しない"), std::string::npos);
  EXPECT_NE(d.find("福祉のまちづくり条例"), std::string::npos);
  // Steeper than 1/8: 規定外 and an attention.
  ok("change_porch", {{"id", slopeId}, {"gradient", 6}, {"non_slip", true}});
  std::string again;
  const json listed = ok("porches");  // kept: a range-for over a temporary's member would dangle
  for (const auto& q : listed.at("porches"))
    if (q.value("type", std::string()) == "slope") again = q.at("id");
  const json steep = row(10, "スロープ 1（法令）");
  EXPECT_EQ(steep.value("state", std::string()), "規定外");
  EXPECT_TRUE(steep.value("attention", false));
  EXPECT_NEAR(porch(again).value("length", 0.0), 420.0 * 6, 1.0);
}

// A porch made again takes its slope along (the slope's landing is the new porch; one undo step for both).
TEST_F(Porch2, ALandingMadeAgainTakesItsSlope) {
  house(true);
  const auto [porchId, slopeId] = porchAndSlope();
  const auto before = m.history().revision();
  const std::string again = ok("change_porch", {{"id", porchId}, {"top", 350}}).at("id");
  json slope;
  const json listed = ok("porches");
  for (const auto& q : listed.at("porches"))
    if (q.value("type", std::string()) == "slope") slope = q;
  ASSERT_FALSE(slope.is_null());
  EXPECT_EQ(slope.value("landing", std::string()), again);
  EXPECT_NEAR(slope.value("rise", 0.0), 350.0, 0.5);
  EXPECT_TRUE(slope.at("problems").empty()) << slope.dump();
  ok("undo");
  EXPECT_EQ(m.history().revision(), before);
  EXPECT_NE(m.document().find(slopeId), nullptr);
  EXPECT_NE(m.document().find(porchId), nullptr);
}

// No roof: a slope (and a porch with no canopy and no roof) is not counted (法2条1号の読み); posts are refused there.
TEST_F(Porch2, NoRoofNoCountAndNoPosts) {
  house(false);
  const double base = building();
  const std::string porchId = ok("make_porch", {{"host", north}, {"opening", 1}, {"width", 1820}, {"steps", 0}}).at("id");
  const json slope = ok("make_slope", {{"porch", porchId}, {"side", "front"}, {"rails", "both"}, {"gradient", "1/10"}});
  EXPECT_NEAR(building(), base, 2.0);
  const json s = slope.at("porch");
  EXPECT_EQ(s.at("building_area").value("text", std::string()).rfind("数えない", 0), 0u) << s.dump();
  EXPECT_EQ(s.value("gradient", std::string()), "1/10");
  EXPECT_FALSE(run("make_slope", {{"porch", porchId}, {"side", "left"}, {"posts", "high"}}).value("ok", true));
  EXPECT_FALSE(run("make_porch", {{"host", north}, {"opening", 1}, {"posts", "front_left"}}).value("ok", true));
  // A slope from a slope, or with no landing: refused.
  EXPECT_FALSE(run("make_slope", {{"porch", slope.at("id")}}).value("ok", true));
  EXPECT_FALSE(run("make_slope", {{"porch", "nothing"}}).value("ok", true));
}

// The foundation plan: the porch's post footings and the terrace under its floor (a pile under the terrace accepted, one off
// everything refused), the interior stems at their own width, the rows and the section detail.
TEST_F(Porch2, FootingsTerraceAPileUnderItAndInteriorStems) {
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1},
                                                   {"interior_sills", json::array({{{"from", {2, 0}}, {"to", {2, 3}}}})}}},
                                       {"preview", false},
                                       {"expected_revision", m.history().revision()}});
  const std::string frame = f.at("frame");
  const auto plan = [&](json extra, const std::string& replace = {}) {
    json inputs = {{"type", "mat"}, {"frame", frame}};
    inputs.merge_patch(extra);
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!replace.empty()) args["replace"] = replace;
    return ok("generate_foundation", args);
  };
  const json plain = plan(json::object());
  const std::string root = plain.at("foundation");
  const double stems = plain.at("quantities").at("foundation_stem").at("volume_m3").get<double>();
  const json inner = plan({{"inner_stem_width", 120}, {"inner_stem_height", 340}}, root);
  const double thinner = inner.at("quantities").at("foundation_stem").at("volume_m3").get<double>();
  const json report = ok("check_foundation", {{"foundation", root}}).at("plans")[0];
  int inners = 0;
  for (const auto& s : report.at("sources")) inners += s.value("inner", false) ? 1 : 0;
  ASSERT_GT(inners, 0) << report.dump().substr(0, 1500);
  EXPECT_LT(thinner, stems);
  EXPECT_NEAR(inner.at("inputs").value("inner_stem_width", 0.0), 120.0, 1e-9);
  // A wall with a door on the frame's north side, a porch with posts under a canopy in front of it.
  const json w = ok("create_wall", {{"points", json::array({{0, 2730}, {3640, 2730}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  const std::string wall = w.at("ids")[0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, 1, 0}}, {"at", {1820, 2730, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  const json made = ok("make_porch", {{"host", wall}, {"opening", 1}, {"width", 1600}, {"depth", 1200}, {"steps", 0}, {"posts", "front_corners"},
                                      {"canopy", {{"depth", 1400}}}});
  const json withPorch = plan({{"porch_footings", {{"post", {{"rebar", "D13-4本束ね"}, {"hardware", "PB-33"}}}}}}, root);
  EXPECT_TRUE(withPorch.at("quantities").contains("foundation_post_footing")) << withPorch.dump().substr(0, 1500);
  EXPECT_TRUE(withPorch.at("quantities").contains("foundation_terrace"));
  // A pile in the middle of the porch: under the terrace (例題I の P23); one far off: refused.
  const double yMid = 2730 + 600;
  const json piled = plan({{"piles", {{"spec", {{"kind", "steel_pipe"}, {"pipe_d", 114.3}, {"pipe_t", 4.5}, {"length", 3000}, {"source", "テストの杭の図"}}},
                                      {"at", json::array({{0, 0}, {1820, yMid}})}}}},
                          root);
  EXPECT_EQ(piled.at("piles").value("count", 0), 2);
  EXPECT_FALSE(run("generate_foundation", {{"replace", root}, {"preview", false}, {"expected_revision", m.history().revision()},
                                           {"inputs", {{"piles", {{"at", json::array({{0, 0}, {1820, 9000}})}}}}}})
                   .value("ok", true));
  // The rows and the drawings.
  const json table = ok("foundation_ground_table");
  const std::string text = table.dump();
  EXPECT_NE(text.find("独立柱の基礎"), std::string::npos);
  EXPECT_NE(text.find("テラス基礎"), std::string::npos);
  EXPECT_NE(text.find("内部の立上りの厚さ"), std::string::npos);
  const auto detail = outdoorFoundationDetailView(m.document());
  ASSERT_TRUE(detail.has_value());
  EXPECT_EQ(detail->spec.title, "構造詳細図（独立柱の基礎・テラス基礎の断面）");
  bool rebar = false;
  for (const auto& b : detail->bracingMarks) rebar |= b.text.find("D13-4本束ね") != std::string::npos;
  EXPECT_TRUE(rebar);
  // The porch changed after: the plan says it needs making again.
  ok("change_porch", {{"id", made.at("id")}, {"shift", 100}});
  const json after = ok("check_foundation", {{"foundation", root}}).at("plans")[0];
  EXPECT_EQ(after.value("status", std::string()), "needs_regeneration") << after.dump().substr(0, 800);
}
