// Lane structfig1 (docs/lanes/structurecalc.md その 19): 「足りるまでまとめて足す案」: every wall line over, in one proposal: enough, or said to be short; nothing changes
// until it is put in; one undo step; no bay with an opening.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "LinkHouse.h"
#include "sbr/WallPlan.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralSteps.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct WallPlan1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // The house with one wall of one bay on each of the lines named, and none of the others of those lines.
  void house(const std::set<std::string>& shortened, const std::set<std::string>& gone) {
    const test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
    test::linkHouse(m, call, true);
    test::linkLoads(call);
    test::linkEverything(call);
    json in = json::parse(m.document().settings().wallCalculation), kept = json::array();
    for (json w : in.at("walls")) {
      const std::string id = w.at("id");
      if (gone.count(id)) continue;
      if (shortened.count(id)) {
        const std::size_t along = w.at("direction") == "X" ? 0 : 1;
        w["end"][along] = w["start"][along].get<double>() + 910;
      }
      kept.push_back(w);
    }
    in["walls"] = kept;
    ok("set_wall_calculation", {{"inputs", in}});
  }
  int over() {
    int n = 0;
    const json answer = json::parse(chainAnswer(m.document(), "wall_lines"));
    for (const auto& s : answer.at("storeys"))
      for (const auto& d : s.at("directions"))
        for (const auto& l : d.at("lines")) n += l.value("status", std::string()) == "over";
    return n;
  }
};
}  // namespace

TEST_F(WallPlan1, EveryLineOverIsMendedInOneProposal) {
  house({"S1", "N1", "S2", "N2"}, {"T1", "M1", "T2", "M2"});
  const int before = over();
  ASSERT_GE(before, 2);
  const auto stamp = m.document().modelStamp();
  const auto undo = m.history().undoCount();
  const json found = ok("propose_structure_fixes", {{"plan", "walls"}});
  EXPECT_EQ(m.document().modelStamp(), stamp);  // nothing changes
  EXPECT_EQ(m.history().undoCount(), undo);
  ASSERT_EQ(found.at("status"), "enough") << found.dump().substr(0, 3000);
  ASSERT_EQ(found.at("proposals").size(), 1u);
  const json p = found.at("proposals").front(), plan = p.at("plan");
  EXPECT_FALSE(p.value("partial", false));
  EXPECT_GT(p.at("effect").at("ratio_before").get<double>(), 1);
  EXPECT_LE(p.at("effect").at("ratio_after").get<double>(), 1);
  const std::string told = p.at("effect").at("status_after");
  EXPECT_FALSE(plan.at("walls").empty());
  EXPECT_EQ(plan.at("checks").size(), 3u);         // the pull, the foundation, the ground
  EXPECT_EQ(plan.at("eccentricity").size(), 4u);   // two storeys, two directions
  int puts = 0;
  for (const auto& l : plan.at("lines")) EXPECT_NE(l.at("status_after"), "over") << l.dump();
  for (const auto& w : plan.at("walls")) puts += w.at("count").get<int>();
  EXPECT_GE(puts, 2);
  ok("apply_structure_fixes", {{"ids", json::array({p.at("id")})}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  // what was told is what is there
  const json after = json::parse(chainAnswer(m.document(), "wall_lines"));
  double most = 0;
  for (const auto& s : after.at("storeys"))
    for (const auto& d : s.at("directions"))
      for (const auto& l : d.at("lines")) most = std::max({most, l.at("earthquake_ratio").get<double>(), l.at("wind_ratio").get<double>()});
  EXPECT_NEAR(most, p.at("effect").at("ratio_after").get<double>(), 1e-6);
  EXPECT_EQ(over(), 0);
  // 「以内」 only where no wall waits for an input
  const json walls = ok("member_results", {{"group", "wall"}});
  EXPECT_EQ(told, walls.at("counts").at("not_evaluated").get<int>() ? "not_evaluated" : "within");
  ok("undo");
  EXPECT_EQ(over(), before);
}

TEST_F(WallPlan1, WhereThereIsNoRoomItSaysShort) {
  house({"S1"}, {"T1", "N1", "M1"});
  // Openings all along the two X walls downstairs, but where S1 is.
  const auto bays = [&] {
    std::vector<construction::FreeWallBay> out;
    for (const auto& b : construction::freeWallBays(m, json::parse(m.document().settings().wallCalculation)))
      if (b.storey == 1 && b.alongX) out.push_back(b);
    return out;
  };
  std::map<double, std::string> walls;
  for (const auto& b : bays()) walls[b.at] = b.args.at("wall");
  ASSERT_EQ(walls.size(), 2u);
  for (const auto& [at, id] : walls) {
    const bool south = at < 100;
    ok("place_openings", {{"host", id}, {"at", {south ? 4095 : 3640, at, 1500}}, {"width", south ? 6300 : 7000}, {"height", 1800}, {"sill", 300}});
  }
  ASSERT_TRUE(bays().empty());
  const json found = ok("propose_structure_fixes", {{"plan", "walls"}});
  EXPECT_NE(found.at("status"), "enough") << found.dump().substr(0, 2500);
  for (const auto& p : found.at("proposals")) {
    EXPECT_TRUE(p.value("partial", false));
    EXPECT_EQ(p.at("effect").at("status_after"), "over");
    EXPECT_FALSE(p.at("effect").at("mends").get<bool>());
    EXPECT_NE(p.at("effect").at("why_not").get<std::string>().find("まだ足りません"), std::string::npos);
  }
}

TEST_F(WallPlan1, AHouseThatIsEnoughGetsNone) {
  house({}, {});
  ASSERT_EQ(over(), 0);
  const json found = ok("propose_structure_fixes", {{"plan", "walls"}});
  EXPECT_EQ(found.at("status"), "none");
  EXPECT_TRUE(found.at("proposals").empty());
  EXPECT_NE(found.dump().find("超えている通りはありません"), std::string::npos);
}

// 倍率を上げる: a 面材 on the 筋かい that are there, its sheets in the frame, its entry 併用; taken back in one step.
TEST_F(WallPlan1, ABraceIsMadeBetterByABoard) {
  house({}, {});
  const auto free = construction::freeWallBays(m, json::parse(m.document().settings().wallCalculation));
  ASSERT_FALSE(free.empty());
  json w = free.front().args;
  w["kind"] = "brace_45x90", w["verified"] = true, w["id"] = "bwT";
  const auto revision = [&] { return m.history().revision(); };
  ok("add_bearing_walls", {{"walls", json::array({w})}, {"preview", false}, {"expected_revision", revision()}});
  const auto entry = [&] {
    const json saved = json::parse(m.document().settings().wallCalculation);
    for (const auto& e : saved.at("walls"))
      if (e.at("id") == "bwT") return e;
    return json();
  };
  const auto sheets = [&] {
    int n = 0;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind"), b = o.attributes.find("bearing_wall");
      n += k != o.attributes.end() && k->second == "wall_panel" && b != o.attributes.end() && b->second == "bwT";
    }
    return n;
  };
  EXPECT_EQ(sheets(), 0);
  ok("add_bearing_walls", {{"raise", json::array({{{"id", "bwT"}, {"kind", "plywood_n50_150"}}})}, {"preview", false}, {"expected_revision", revision()}});
  EXPECT_EQ(entry().value("spec", ""), "brace_45x90");
  EXPECT_EQ(entry().value("spec2", ""), "plywood_n50_150");
  EXPECT_GT(sheets(), 0);
  ok("undo");
  EXPECT_FALSE(entry().contains("spec2"));
  EXPECT_EQ(sheets(), 0);
}

// The choice of a 耐風梁 is the person's to make: it is asked for under its step, not told as what the calculation has not got.
TEST(WallPlan1Steps, TheWindBeamIsAChoiceToMake) {
  const std::string text = "耐風梁：胴差（X 7280）は、上の階の外壁の下で、検定に入っていません。「軒先・けらば・屋根ふき材の風」の入力の「耐風梁」で、この梁を「検定する」か、「しない」かを選びます";
  EXPECT_EQ(structuralStepOf(text, "wind_beams"), "eaves");
}
