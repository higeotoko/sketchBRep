// Lane loads1 (docs/lanes/loads1.md) and the owner's decision of 2026-12-21 (docs/406 その 13: 「読み替えはやめて未評価に戻して」):
// the parts the 令第84条 table does not name (化粧スレート・サイディング・せっこうボード・天井) are NOT read as another row. The beam
// stays 「未評価」 with the missing row named, and is worked out once the person picks a row or gives a value with its source.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Loads1 : testing::Test {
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
  // A beam test's frame (as test_beamcheck's) with a 化粧スレート roof, and no ceiling given.
  void frame(const std::string& roofType, double beamDepth = 300) {
    for (int line = 0; line < 2; ++line) {
      const double y = line * 3000.0;
      const auto sill = member("sill", {0, y, 540}, {6000, y, 540});
      auto f = m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump());
      ASSERT_TRUE(f) << f.error();
      member("column", {1000, y, 540}, {1000, y, 3000 - beamDepth}, 105);
      member("column", {5000, y, 540}, {5000, y, 3000 - beamDepth}, 105);
      member("rim_beam", {0, y, 3000}, {6000, y, 3000}, 120, beamDepth);
    }
    member("floor_beam", {3000, 0, 3000}, {3000, 3000, 3000}, 120, 240);
    const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 3000}, {0, 3000}})}, {"kind", "shed"}, {"height", 5600},
                                          {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}}).at("id");
    if (!roofType.empty()) ok("set_roof_type", {{"ids", json::array({roof})}, {"type", roofType}});
    member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
  }
  json beams() { return json::parse(upperColumnBeamChecks(m.document())); }
  json part(const std::string& key) {
    const json report = json::parse(loadInputsReport(m.document()));
    for (const auto& p : report.at("parts"))
      if (p.at("key") == key) return p;
    return json();
  }
};
}  // namespace

TEST_F(Loads1, ARoofTheTableDoesNotNameIsNotReadAsAnotherRowAndTheBeamStaysUnevaluatedNamingIt) {
  frame("slate");
  const json all = beams();
  ASSERT_EQ(all.at("beams").size(), 1u) << all.dump().substr(0, 600);
  const json b = all.at("beams")[0];
  EXPECT_EQ(b.at("status"), "not_evaluated") << b.dump().substr(0, 600);
  EXPECT_NE(b.at("reason").get<std::string>().find("屋根"), std::string::npos) << b.at("reason");
  const json roof = part("roof:slate"), ceiling = part("ceiling");
  EXPECT_EQ(roof.at("from"), "none");
  EXPECT_TRUE(roof.at("n_m2").is_null());
  EXPECT_EQ(ceiling.at("from"), "none");
  for (const auto& a : all.at("assumptions")) EXPECT_EQ(a.get<std::string>().find("読み替え"), std::string::npos) << a;
  // the person's row and value: worked out
  ok("set_load_inputs", {{"parts", {{"roof:slate", {{"n_m2", 250}, {"source", "製品のカタログ（例）"}}}, {"ceiling", {{"row", "ceiling_board"}}}}}});
  EXPECT_NE(beams().at("beams")[0].at("status"), "not_evaluated");
}

TEST_F(Loads1, WhatThePersonChoosesReplacesTheReadingAndAKnownRowIsNotAReading) {
  frame("slate");
  ok("set_load_inputs", {{"parts", {{"roof:slate", {{"n_m2", 250}, {"source", "製品のカタログ（例）"}}}, {"ceiling", {{"row", "ceiling_plaster"}}}}}});
  EXPECT_EQ(part("roof:slate").at("from"), "given");
  EXPECT_EQ(part("roof:slate").at("n_m2"), 250);
  EXPECT_EQ(part("ceiling").at("n_m2"), 390);
  // a roof the table names (金属板→薄鉄板) is the table's own default, not a reading
  const auto metal = ok("create_roof", {{"outline", json::array({{0, 4000}, {6000, 4000}, {6000, 7000}, {0, 7000}})}, {"kind", "shed"}, {"height", 5600}, {"pitch", 3}}).at("id");
  ok("set_roof_type", {{"ids", json::array({metal})}, {"type", "metal_standing_seam"}});
  EXPECT_EQ(part("roof:metal_standing_seam").at("from"), "default");
}

TEST_F(Loads1, AWallTypeTheTableDoesNotNameIsNotReadEither) {
  ok("create_wall", {{"points", json::array({{0, 0}, {4000, 0}})}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  ok("create_wall", {{"points", json::array({{0, 2000}, {4000, 2000}})}, {"type", "interior_board"}, {"base", 0}, {"height", 2700}});
  EXPECT_EQ(part("wall_out:exterior_siding").at("from"), "none");
  EXPECT_EQ(part("wall_in:exterior_siding").at("from"), "none");
  EXPECT_TRUE(part("wall_out:interior_board").at("n_m2").is_null());
  EXPECT_TRUE(part("wall_in:interior_board").at("n_m2").is_null());
  // a lath-mortar wall keeps the table's own row outside
  ok("create_wall", {{"points", json::array({{0, 4000}, {4000, 4000}})}, {"type", "exterior_lath_mortar"}, {"base", 0}, {"height", 2700}});
  EXPECT_EQ(part("wall_out:exterior_lath_mortar").at("from"), "default");
}

// What no row can be read from stays 未評価, and the check names it (never a value made up).
TEST_F(Loads1, ARoofWithNoRowToReadStaysUnevaluatedAndIsNamed) {
  frame("");  // a roof with no 屋根の構成: no row can be read for it, nothing is made up
  EXPECT_EQ(part("roof:").at("from"), "none");
  const json all = beams();
  ASSERT_EQ(all.at("beams").size(), 1u);
  const json b = all.at("beams")[0];
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(b.at("reason").get<std::string>().find("屋根"), std::string::npos) << b.at("reason");
  // given by the person: worked out
  ok("set_load_inputs", {{"parts", {{"roof:", {{"n_m2", 260}, {"source", "製品のカタログ（例）"}}}, {"ceiling", {{"row", "ceiling_board"}}}}}});
  EXPECT_NE(beams().at("beams")[0].at("status"), "not_evaluated");
}

// An NG ends with a way out: the depth that would carry it, a shorter span or a stronger timber.
TEST_F(Loads1, ABeamThatIsOverEndsWithAWayOut) {
  frame("slate", 150);
  ok("set_load_inputs", {{"parts", {{"roof:slate", {{"n_m2", 250}, {"source", "製品のカタログ（例）"}}}, {"ceiling", {{"row", "ceiling_board"}}}}}});
  const json b = beams().at("beams")[0];
  ASSERT_EQ(b.at("status"), "over") << b.dump().substr(0, 800);
  ASSERT_TRUE(b.contains("fix")) << b.dump().substr(0, 800);
  const std::string fix = b.at("fix");
  EXPECT_NE(fix.find("せいを"), std::string::npos) << fix;
  EXPECT_NE(fix.find("途中に柱・梁を足して"), std::string::npos) << fix;
  // the depth named does carry it: worked again with that depth
  const auto at = fix.find("せいを ");
  const double need = std::stod(fix.substr(at + std::string("せいを ").size()));
  EXPECT_GT(need, 150);
  EXPECT_NE(b.at("text").get<std::string>().find("直し方"), std::string::npos);
}
