// Lane structbase2 (docs/lanes/structurecalc.md): a section given to one piece of a frame is on that piece, or refused with the reason:
// never told as done with nothing changed (the floor beam a stair's opening cuts was).
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct StructBase2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  void SetUp() override {
    const json r = call("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 5}, {"storeys", 2},
                                                      {"floor_openings", json::array({{{"storey", 2}, {"x", {0, 2}}, {"y", {1, 3}}}})}}}});
    ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 900);
  }
  const doc::Object* byKey(const std::string& key) {
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second == key) return &o;
    return nullptr;
  }
};
}  // namespace

TEST_F(StructBase2, ASectionIsOnThePieceOrRefusedWithTheReason) {
  std::map<std::string, std::string> tries;  // one piece of each kind, whole and cut by the opening -> its key
  for (const auto& o : m.document().objects()) {
    const auto key = o.attributes.find("frame_key"), kind = o.attributes.find("kind");
    if (key == o.attributes.end() || kind == o.attributes.end() || o.attributes.count("display_only")) continue;
    if (const auto stuff = o.attributes.find("material_class"); stuff == o.attributes.end() || stuff->second != "timber") continue;
    const bool cut = key->second.find("/opening/") != std::string::npos;
    tries.emplace(kind->second + (cut ? " (cut)" : ""), key->second);
  }
  ASSERT_TRUE(tries.count("floor_beam (cut)")) << json(tries).dump();
  int made = 0, refused = 0;
  for (const auto& [what, key] : tries) {
    const doc::Object* o = byKey(key);
    ASSERT_TRUE(o) << key;
    const std::size_t depth = m.history().undoCount();
    const json r = call("set_frame_member_sections", {{"members", {o->id}}, {"section", "TIMBER-105x300"}});
    if (r.value("ok", false)) {
      ++made;
      const doc::Object* now = byKey(key);
      ASSERT_TRUE(now) << what << " " << key;
      ASSERT_TRUE(now->attributes.count("section_override")) << what << " " << key << ": told as done, not made";
      EXPECT_EQ(now->attributes.at("section_override"), "TIMBER-105x300") << what << " " << key;
      ASSERT_TRUE(m.history().undo()) << what;
    } else {
      ++refused;
      EXPECT_NE(what, "floor_beam (cut)") << r.dump();
      EXPECT_GT(r.dump().size(), 60u) << what;
      EXPECT_EQ(m.history().undoCount(), depth) << what;
    }
  }
  EXPECT_GT(made, 0);
  EXPECT_GT(refused, 0);
}

TEST_F(StructBase2, APieceChangedByHandIsRefusedNotPassedOver) {
  std::string key;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); key.empty() && k != o.attributes.end() && k->second == "roof_beam" && o.attributes.count("frame_key"))
      key = o.attributes.at("frame_key");
  ASSERT_FALSE(key.empty());
  doc::Modeler::MemberChange change;
  change.depth = 180;
  ASSERT_TRUE(m.changeMember(byKey(key)->id, change));
  const doc::Object* o = byKey(key);
  ASSERT_TRUE(o);
  const json r = call("set_frame_member_sections", {{"members", {o->id}}, {"section", "TIMBER-105x300"}, {"on_modified", "preserve"}});
  EXPECT_FALSE(r.value("ok", false)) << r.dump().substr(0, 600);
  EXPECT_NE(r.dump().find("change_member"), std::string::npos) << r.dump().substr(0, 600);
}

// ---- the shear of a beam and what its joints take: by hand (docs/lanes/structurecalc.md)

namespace {
// Two floors of 4 m x 4 m. The lower: girders along X (y 0 and 4000) on posts at the corners, beams along Y between them at x 0, 2000 and
// 4000. The middle one is on the girders alone; the ones at the edges end over the corner posts.
struct JointForce : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  doc::ObjectId edge, across, girder;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  doc::ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 120) {
    doc::Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void SetUp() override {
    ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 540}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
    for (double x : {0.0, 4000.0})
      for (double y : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2700});
    for (double y : {0.0, 4000.0}) {
      const auto id = member("rim_beam", {0, y, 3000}, {4000, y, 3000}, 120, 300);
      if (y == 0) girder = id;
    }
    for (double x : {0.0, 2000.0, 4000.0}) {
      const auto id = member("floor_beam", {x, 60, 3000}, {x, 3940, 3000}, 120, 240);
      if (x == 0) edge = id;
      if (x == 2000) across = id;
    }
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "計算テストの仮の値"}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "計算テストの仮の値"}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
    json joints = json::object();
    for (const char* k : {"beam", "corner", "splice", "through_column"}) joints[k] = {{"sizes", json::array({{{"b_mm", 100}, {"d_mm", 200}}})}, {"source", "計算テストの仮の値"}};
    ok("set_beam_detail", {{"joints", joints}});
  }
  // The floor above: a post right over each end of the three beams, and a beam along Y on each pair.
  void upper() {
    for (double x : {0.0, 2000.0, 4000.0}) {
      for (double y : {0.0, 4000.0}) member("column", {x, y, 3000}, {x, y, 5760});
      member("floor_beam", {x, 0, 6000}, {x, 4000, 6000}, 120, 240);
    }
  }
  static json of(const json& rows, const doc::ObjectId& id) {
    for (const auto& b : rows)
      if (b.at("ids").dump().find("\"" + id + "\"") != std::string::npos) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  json span(const doc::ObjectId& id) { return of(ok("beam_detail_checks").at("beams"), id).at("spans").at(0); }
  static json shear(const json& span, const char* where, const char* which = "long_always") {
    for (const auto& c : span.at("checks"))
      if (c.at("what") == "shear" && c.at("where") == where && c.at("case") == which) return c;
    ADD_FAILURE() << where << " not in " << span.dump().substr(0, 3000);
    return {{"value", -1}, {"name", ""}, {"text", ""}};
  }
  double memberKn(const doc::ObjectId& id) {
    const json row = of(ok("member_checks").at("members"), id);
    for (const auto& c : row.at("cases"))
      if (c.at("label") == "長期・常時") return c.at("shear").is_object() ? c.at("shear").at("q_kn").get<double>() : -2;
    return -1;
  }
  // kN at an end of a 4 m beam that carries `width` mm of a floor.
  static double floorKn(double width) {
    const auto row = [](const char* id) { return doc::loadTableRow(id)->value; };
    return (row("floor_tatami") + row("floor_beam_4m") + row("ceiling_board") + 1800) * width / 1e6 * 4000 / 2 / 1000;
  }
};
}  // namespace

// Nothing over the supports: the joint takes the beam's own shear, whatever holds it.
TEST_F(JointForce, WithNothingOverTheSupportsBothAreTheSame) {
  for (const auto& [id, width] : {std::pair<doc::ObjectId, double>{edge, 1000}, {across, 2000}}) {
    const json s = span(id);
    EXPECT_NEAR(shear(s, "始端").at("value").get<double>(), floorKn(width), 0.02);
    EXPECT_NEAR(memberKn(id), floorKn(width), 0.02);
    EXPECT_FALSE(shear(s, "始端").contains("why"));
  }
}

// A post right over each end: over a post its load goes straight down; on a beam alone the joint takes it too, and says why.
TEST_F(JointForce, APostOverTheEndIsTheJointsOnlyWhereABeamHoldsIt) {
  upper();
  json s = span(edge);
  for (const char* where : {"start", "end"}) {
    EXPECT_EQ(s.at("ends").at(where).at("held_by"), "post");
    EXPECT_EQ(s.at("ends").at(where).at("takes"), "side");
  }
  EXPECT_NEAR(shear(s, "始端").at("value").get<double>(), floorKn(1000), 0.02);
  EXPECT_NEAR(shear(s, "終端").at("value").get<double>(), floorKn(1000), 0.02);
  EXPECT_FALSE(shear(s, "始端").contains("why"));
  EXPECT_NEAR(memberKn(edge), floorKn(1000), 0.02);

  s = span(across);
  EXPECT_EQ(s.at("ends").at("start").at("held_by"), "beam");
  EXPECT_EQ(s.at("ends").at("start").at("takes"), "reaction");
  for (const char* where : {"始端", "終端"}) {
    const json c = shear(s, where);
    EXPECT_EQ(c.at("name"), "仕口が受ける力");
    EXPECT_NEAR(c.at("value").get<double>(), 2 * floorKn(2000), 0.04);  // its own floor's and the post's
    EXPECT_NEAR(c.at("member_kn").get<double>(), floorKn(2000), 0.02);
    EXPECT_NE(c.at("why").get<std::string>().find("下が柱でなく梁"), std::string::npos) << c;
  }
  EXPECT_NEAR(memberKn(across), floorKn(2000), 0.02);
  // the 耐風梁 is a member: the beam's own shear
  EXPECT_NEAR(s.at("level_time").at("shear_kn").get<double>(), floorKn(2000), 0.02);

  // the screen's list: two names, and the reason beside the greater one
  bool joint = false, own = false;
  const json told = of(ok("member_results").at("members"), across);
  for (const auto& f : told.at("findings")) {
    EXPECT_NE(f.at("what"), "せん断");
    if (f.at("what") == "仕口が受ける力") {
      joint = true;
      EXPECT_TRUE(f.contains("why")) << f;
    }
    if (f.at("what") == "梁のせん断") {
      own = true;
      EXPECT_FALSE(f.contains("why")) << f;
    }
  }
  EXPECT_TRUE(joint && own);
}

// On the side of a post that goes on up: not over it, so the whole reaction.
TEST_F(JointForce, TheSideOfAThroughPostIsNotOverAPost) {
  for (double y : {8000.0, 10000.0}) {
    member("through_column", {0, y, 540}, {0, y, 5700});
    member("column", {4000, y, 540}, {4000, y, 2700});
  }
  const auto id = member("floor_beam", {60, 8000, 3000}, {4000, 8000, 3000}, 120, 300);
  member("floor_beam", {60, 10000, 3000}, {4000, 10000, 3000}, 120, 300);
  const json ends = span(id).at("ends");
  EXPECT_EQ(ends.at("start").at("held_by"), "through");
  EXPECT_EQ(ends.at("start").at("takes"), "reaction");
  EXPECT_EQ(ends.at("end").at("takes"), "side");
}
