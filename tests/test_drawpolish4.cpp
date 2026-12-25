// Lane drawpolish4 (docs/lanes/drawpolish4.md): what does not fit when the frame, the slab's bars and the wall's devices are
// made as they are drawn, told on the construction set's sheets only; the 種類の表 with every slope there is.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Polish4 : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  doc::ObjectId member(const char* role, const gp_Pnt& a, const gp_Pnt& b, double width, double depth) {
    doc::Modeler::MemberSpec s;
    s.start = a, s.end = b;
    s.section.width = width, s.section.depth = depth;
    s.role = role;
    s.materialClass = "timber";
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  std::vector<doc::SiteFit> of(const std::string& kind) {
    std::vector<doc::SiteFit> out;
    for (doc::SiteFit& f : doc::siteFits(m.document()))
      if (f.kind == kind) out.push_back(std::move(f));
    return out;
  }
};
}  // namespace

TEST_F(Polish4, AStudThatDoesNotReachItsBeamIsTold) {
  member("sill", {0, 0, 60}, {3000, 0, 60}, 120, 120);     // top 120
  member("eave_beam", {0, 0, 2900}, {3000, 0, 2900}, 120, 200);  // underside 2,800
  member("stud", {500, 0, 120}, {500, 0, 2760}, 45, 105);   // 40 short
  member("stud", {1000, 0, 120}, {1000, 0, 2800}, 45, 105);  // reaches
  const auto fits = of("stud_short");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_TRUE(has(fits.front().text, "間柱 1 本") && has(fits.front().text, "上の桁に 40 mm")) << fits.front().text;
  EXPECT_TRUE(fits.front().elsewhere);
}

TEST_F(Polish4, ALongTimberWithNoJointAndAStubAreTold) {
  member("roof_beam", {0, 0, 2900}, {8226, 0, 2900}, 120, 240);
  member("roof_beam", {0, 910, 2900}, {5400, 910, 2900}, 120, 240);
  member("sill", {0, 0, 60}, {36, 0, 60}, 105, 105);
  const auto fits = of("over_stock");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_TRUE(has(fits.front().text, "小屋梁 1 本") && has(fits.front().text, "8226 mm")) << fits.front().text;
  const auto stubs = of("short_piece");
  ASSERT_EQ(stubs.size(), 1u);
  EXPECT_TRUE(has(stubs.front().text, "土台") && has(stubs.front().text, "36 mm")) << stubs.front().text;
}

TEST_F(Polish4, ABoardInTheJoistsAndAFanAwayFromTheWallsAreTold) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}})}});
  ok("create_slab", {{"outline", {{0, 0}, {3000, 0}, {3000, 3000}, {0, 3000}}}, {"top", 600}, {"thickness", 24}});
  member("joist", {500, 100, 570}, {500, 2900, 570}, 45, 60);  // its top at 1FL
  const auto fits = of("board_in_joists");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_TRUE(has(fits.front().text, "1FL") && has(fits.front().text, "24 mm 重なる")) << fits.front().text;
  EXPECT_TRUE(of("insulation_over_joist").empty());
  std::vector<std::string> slabs;
  for (const doc::Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "slab") slabs.push_back(o.id);
  ok("set_insulation", {{"ids", slabs}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65}, {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
  EXPECT_EQ(of("insulation_over_joist").size(), 1u);
  ok("create_wall", {{"points", {{0, 0}, {3000, 0}}}, {"thickness", 120}, {"base", 600}, {"height", 2400}});
  ASSERT_TRUE(m.placeDevice("exhaust_fan", gp_Pnt(1000, 60, 2700), gp_Dir(0, -1, 0), ""));
  EXPECT_TRUE(of("device_off_wall").empty());
  ASSERT_TRUE(m.placeDevice("exhaust_fan", gp_Pnt(1000, 900, 2700), gp_Dir(0, -1, 0), ""));
  EXPECT_EQ(of("device_off_wall").size(), 1u);
}

TEST_F(Polish4, TheSlabsBarsMustGoInItsThickness) {
  const json box = ok("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 150}});
  const auto plan = [&](double thickness, int layers) {
    json p;
    p["inputs"] = {{"type", "mat"}, {"slab_thickness", thickness},
                   {"rebar", {{"cover_base", 60}, {"cover_stem", 40}, {"slab", {{"bar", "D13"}, {"pitch", 300}, {"both_ways", true}, {"layers", layers}}}}}};
    EXPECT_TRUE(m.setAttribute({box.at("id").get<std::string>()}, "foundation_plan", p.dump()));
  };
  plan(150, 2);
  ASSERT_EQ(of("slab_bars").size(), 1u);
  EXPECT_TRUE(has(of("slab_bars").front().text, "52 mm")) << of("slab_bars").front().text;
  plan(200, 2);
  EXPECT_TRUE(of("slab_bars").empty());
  plan(150, 1);
  EXPECT_TRUE(of("slab_bars").empty());
}

TEST_F(Polish4, TheTypesTableHasEverySlope) {
  const json a = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"height", 3000}, {"pitch", 4}, {"kind", "hip"}});
  const json b = ok("create_roof", {{"outline", {{0, 6000}, {6000, 6000}, {6000, 8000}, {0, 8000}}}, {"height", 2500}, {"pitch", 1.5}, {"kind", "shed"}});
  ASSERT_TRUE(m.setAttribute({a.at("id").get<std::string>(), b.at("id").get<std::string>()}, "type_name", "金属屋根"));
  const draw::Table t = doc::scheduleTable(m.document(), 4);
  // (a row for each: lane housefix1)
  std::string slopes;
  for (const auto& r : t.rows) slopes += r[4] + "/";
  EXPECT_TRUE(has(slopes, "4.0") && has(slopes, "1.5")) << slopes;
}
