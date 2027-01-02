// Lane beamgap3 (docs/lanes/beamgap3.md): the loads that went to no beam: through a hip rafter, a balcony, a roof reshaped by hand, and
// those the check of the beams under the upper columns did not see. The house is made up here; the numbers are statics written out here.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct BeamGap3 : testing::Test {
  static constexpr double kSpan = 4000, kZ = 120.0 * 300 * 300 / 6, kWall = 150 + 100 + 100;  // N/m2 of wall
  Modeler m;
  api::CommandApi api{m};
  ObjectId beams[3];
  json parts = {{"ceiling", {{"row", "ceiling_board"}}}, {"wall_out:interior_board", own(100)}, {"wall_in:interior_board", own(100)},
                {"wall_out:exterior_siding", own(100)}, {"wall_in:exterior_siding", own(100)}};
  static json own(double value) { return {{"n_m2", value}, {"source", "計算テストの仮の値"}}; }
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth > 0 ? depth : width, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json checked(const std::string& id) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  double worst(const std::string& id, const char* what) {
    const json b = checked(id);
    EXPECT_TRUE(b.contains("worst_span")) << b.dump();
    if (!b.contains("worst_span")) return -1;
    return std::string(what) == "load" ? b.at("worst_span").at("load_kn").get<double>() : b.at("worst_span").at("bending").at("stress").get<double>();
  }
  json upper(const std::string& id) {
    const json all = json::parse(upperColumnBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id << all.dump().substr(0, 500);
    return json::object();
  }
  static bool says(const json& beam, const char* words) { return beam.value("missing", json::array()).dump().find(words) != std::string::npos; }
  static double row(const char* id) { return loadTableRow(id)->value; }
  // The second floor's beams (top 3000) along X, 4000 long, at y 0, 2000 and 4000, on posts at their ends.
  void floor() {
    for (int i = 0; i < 3; ++i) {
      for (const double x : {0.0, kSpan}) member("column", {x, i * 2000.0, 540}, {x, i * 2000.0, 2700});
      beams[i] = member("floor_beam", {0, i * 2000.0, 3000}, {kSpan, i * 2000.0, 3000}, 120, 300);
    }
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    loads();
  }
  void loads() { ok("set_load_inputs", {{"parts", parts}}); }
  void wall(double x0, double y0, double x1, double y1, double base, double height, const char* type = "interior_board") {
    ok("create_wall", {{"points", json::array({{x0, y0}, {x1, y1}})}, {"base", base}, {"height", height}, {"thickness", 120}, {"justification", "center"}, {"type", type}});
  }
};
}  // namespace


namespace {
// A 母屋 from a hip rafter's middle to a column, the roof on it alone; the hip on two 束, each on a 小屋梁.
struct HipOnBeams : BeamGap3 {
  ObjectId low, high, purlin;
  void build(bool posts) {
    for (const double y : {600.0, 2400.0})
      for (const double x : {0.0, kSpan}) member("column", {x, y, 540}, {x, y, 2260});
    low = member("roof_beam", {0, 600, 2500}, {kSpan, 600, 2500}, 120, 240);
    high = member("roof_beam", {0, 2400, 2500}, {kSpan, 2400, 2500}, 120, 240);
    member("hip_rafter", {0, 0, 3450}, {3000, 3000, 4450}, 105, 150);
    if (posts) {
      member("roof_post", {600, 600, 2500}, {600, 600, 3630}, 90);
      member("roof_post", {2400, 2400, 2500}, {2400, 2400, 4230}, 90);
    }
    member("column", {4500, 1500, 540}, {4500, 1500, 3895});
    purlin = member("purlin", {1500, 1500, 4000}, {4500, 1500, 4000}, 105, 105);
    const auto roof = ok("create_roof", {{"outline", json::array({{1500, 0}, {4500, 0}, {4500, 3000}, {1500, 3000}})}, {"kind", "shed"}, {"height", 3550}, {"pitch", 3}, {"eave", 0}, {"gable_eave", 0}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    loads();
  }
};
}  // namespace

// Half of the 母屋's load comes to the hip at its middle, and with the part of the roof whose rafters end on the hip itself (lane structfig1: past the
// 母屋, over the hip) goes down to the beams under it: all of the roof but what the 母屋's other end, on its column, has.
TEST_F(HipOnBeams, ThePurlinsEndComesDownTheHip) {
  build(true);
  const double whole = worst(purlin, "load");
  const json straight = json::parse(allBeamChecks(m.document())).at("straight_kn");
  const double roof = straight.at("roof").get<double>(), under = straight.at("ceiling").get<double>();
  ASSERT_GT(whole, 1.4);
  ASSERT_GT(roof, whole + 0.05);
  EXPECT_NEAR(worst(low, "load") + worst(high, "load"), roof + under - whole / 2, 0.055 * roof);  // (the 母屋 has less near the hip: its two ends are not quite half and half)
  EXPECT_GT(worst(low, "load"), whole / 4 - 0.02 * whole);
  EXPECT_GT(worst(high, "load"), whole / 4 - 0.02 * whole);
}

TEST_F(HipOnBeams, AHipOnNothingIsTold) {
  build(false);
  const json b = checked(low);
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_TRUE(says(b, "近くの隅木・谷木")) << b.at("missing").dump();
}

namespace {
struct Balcony3 : BeamGap3 {
  ObjectId front;
  void build(bool framed) {
    floor();
    if (framed) {
      for (const double x : {0.0, kSpan}) member("column", {x, -900, 540}, {x, -900, 2700});
      front = member("floor_beam", {0, -900, 3000}, {kSpan, -900, 3000}, 120, 300);
    }
    wall(0, 0, kSpan, 0, 3000, 2500);
  }
  void balcony() {
    ObjectId host;
    for (const auto& o : m.document().objects())
      if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "wall") host = o.id;
    ok("create_balcony", {{"host", host}, {"at", {2000, -500}}, {"width", 4000}, {"depth", 910}, {"top", 3000}});
  }
  void weight(double n) { ok("set_seismic_inputs", {{"others", {{"balcony", {{"value", n}, {"source", "計算テストの仮の値"}}}}}}); }
};
}  // namespace

TEST_F(Balcony3, ItsWeightIsOnTheBeamsUnderIt) {
  build(true);
  const double before = worst(front, "load") + worst(beams[0], "load");
  balcony();
  weight(600);
  // Lane structload1: its own weight comes, and the floor's 340 and the ceiling's 150 N/m2, there till now over the 4.0 x 0.9 m, go.
  EXPECT_NEAR(worst(front, "load") + worst(beams[0], "load") - before, (600 * 4.0 * 0.91 - (340 + 150) * 4.0 * 0.9) / 1000, 0.06);
}

TEST_F(Balcony3, WithNoWeightGivenTheBeamsAreNotWithin) {
  build(true);
  ASSERT_EQ(checked(front).at("status"), "within");
  balcony();
  EXPECT_EQ(checked(front).at("status"), "not_evaluated");
  EXPECT_TRUE(says(checked(front), "床と手すりの重さが入っていません"));
  EXPECT_EQ(checked(beams[2]).at("status"), "within");
}

TEST_F(Balcony3, ABalconyOnTheWallAloneIsTold) {
  build(false);
  ASSERT_EQ(checked(beams[0]).at("status"), "within");
  balcony();
  weight(600);
  EXPECT_EQ(checked(beams[0]).at("status"), "not_evaluated");
  EXPECT_TRUE(says(checked(beams[0]), "両側で受ける梁が読めない"));
  EXPECT_EQ(checked(beams[2]).at("status"), "within");
}

namespace {
struct ShapedRoof : BeamGap3 {
  ObjectId eave;
  std::string roof;
  void build() {
    parts["purlin"] = own(100);  // docs/406 その 46 A: a roof on no 母屋 asks for its timbers' weight
    floor();
    for (const double x : {0.0, kSpan})
      for (const double y : {0.0, 4000.0}) member("column", {x, y, 3000}, {x, y, 5700});
    eave = member("eave_beam", {0, 0, 5940}, {kSpan, 0, 5940}, 120, 240);
    member("eave_beam", {0, 4000, 5940}, {kSpan, 4000, 5940}, 120, 240);
    roof = ok("create_roof", {{"outline", json::array({{0, 0}, {4000, 0}, {4000, 4000}, {0, 4000}})}, {"kind", "gable"}, {"height", 5940}, {"pitch", 3}, {"eave", 300}, {"gable_eave", 0}, {"ridge", "long"}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  }
};
}  // namespace

TEST_F(ShapedRoof, ARoofPushedByHandStillLoadsItsBeams) {
  build();
  const double before = worst(eave, "load");
  ASSERT_GT(before, 1);
  ok("push_pull", {{"id", roof}, {"face", {{"normal", {1, 0, 0}}}}, {"distance", 10}});
  ASSERT_FALSE(Modeler::roofSpecIn(m.document(), roof));
  EXPECT_NEAR(worst(eave, "load"), before, before * 0.05);
  EXPECT_NE(allBeamChecks(m.document()).find("いまの形の下の面から重さを拾いました"), std::string::npos);
}

TEST_F(ShapedRoof, ARoofThatCannotBeReadIsTold) {
  build();
  ASSERT_EQ(checked(eave).at("status"), "within");
  ok("fillet_edges", {{"id", roof}, {"edges", json::array({1})}, {"radius", 10}});
  ASSERT_FALSE(Modeler::roofSpecIn(m.document(), roof));
  EXPECT_EQ(checked(eave).at("status"), "not_evaluated");
  EXPECT_TRUE(says(checked(eave), "形を手で変えていて"));
}

namespace {
// Two 胴差 on ground columns at x 1000 and 5000, 1000 past them at both ends; an upper column on the near one.
struct UnderColumn : BeamGap3 {
  ObjectId rim[2];
  void build(double depth = 300) {
    for (int i = 0; i < 2; ++i) {
      const double y = i * 3000.0;
      const auto sill = member("sill", {0, y, 540}, {6000, y, 540});
      const auto f = m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump());
      ASSERT_TRUE(f) << f.error();
      for (const double x : {1000.0, 5000.0}) member("column", {x, y, 540}, {x, y, 3000 - depth}, 105);
      rim[i] = member("rim_beam", {0, y, 3000}, {6000, y, 3000}, 120, depth);
    }
    member("column", {3000, 0, 3000}, {3000, 0, 5600}, 105);
    const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 3000}, {0, 3000}})}, {"kind", "shed"}, {"height", 5600}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 6900}, {"e_source", "試験の例"}}}}}});
    loads();
  }
  double load(const char* what) {
    const json b = upper(rim[0]);
    EXPECT_TRUE(b.at("loads").is_object()) << b.at("text");
    return b.at("loads").is_object() ? b.at("loads").value(what, 0.0) : -1;
  }
};
}  // namespace

TEST_F(UnderColumn, APartitionBesideTheBeamIsOnIt) {
  build();
  const double before = load("walls_kn");
  wall(1000, 1500, 5000, 1500, 3000, 2500);
  EXPECT_NEAR(load("walls_kn") - before, kWall * 2.5 * 4.0 / 2 / 1000, 0.05);
}

TEST_F(UnderColumn, TheEndsPastTheSupportsCount) {
  build();
  const double before = load("past_supports_kn"), shear = upper(rim[0]).at("shear").at("q_kn");
  wall(100, 0, 900, 0, 3000, 2500);
  const double n = kWall * 2.5 * 0.8 / 1000;
  EXPECT_NEAR(load("past_supports_kn") - before, n, 0.03);
  EXPECT_NEAR(upper(rim[0]).at("shear").at("q_kn").get<double>() - shear, n * 500.0 / 4000, 0.02);
}

// Lane base522 (the walk of docs/lanes/blankwalk6.md): over by the check with every beam on it, within by this one: 「超える」 had no way
// out beside it, and the depth said before, by the loads of this check only, was over again. Whatever its depth, an over says the
// depth of the check that asks for more, and with that depth it is within.
TEST_F(UnderColumn, TheDepthSaidIsEnoughForBothChecks) {
  struct One : UnderColumn {
    void TestBody() override {}
    json all;  // what check_beams says of it
    json told(double depth) {
      build(depth);
      for (const double x : {60.0, 1000.0, 2000.0, 3000.0, 4000.0, 5000.0, 5940.0}) member("floor_beam", {x, 60, 3000}, {x, 2940, 3000}, 120, 180);
      ok("create_slab", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 3000}, {0, 3000}})}, {"top", 3024}, {"thickness", 24}});
      for (double y = 400; y <= 2600; y += 200) wall(1000, y, 5000, y, 3000, 2500);  // partitions off every beam: on both beside them, whole
      all = checked(rim[0]);
      return upper(rim[0]);
    }
  };
  const auto deep = [](const json& b) {
    const std::string fix = b.value("fix", std::string()), key = "せいを ";
    return fix.find(key) == std::string::npos ? 0.0 : std::stod(fix.substr(fix.find(key) + key.size()));
  };
  int byTheOtherOnly = 0;
  std::set<double> said;
  bool within = false;
  for (double depth = 240; depth <= 800 && !within; depth += 5) {
    SCOPED_TRACE(depth);
    One h;
    const json b = h.told(depth);
    ASSERT_NE(b.at("status"), "not_evaluated") << b.at("text");
    within = b.at("status") == "within";
    if (within) break;
    EXPECT_GE(deep(b), depth) << b.at("text");
    EXPECT_GE(deep(b), deep(h.all));
    said.insert(deep(b));
    if (b.at("text").get<std::string>().find("この表では以内ですが") != std::string::npos) ++byTheOtherOnly;
  }
  EXPECT_TRUE(within);
  EXPECT_GT(byTheOtherOnly, 0) << "the example has no depth between the two checks";
  for (const double depth : said) {
    SCOPED_TRACE(depth);
    if (depth > 0) EXPECT_EQ(One().told(depth).at("status"), "within");
  }
}

// Both checks say first what 「以内」 counts and what it does not.
TEST_F(UnderColumn, WhatWithinCountsIsSaidFirst) {
  build();
  for (const json& all : {json::parse(allBeamChecks(m.document())), json::parse(upperColumnBeamChecks(m.document()))}) {
    EXPECT_EQ(all.at("assumptions")[0].get<std::string>().find("「以内」で数えている荷重"), 0u);
    EXPECT_EQ(all.at("assumptions")[1].get<std::string>().find("「以内」で数えていない荷重"), 0u);
  }
}
