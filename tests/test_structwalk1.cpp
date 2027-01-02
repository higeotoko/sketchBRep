// Lane structwalk1 (docs/lanes/structurecalc.md): a wall over by its line that no single proposal mends has a way on, one step at a time, told as such.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructWalk1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
};
}  // namespace

TEST_F(StructWalk1, AWallFarOverIsMendedStepByStep) {
  const test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  test::linkHouse(m, call, true);
  test::linkLoads(call);
  test::linkEverything(call);
  json in = json::parse(m.document().settings().wallCalculation), kept = json::array();
  for (const auto& w : in.at("walls"))  // the line Y1 of the first storey: one short wall alone
    if (w.at("id") == "S1") {
      json s = w;
      s["end"] = {910, 0};
      kept.push_back(s);
    } else if (w.at("id") != "T1") {
      kept.push_back(w);
    }
  in["walls"] = kept;
  ok("set_wall_calculation", {{"inputs", in}});
  const auto find = [&] {
    StructuralChain chain(m.document());
    return memberResults(chain, "wall");
  };
  MemberResults r = find();
  ASSERT_GT(r.over, 0);
  const std::string id = r.members.front().id;
  double ratio = r.members.front().ratio.value();
  int partial = 0;
  for (int step = 0; step < 6 && r.find(id)->status == "over"; ++step) {
    const json found = ok("propose_structure_fixes", {{"member", id}, {"group", "wall"}});
    ASSERT_FALSE(found.at("proposals").empty()) << "step " << step << " at " << ratio << ": " << found.dump().substr(0, 1500);
    const json first = found.at("proposals").front();
    if (first.value("partial", false)) {  // never told as enough
      ++partial;
      EXPECT_EQ(first.at("effect").at("status_after"), "over");
      EXPECT_FALSE(first.at("effect").at("mends").get<bool>());
      EXPECT_EQ(found.at("proposals").size(), 1u);
    }
    const auto undo = m.history().undoCount();
    ok("apply_structure_fixes", {{"ids", json::array({first.at("id")})}});
    EXPECT_EQ(m.history().undoCount(), undo + 1);
    r = find();
    ASSERT_NE(r.find(id), nullptr);
    EXPECT_LT(r.find(id)->ratio.value(), ratio);
    ratio = r.find(id)->ratio.value();
  }
  EXPECT_GT(partial, 0);
  EXPECT_NE(r.find(id)->status, "over") << ratio;
}
