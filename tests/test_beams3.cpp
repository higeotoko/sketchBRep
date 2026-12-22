// Lane beams3 (docs/lanes/beams3.md): the 横架材の検討表 (保存用 only); a 母屋 whose ends rest on hip rafters is held; a missing
// ヤング係数 is named with the role to give it for.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Beams3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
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
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json of(const json& result, const std::string& id) {
    for (const auto& b : result.at("beams"))
      for (const auto& piece : b.at("beams"))
        if (piece == id) return b;
    return json();
  }
  // A 床梁 pair with columns, as beams2's: 6000 long, 4000 apart.
  void floorFrame(bool withModulus) {
    for (int line = 0; line < 2; ++line) {
      const double y = line * 4000.0;
      for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760}, 105);
      member("floor_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
    }
    json row = {{"row", "ungraded/sugi"}};
    if (withModulus) row["e"] = 7000, row["e_source"] = "試験の例";
    ok("set_beam_timber", {{"roles", {{"default", row}}}});
  }
};
}  // namespace

// A 母屋 between two hips has no 束 under it: its ends rest on the hip rafters, so it is held (it was 未評価: no support found).
TEST_F(Beams3, APurlinWhoseEndsRestOnHipRaftersIsHeld) {
  member("hip_rafter", {0, 0, 3000}, {3000, 3000, 4000}, 105, 150);
  member("hip_rafter", {6000, 0, 3000}, {3000, 3000, 4000}, 105, 150);
  const auto purlin = member("purlin", {1500, 1500, 3500}, {4500, 1500, 3500}, 105, 105);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  const json result = json::parse(allBeamChecks(m.document()));
  const json p = of(result, purlin);
  ASSERT_TRUE(p.is_object()) << result.dump().substr(0, 600);
  ASSERT_EQ(p.at("spans").size(), 1u) << p.dump().substr(0, 600);
  EXPECT_EQ(p.at("spans")[0].at("span_mm"), 3000);
  EXPECT_EQ(p.value("reason", std::string()).find("支えが"), std::string::npos) << p.at("reason");
}

// The 横架材の検討表: in the whole and the 保存用 set, not in the 提出用 set; a row per beam with the values of check_beams.
TEST_F(Beams3, TheBeamReviewTableIsASheetOfTheKeptSetOnly) {
  floorFrame(true);
  const json all = ok("check_beams");
  ASSERT_GT(all.at("beams").size(), 0u);
  const json whole = ok("check_drawing_set", {{"limit", 1}, {"purpose", "all"}});
  EXPECT_NE(whole.at("sheets").dump().find("横架材の検討表"), std::string::npos) << whole.at("sheets").dump().substr(0, 600);
  const json kept = ok("check_drawing_set", {{"limit", 1}, {"purpose", "keep"}});
  EXPECT_NE(kept.at("sheets").dump().find("横架材の検討表"), std::string::npos);
  const json submitted = ok("check_drawing_set", {{"limit", 1}, {"purpose", "submit"}});
  EXPECT_EQ(submitted.at("sheets").dump().find("横架材の検討表"), std::string::npos);
}

// A missing ヤング係数 is named with the role it is for.
TEST_F(Beams3, AMissingModulusNamesTheRoleItIsToBeGivenFor) {
  floorFrame(false);
  const json result = json::parse(allBeamChecks(m.document()));
  bool named = false;
  for (const auto& b : result.at("beams"))
    if (b.value("kind", std::string()) == "floor_beam")
      named = named || b.at("worst_span").at("deflection").get<std::string>().find("「床梁」") != std::string::npos;
  EXPECT_TRUE(named) << result.at("beams")[0].dump().substr(0, 800);
}

// docs/467 §7: the 下屋's top cells went to the upper storey's 桁 on the wall it leans on; and of a 桁 with two loads without
// a value (its roof's and the ceiling's) only the last found was named.
TEST_F(Beams3, ALeanToRoofIsNotOnTheUpperStoreysEaveAndEveryMissingLoadIsNamed) {
  const json roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 2000}, {0, 2000}})}, {"kind", "shed"}, {"height", 3000},
                                       {"slope", 4}, {"overhang", 0}, {"thickness", 100}});
  const auto low = member("eave_beam", {0, 0, 3000}, {6000, 0, 3000}, 120, 240);
  const auto high = member("eave_beam", {0, 1900, 5700}, {6000, 1900, 5700}, 120, 240);
  for (double x : {0.0, 3000.0, 6000.0}) {
    member("column", {x, 0, 0}, {x, 0, 2760}, 105);
    member("column", {x, 1900, 0}, {x, 1900, 5460}, 105);
  }
  const json result = json::parse(allBeamChecks(m.document()));
  const json l = of(result, low), h = of(result, high);
  ASSERT_TRUE(l.is_object() && h.is_object()) << result.dump().substr(0, 600);
  EXPECT_EQ(h.dump().find("屋根「"), std::string::npos) << h.dump().substr(0, 900);
  EXPECT_NE(l.dump().find("屋根「"), std::string::npos) << l.dump().substr(0, 900);
  EXPECT_NE(l.dump().find("天井の重さ"), std::string::npos) << l.dump().substr(0, 900);
}
