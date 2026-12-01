// A1-15: joint marks (継手の印) only on roles that are spliced. Vertical members (通し柱・管柱・間柱・
// 小屋束・床束) and floor sheets are one piece between two horizontal members, so the frame generator
// gives them no joint mark however long they are, and the take-off counts a longer one as one long piece.
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const std::set<std::string> kJointless = {"through_column", "column", "stud", "roof_post", "floor_post",
                                          "floor_sheathing"};

struct FrameJoints : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json frame(json inputs = json::object()) {
    json args{{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    const auto r = json::parse(api.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  // Role of every frame member by its recipe key, and the joint marks by the key of their member.
  std::map<std::string, std::string> roles() const {
    std::map<std::string, std::string> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind"))
        out[o.attributes.at("frame_key")] = o.attributes.at("kind");
    return out;
  }
  std::map<std::string, int> jointsByRole() const {
    const auto byKey = roles();
    std::map<std::string, int> out;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("frame_key")) continue;
      const std::string& key = o.attributes.at("frame_key");
      const auto at = key.find("/joint/");
      if (at == std::string::npos) continue;
      const auto owner = byKey.find(key.substr(0, at));
      // Sill joints sit on a run of sills (docs/362), keyed by the run, not by one member.
      ++out[key.rfind("sill/", 0) == 0 ? "sill" : owner == byKey.end() ? "?" + key.substr(0, at) : owner->second];
    }
    return out;
  }
  json takeOff(json options = json::object()) {
    const auto r = construction::takeOff(m.document(), options.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json::object();
  }
};
}  // namespace

// The standard 2-storey frame: the through columns (sill top 540 to 5960, longer than the 4000 stock)
// carry no joint mark; beams still do.
TEST_F(FrameJoints, ThroughColumnsOfATwoStoreyFrameHaveNoJoint) {
  frame();
  const auto joints = jointsByRole();
  EXPECT_EQ(joints.count("through_column"), 0u) << json(joints).dump();
  for (const auto& role : kJointless) EXPECT_EQ(joints.count(role), 0u) << role << " " << json(joints).dump();
  EXPECT_GT(joints.count("floor_beam") + joints.count("roof_beam") + joints.count("ridge"), 0u)
      << json(joints).dump();
  for (const auto& [role, n] : joints) EXPECT_NE(role.front(), '?') << role << " has no member";
}

// A short stock (1000) makes every member longer than it: no vertical member nor floor sheet gets a
// joint (any frame, not only the example), and the horizontal members keep theirs.
TEST_F(FrameJoints, ShortStockJointsOnlyHorizontalMembers) {
  frame({{"x_bays", 3}, {"y_bays", 2}, {"stock_length", 1000}});
  const auto joints = jointsByRole();
  for (const auto& role : kJointless) EXPECT_EQ(joints.count(role), 0u) << role << " " << json(joints).dump();
  for (const char* role : {"floor_beam", "floor_girder", "roof_beam", "ridge", "joist", "rafter"})
    EXPECT_GT(joints.count(role), 0u) << role << " " << json(joints).dump();
  for (const auto& [role, n] : joints) EXPECT_NE(role.front(), '?') << role << " has no member";
}

// Floor openings clip floor members: the clipped pieces follow the same rule.
TEST_F(FrameJoints, ClippedFloorPiecesFollowTheSameRule) {
  frame({{"x_bays", 4},
         {"y_bays", 4},
         {"stock_length", 600},
         {"floor_openings", json::array({json{{"storey", 2}, {"x", {1, 2}}, {"y", {1, 3}}},
                                         json{{"storey", 1}, {"x", {2, 4}}, {"y", {0, 2}}}})}});
  const auto byKey = roles();
  int clipped = 0;
  for (const auto& [key, role] : byKey) clipped += key.find("/opening/") != std::string::npos;
  EXPECT_GT(clipped, 0);
  const auto joints = jointsByRole();
  for (const auto& role : kJointless) EXPECT_EQ(joints.count(role), 0u) << role << " " << json(joints).dump();
  EXPECT_GT(joints.count("floor_beam") + joints.count("joist"), 0u) << json(joints).dump();
}

// Take-off: a through column longer than the stock is one long piece (長い材 1 本), not a joint.
TEST_F(FrameJoints, TakeOffCountsALongThroughColumnAsOneLongPiece) {
  frame();
  bool seen = false;
  const auto report = takeOff();
  for (const auto& row : report["rows"]) {
    if (row["role"] != "through_column") continue;
    seen = true;
    EXPECT_GT(row["length_mm"].get<double>(), 4000);
    EXPECT_FALSE(row["joint_required"]) << row.dump();
    EXPECT_EQ(row["stock_basis"], "jointless_long_member") << row.dump();
    EXPECT_NEAR(row["stock_length_mm"].get<double>(), row["length_mm"].get<double>(), 1e-3);
    EXPECT_EQ(row["stock_lower_bound"], row["count"]) << row.dump();
    EXPECT_NEAR(row["stock_equivalent"].get<double>(), row["count"].get<double>(), 1e-9);
  }
  EXPECT_TRUE(seen);
}

// The same for a column drawn by hand (not from the generator), also against a take-off stock length;
// a beam of the same length still needs a joint.
TEST_F(FrameJoints, TakeOffRuleHoldsForHandDrawnMembers) {
  for (const char* role : {"through_column", "floor_beam"}) {
    Modeler::MemberSpec spec;
    spec.start = gp_Pnt(0, 0, 0);
    spec.end = std::string(role) == "floor_beam" ? gp_Pnt(6000, 0, 0) : gp_Pnt(0, 0, 6000);
    spec.section.width = 120;
    spec.section.depth = 120;
    spec.role = role;
    spec.materialClass = "timber";
    ASSERT_TRUE(m.createMember(spec));
  }
  for (const json options : {json::object(), json{{"stock_length", 3000}}}) {
    int rows = 0;
    const auto report = takeOff(options);
    for (const auto& row : report["rows"]) {
      ++rows;
      if (row["role"] == "through_column") {
        EXPECT_FALSE(row["joint_required"]) << row.dump();
        EXPECT_EQ(row["stock_lower_bound"], 1) << row.dump();
      } else {
        EXPECT_TRUE(row["joint_required"]) << row.dump();
        EXPECT_EQ(row["stock_lower_bound"], 2) << row.dump();
      }
    }
    EXPECT_EQ(rows, 2);
  }
}

// COM-03 (定尺超過): a one-piece role longer than the stock needs no joint. It passes when one of the
// stock choices (presets stock_length.choices, 最長 6,000) covers it, and fails as "longer than any stock"
// otherwise; a beam over the stock still needs a joint.
TEST_F(FrameJoints, StockCheckTreatsOnePieceRolesAsLongPieces) {
  const auto add = [&](const char* role, double length) {
    Modeler::MemberSpec spec;
    spec.start = gp_Pnt(0, 0, 0);
    spec.end = std::string(role) == "floor_beam" ? gp_Pnt(length, 0, 0) : gp_Pnt(0, 0, length);
    spec.section.width = 120;
    spec.section.depth = 120;
    spec.role = role;
    spec.materialClass = "timber";
    const auto id = m.createMember(spec);
    EXPECT_TRUE(id) << id.error();
    return id ? *id : ObjectId();
  };
  const auto fits = add("through_column", 5500), tooLong = add("through_column", 7000),
             stud = add("stud", 4500), beam = add("floor_beam", 5000), short_ = add("column", 2800);
  const auto result = construction::checkFrame(m.document(), json{{"rules", {"COM-03"}}}.dump());
  ASSERT_TRUE(result) << result.error();
  const auto report = json::parse(*result);
  std::map<std::string, json> rows;
  for (const auto& row : report["results"]) rows[row["targets"][0]] = row;
  EXPECT_EQ(rows[fits]["status"], "pass") << rows[fits].dump();
  EXPECT_EQ(rows[fits]["reason_code"], "long_member_within_choices") << rows[fits].dump();
  EXPECT_EQ(rows[fits]["required"]["longest_choice"], 6000) << rows[fits].dump();
  EXPECT_EQ(rows[stud]["reason_code"], "long_member_within_choices") << rows[stud].dump();
  EXPECT_EQ(rows[tooLong]["status"], "fail") << rows[tooLong].dump();
  EXPECT_EQ(rows[tooLong]["reason_code"], "long_member_required") << rows[tooLong].dump();
  EXPECT_EQ(rows[beam]["status"], "fail") << rows[beam].dump();
  EXPECT_EQ(rows[beam]["reason_code"], "joint_required") << rows[beam].dump();
  EXPECT_EQ(rows[short_]["status"], "pass") << rows[short_].dump();
  EXPECT_EQ(rows[short_]["reason_code"], "within_stock") << rows[short_].dump();
}

// The generated 2-storey frame: no through column fails COM-03 any more.
TEST_F(FrameJoints, GeneratedThroughColumnsPassTheStockCheck) {
  frame();
  const auto result = construction::checkFrame(m.document(), json{{"rules", {"COM-03"}}}.dump());
  ASSERT_TRUE(result) << result.error();
  const auto report = json::parse(*result);
  const auto byKey = roles();
  std::map<std::string, std::string> kind;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind")) kind[o.id] = o.attributes.at("kind");
  int through = 0;
  for (const auto& row : report["results"])
    if (kind[row["targets"][0]] == "through_column") {
      ++through;
      EXPECT_EQ(row["status"], "pass") << row.dump();
      EXPECT_EQ(row["reason_code"], "long_member_within_choices") << row.dump();
    }
  EXPECT_EQ(through, 36);
}
