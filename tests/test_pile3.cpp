// Lane pile3 (docs/lanes/pile3.md): the candidate places of piles (foundation_piles {candidates:true}) on a small house
// of the test's own (not an example's): read from the plan's sills and grid, only under its concrete, never where a pile
// is, and each one can be put with set_foundation_piles add (one undo step).
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct PileCandidates : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  std::string foundation(const std::string& type) {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    frameId = f.at("frame");
    json inputs = {{"frame", frameId}};
    if (type != "strip") inputs["type"] = type;
    return ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}})
        .at("foundation");
  }
  json plan(const std::string& id, bool candidates = true, bool grid = false) {
    json a = {{"foundation", id}, {"candidates", candidates}};
    if (grid) a["grid_candidates"] = true;  // lane ifix
    return ok("foundation_piles", a).at("plans").at(0);
  }
  static const json* near(const json& list, double x, double y) {
    for (const auto& c : list)
      if (std::hypot(c["at"][0].get<double>() - x, c["at"][1].get<double>() - y) < 1.0) return &c;
    return nullptr;
  }
};

TEST_F(PileCandidates, CrossingsOnTheStemsAndTheGridOnlyWhenAsked) {
  const std::string id = foundation("mat");
  const json entry = plan(id);
  const json& c = entry.at("candidates");
  ASSERT_FALSE(c.empty());
  // The four corners of the outer stems' centre lines are corners.
  for (const auto& [x, y] : std::vector<std::pair<double, double>>{{0, 0}, {4 * M, 0}, {4 * M, 3 * M}, {0, 3 * M}}) {
    const json* corner = near(c, x, y);
    ASSERT_TRUE(corner) << x << "," << y << " " << c.dump().substr(0, 800);
    EXPECT_EQ(corner->at("why"), "立上りの角");
  }
  // Lane ifix (pile3 の聞く事 2): only the crossings on the stems (and pads' centres) are offered; no ends, middles or
  // grid crossings unless the grid's are asked for.
  for (const auto& k : c) {
    EXPECT_TRUE(k.at("why") == "立上りの角" || k.at("why") == "立上りの交点") << k.dump();
    EXPECT_TRUE(k.contains("grid"));
  }
  const json withGrid = plan(id, true, true).at("candidates");
  bool grid = false;
  for (const auto& k : withGrid) grid = grid || k.at("why") == "通り芯の交点";
  EXPECT_TRUE(grid) << withGrid.dump().substr(0, 800);
  EXPECT_GT(withGrid.size(), c.size());
  // Without the option: no candidates (the reply as before).
  EXPECT_FALSE(plan(id, false).contains("candidates"));
}

TEST_F(PileCandidates, EveryCandidateCanBePutAndThenIsNoLongerOffered) {
  const std::string id = foundation("strip");
  const json before = plan(id).at("candidates");
  ASSERT_GE(before.size(), 4u);
  const auto steps = m.history().undoCount();
  json add = json::array();
  for (const auto& k : before) add.push_back(k.at("at"));
  const json put = ok("set_foundation_piles", {{"foundation", id}, {"add", add}});
  EXPECT_EQ(put.at("count"), before.size());
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  for (const auto& p : put.at("piles")) EXPECT_FALSE(p.at("off_foundation").get<bool>()) << p.dump();
  // All put: none offered again.
  EXPECT_TRUE(plan(id).at("candidates").empty());
  // One taken away: offered again.
  ok("set_foundation_piles", {{"foundation", id}, {"remove", {1}}});
  const json again = plan(id).at("candidates");
  ASSERT_EQ(again.size(), 1u);
  EXPECT_TRUE(near(again, before[0]["at"][0].get<double>(), before[0]["at"][1].get<double>()));
}

TEST_F(PileCandidates, APadsPlanOffersThePadsCentres) {
  // A pad under a floor post of the test's own.
  doc::Modeler::MemberSpec post;
  post.start = {2 * M, M, 400};
  post.end = {2 * M, M, 1000};
  post.section.width = post.section.depth = 90;
  post.role = "floor_post";
  post.materialClass = "timber";
  const auto made = m.createMember(post);
  ASSERT_TRUE(made);
  const std::string id = ok("generate_foundation", {{"inputs", {{"type", "pads"}, {"sources", json::array({*made})}}},
                                                     {"preview", false}, {"expected_revision", m.history().revision()}})
                             .at("foundation");
  const json c = plan(id).at("candidates");
  bool centre = false;
  for (const auto& k : c) centre = centre || k.at("why") == "束石・独立基礎の中心";
  EXPECT_TRUE(centre) << c.dump().substr(0, 600);
  // Each offered place is under the pad.
  for (const auto& k : c) ok("set_foundation_piles", {{"foundation", id}, {"add", json::array({k.at("at")})}, {"preview", true}});
}

}  // namespace
