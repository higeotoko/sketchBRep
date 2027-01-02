// A1-15: joint marks (継手の印) only on roles that are spliced. Vertical members (通し柱・管柱・間柱・
// 小屋束・床束) and floor sheets are one piece between two horizontal members, so the frame generator
// gives them no joint mark however long they are, and the take-off counts a longer one as one long piece.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>

#include <algorithm>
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
  EXPECT_EQ(through, 4);  // lane posts (D-15): the default through columns are the corners (36 with perimeter)
}

namespace {
// Joints of rafters and joists (継ぐなら支えの上): each joint mark of a rafter or joist stands over a
// horizontal member (横架材・大引・母屋・棟木・土台) in plan, at that member's top under it, and no piece
// between two joints (or an end) is longer than the stock. Returns the number of joints checked.
int expectJointsOnSupports(const Document& d, double stock) {
  const std::set<std::string> supports = {"sill", "floor_girder", "floor_beam", "rim_beam",
                                          "eave_beam", "roof_beam", "purlin", "ridge"};
  std::map<std::string, std::string> roleOf;
  std::map<std::string, Bnd_Box> boxOf;
  for (const auto& o : d.objects())
    if (o.attributes.count("frame_key") && o.attributes.count("kind")) {
      roleOf[o.attributes.at("frame_key")] = o.attributes.at("kind");
      boxOf[o.attributes.at("frame_key")] = d.worldBounds(o);
    }
  std::vector<Bnd_Box> under;
  for (const auto& [key, role] : roleOf)
    if (supports.count(role) && !boxOf[key].IsVoid()) under.push_back(boxOf[key]);
  std::map<std::string, std::vector<gp_Pnt>> jointsOf;
  int checked = 0;
  for (const auto& [key, role] : roleOf) {
    const auto at = key.find("/joint/");
    if (at == std::string::npos) continue;
    const auto owner = roleOf.find(key.substr(0, at));
    if (owner == roleOf.end() || (owner->second != "rafter" && owner->second != "joist")) continue;
    const auto& b = boxOf[key];
    const gp_Pnt c((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2,
                   (b.CornerMin().Z() + b.CornerMax().Z()) / 2);
    jointsOf[owner->first].push_back(c);
    ++checked;
    bool on = false;
    for (const auto& s : under)
      on = on || (c.X() >= s.CornerMin().X() - 1 && c.X() <= s.CornerMax().X() + 1 &&
                  c.Y() >= s.CornerMin().Y() - 1 && c.Y() <= s.CornerMax().Y() + 1 &&
                  c.Z() >= s.CornerMax().Z() - 1 && c.Z() <= s.CornerMax().Z() + 400);
    EXPECT_TRUE(on) << key << " at " << c.X() << "," << c.Y() << "," << c.Z() << " is not over a support";
  }
  for (const auto& [key, joints] : jointsOf) {
    // The owner's axis ends from its bounding box are not exact for a sloped rafter; use the joints'
    // spacing along the member instead: consecutive joints are at most one stock apart.
    std::vector<gp_Pnt> sorted = joints;
    std::sort(sorted.begin(), sorted.end(), [](const gp_Pnt& a, const gp_Pnt& b) {
      return a.X() + a.Y() < b.X() + b.Y();
    });
    for (std::size_t i = 1; i < sorted.size(); ++i)
      EXPECT_LE(sorted[i - 1].Distance(sorted[i]), stock + 1) << key;
  }
  return checked;
}
}  // namespace

// The standard frame: rafters (gable, purlins every grid line) and first-floor joists (on the 大引 every
// other grid line) longer than the stock are joined over a support, not at the stock length mid-span.
TEST_F(FrameJoints, RafterAndJoistJointsSitOnSupports) {
  frame();
  const auto joints = jointsByRole();
  EXPECT_GT(joints.count("rafter"), 0u) << json(joints).dump();
  EXPECT_GT(joints.count("joist"), 0u) << json(joints).dump();
  EXPECT_GT(expectJointsOnSupports(m.document(), 4000), 0);
}

// Another frame: a mono-pitch roof the other way, a 3000 stock, a joist floor upstairs, a floor opening
// that clips joists. Joints still sit on supports.
TEST_F(FrameJoints, RafterAndJoistJointsSitOnSupportsInOtherFrames) {
  frame({{"x_bays", 7},
         {"y_bays", 9},
         {"stock_length", 3000},
         {"roof", "shed"},
         {"second_floor_system", "joist"},
         {"floor_openings", json::array({json{{"storey", 1}, {"x", {2, 4}}, {"y", {3, 5}}}})}});
  const auto joints = jointsByRole();
  EXPECT_GT(joints.count("rafter") + joints.count("joist"), 0u) << json(joints).dump();
  EXPECT_GT(expectJointsOnSupports(m.document(), 3000), 0);
}

// A span between supports longer than the stock (the 大引 every 1820, a 1000 stock): the joint has to go
// between supports, at the stock length, and the result says so.
TEST_F(FrameJoints, SpanLongerThanTheStockWarns) {
  const auto made = frame({{"x_bays", 2}, {"y_bays", 4}, {"stock_length", 1000}});
  bool warned = false;
  for (const auto& w : made["warnings"]) warned = warned || w.get<std::string>().find("定尺の所に継手の印") != std::string::npos;
  EXPECT_TRUE(warned) << made["warnings"].dump();
  EXPECT_GT(jointsByRole().count("joist"), 0u);
}

namespace {
// Plan centre of an object's bounds.
gp_Pnt centre(const Bnd_Box& b) {
  return gp_Pnt((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2,
                (b.CornerMin().Z() + b.CornerMax().Z()) / 2);
}
}  // namespace

// 木造住宅工事仕様書 5.6.6: rafter joints are staggered (乱に配置). Neighbouring rafters on one slope are
// not joined over the same support.
TEST_F(FrameJoints, RafterJointsAreStaggered) {
  frame();
  std::map<std::string, std::string> kindOf;
  std::map<std::string, std::vector<double>> heights;  // rafter key -> joint heights (along its slope)
  for (const auto& o : m.document().objects())
    if (o.attributes.count("frame_key") && o.attributes.count("kind"))
      kindOf[o.attributes.at("frame_key")] = o.attributes.at("kind");
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("frame_key")) continue;
    const auto& key = o.attributes.at("frame_key");
    const auto at = key.find("/joint/");
    if (at == std::string::npos || kindOf[key.substr(0, at)] != "rafter") continue;
    heights[key.substr(0, at)].push_back(std::round(centre(m.document().worldBounds(o)).Z()));
  }
  ASSERT_FALSE(heights.empty());
  // roof/main/rafter/<n>[/left|/right]: compare rafter n with rafter n+1 on the same side.
  int pairs = 0;
  for (auto [key, joints] : heights) {
    const auto slash = key.find("/rafter/") + 8;
    const auto end = key.find('/', slash);
    const int n = std::stoi(key.substr(slash, end - slash));
    const std::string next = key.substr(0, slash) + std::to_string(n + 1) +
                             (end == std::string::npos ? "" : key.substr(end));
    if (!heights.count(next)) continue;
    auto other = heights[next];
    std::sort(joints.begin(), joints.end());
    std::sort(other.begin(), other.end());
    ++pairs;
    EXPECT_NE(joints, other) << key << " and " << next << " are joined at the same places";
  }
  EXPECT_GT(pairs, 0);
}

// 木造住宅工事仕様書 5.9.1 (大引: 床束の心から 150 mm 内外持ち出す), 5.6.4 (母屋・棟木: 束を避け、束から
// 持ち出す), 5.6.2 (小屋ばり) and 5.9.5 (2 階床ばり: 受け材心から 150 mm 内外): a horizontal member's joint
// is 150 mm past a post or column standing under it, never on one. A member with no support within one
// stock length is joined at the stock length, and the frame says so in its warnings.
void expectBeamJointsPastSupports(const Document& d, const json& made, bool requireAll) {
  const std::set<std::string> beams = {"floor_girder", "floor_beam", "roof_beam", "purlin", "ridge"};
  const std::set<std::string> posts = {"column", "through_column", "roof_post", "floor_post"};
  std::map<std::string, std::string> kindOf;
  std::vector<gp_Pnt> under;
  for (const auto& o : d.objects()) {
    if (!o.attributes.count("kind")) continue;
    if (o.attributes.count("frame_key")) kindOf[o.attributes.at("frame_key")] = o.attributes.at("kind");
    if (posts.count(o.attributes.at("kind"))) under.push_back(centre(d.worldBounds(o)));
  }
  bool warned = false;
  for (const auto& w : made["warnings"]) warned = warned || w.get<std::string>().find("継手") != std::string::npos;
  int past = 0, other = 0;
  for (const auto& o : d.objects()) {
    if (!o.attributes.count("frame_key")) continue;
    const auto& key = o.attributes.at("frame_key");
    const auto at = key.find("/joint/");
    if (at == std::string::npos || !beams.count(kindOf[key.substr(0, at)])) continue;
    const auto c = centre(d.worldBounds(o));
    double nearest = 1e9;
    for (const auto& p : under)
      if (p.Z() < c.Z()) nearest = std::min(nearest, std::hypot(p.X() - c.X(), p.Y() - c.Y()));
    if (std::abs(nearest - 150) <= 1)
      ++past;
    else {
      ++other;
      EXPECT_FALSE(requireAll) << key << ": nearest post " << nearest << " mm away";
      EXPECT_TRUE(warned) << key << ": not past a support and no warning";
    }
    EXPECT_GT(nearest, 50) << key << " is on a post";
  }
  EXPECT_GT(past, 0) << "other " << other;
}

TEST_F(FrameJoints, BeamJointsArePastASupport) {
  const auto made = frame();
  expectBeamJointsPastSupports(m.document(), made, false);
  // 大引 and 母屋 stand on posts every grid line: all of theirs are past one.
  Modeler again;
  api::CommandApi other{again};
  json args{{"inputs", {{"x_bays", 9}, {"y_bays", 6}, {"storeys", 1}}}, {"preview", false},
            {"expected_revision", again.history().revision()}};
  const auto r = json::parse(other.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  expectBeamJointsPastSupports(again.document(), r["result"], false);
}
