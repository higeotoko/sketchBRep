// Lane wood1 (docs/lanes/wood1.md): the Young's modulus of a grade comes from the JAS (never from a notice), and a
// glulam grade is a row of the timber table. Sawn timber of a 目視等級 / 無等級 has no JAS E: it stays 未評価.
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
struct Wood1 : testing::Test {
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
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth;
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
  ObjectId rim0;
  void frame() {  // a floor beam 6000 long on three columns: spans of 3000, D/l = 1/12.5 (the deflection is to be shown)
    for (int line = 0; line < 2; ++line) {
      const double y = line * 4000.0;
      for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760}, 105, 105);
      const ObjectId id = member("floor_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
      if (line == 0) rim0 = id;
    }
  }
  json beam() {
    const json result = json::parse(allBeamChecks(m.document()));
    for (const auto& b : result.at("beams"))
      for (const auto& piece : b.at("beams"))
        if (piece == rim0) return b;
    return json();
  }
  json tableRow(const std::string& id) {
    const json all = ok("beam_timber"), table = all.at("table");  // named values: a temporary's range dangles
    for (const auto& r : table)
      if (r.at("id") == id) return r;
    return json();
  }
  json role(const std::string& name) {
    const json all = ok("beam_timber"), roles = all.at("roles");
    for (const auto& r : roles)
      if (r.at("role") == name) return r;
    return json();
  }
};
}  // namespace

// 製材の日本農林規格 第6条: E70 is 5.9 GPa or more (and under 7.8): the lower limit is the design value.
TEST_F(Wood1, ASawnMachineGradeCarriesTheJasLowerLimitWithItsSource) {
  const json r = tableRow("machine/sugi/E70");
  ASSERT_TRUE(r.is_object());
  EXPECT_EQ(r.at("e_low").get<double>(), 5900);
  EXPECT_TRUE(r.at("e_mean").is_null());  // sawn timber's JAS gives a range, no mean
  EXPECT_NE(r.at("e_source").get<std::string>().find("製材の日本農林規格"), std::string::npos);
  EXPECT_EQ(tableRow("machine/hinoki/E150").at("e_low").get<double>(), 13700);
  EXPECT_EQ(tableRow("machine/hinoki/E90").at("e_low").get<double>(), 7800);
}

// 目視等級・無等級: the JAS gives no E.
TEST_F(Wood1, VisualAndUngradedSawnTimberHaveNoE) {
  EXPECT_TRUE(tableRow("ungraded/sugi").at("e_low").is_null());
  EXPECT_TRUE(tableRow("visual/sugi/ko1").at("e_low").is_null());
}

// 集成材の日本農林規格 表15: E120-F330 has 平均値 12.0 and 下限値 10.0 GPa. Lane wood2: Fb is the notice's, Fs by the lamina.
TEST_F(Wood1, GlulamGradesAreRowsWithE) {
  const json r = tableRow("glulam/sym/E120-F330");
  ASSERT_TRUE(r.is_object());
  EXPECT_EQ(r.at("kind"), "集成材");
  EXPECT_EQ(r.at("e_mean").get<double>(), 12000);
  EXPECT_EQ(r.at("e_low").get<double>(), 10000);
  EXPECT_EQ(r.at("fb"), 33.0);
  EXPECT_TRUE(r.at("fs").is_null());
  EXPECT_EQ(tableRow("glulam/asym/E160-F480").at("e_low").get<double>(), 13500);
  EXPECT_EQ(tableRow("glulam/same/E190").at("e_low").get<double>(), 16000);
}

// A machine grade fills the E; the beam's deflection is then worked out. Before: 未評価 for want of E.
TEST_F(Wood1, AMachineGradeFillsETheDeflectionIsWorkedOut) {
  frame();
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  json b = beam();
  ASSERT_EQ(b.at("status"), "not_evaluated") << b.dump().substr(0, 600);
  EXPECT_NE(b.at("reason").get<std::string>().find("ヤング係数"), std::string::npos);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
  const json role0 = role("default");
  EXPECT_EQ(role0.at("e").get<double>(), 5900);
  EXPECT_NE(role0.at("text").get<std::string>().find("下限"), std::string::npos);
  b = beam();
  EXPECT_NE(b.at("status"), "not_evaluated") << b.dump().substr(0, 800);
  EXPECT_EQ(b.at("worst_span").at("deflection").get<std::string>().find("未評価"), std::string::npos) << b.dump().substr(0, 800);
}

// The person's own E (with its source) still wins over the grade's.
TEST_F(Wood1, AnOwnEWinsOverTheGrade) {
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", "試験成績書"}}}}}});
  EXPECT_EQ(role("default").at("e").get<double>(), 7000);
}

// A glulam grade alone gives E and Fb but no Fs: still 未評価, naming the notice (its Fs is by the lamina: lane wood2). With the person's own
// Fb / Fs and source the beam is checked, with E from the JAS grade.
TEST_F(Wood1, AGlulamGradeNeedsItsStrengthFromThePerson) {
  frame();
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "glulam/sym/E120-F330"}}}}}});
  json b = beam();
  ASSERT_EQ(b.at("status"), "not_evaluated") << b.dump().substr(0, 600);
  EXPECT_NE(b.at("reason").get<std::string>().find("告示第1024号"), std::string::npos);
  EXPECT_EQ(role("default").at("e").get<double>(), 10000);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "glulam/sym/E120-F330"}, {"fb", 30.0}, {"fs", 3.0}, {"source", "確認申請の材料表"}}}}}});
  b = beam();
  EXPECT_NE(b.at("status"), "not_evaluated") << b.dump().substr(0, 800);
}

// A 告示1452号 row cannot take a different Fb next to it; a missing grade is named.
TEST_F(Wood1, ARowOfTheNoticeStillTakesNoOwnStrength) {
  const json r = run("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"fb", 30.0}, {"fs", 3.0}, {"source", "x"}}}}}});
  EXPECT_FALSE(r.value("ok", true));
}
