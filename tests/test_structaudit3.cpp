// Lane structaudit3 (docs/lanes/structurecalc.md): what an independent calculation found missing or wrong in the chapters of
// the 許容応力度計算: the wind's lift on the roof (joints, the building's 転倒), α worked out within one load, a void parted by a line.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/WindLoad.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
PullColumn at(int storey, double x, double y, std::optional<PullDirection> along = std::nullopt) {
  PullColumn c;
  c.storey = storey, c.x = x, c.y = y, c.dir[0] = along;
  return c;
}
PullDirection right(double kNm, double heightM) { return {{0, 0}, {kNm, kNm}, heightM}; }

struct StructAudit3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& c, json a = json::object()) {
    const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << c << r.dump().substr(0, 500);
    return r.value("result", json::object());
  }
  test::LinkCall call() {
    return [this](const std::string& c, json a) { return run(c, std::move(a)); };
  }
  json chapter(const char* id) { return json::parse(chainAnswer(m.document(), id)); }
};

double num(const json& j) { return j.get<double>(); }
}  // namespace

// T in the storm: the walls with the share the wind asks of them, the roof's lift whole.
TEST(StructAudit3Law, TheStormByHand) {
  const std::vector<PullColumn> c{at(1, 0, 0, right(4, 2.8)), at(2, 0, 0, right(3, 2.7)), at(1, 5000, 0)};
  const auto paths = pullPaths(c);
  const std::map<int, double> ratio[2] = {{{1, 0.5}, {2, 0.4}}, {{1, 0.5}, {2, 0.4}}};
  const auto cases = stormCases(c, paths, 0, {}, ratio, {1, 2, 3, 4});
  ASSERT_EQ(cases.size(), 4u);
  double most = -1e9;
  for (const auto& one : cases) {
    EXPECT_TRUE(one.storm);
    if (one.direction == 0) most = std::max(most, one.footKn - one.liftKn);
    else EXPECT_NEAR(one.footKn, one.positive ? 3 : 4, 1e-12);  // no wall that way: the lift alone
  }
  EXPECT_NEAR(most, 4 * 2.8 * 0.5 * 0.5 + 3 * 2.7 * 0.5 * 0.4, 1e-12);
  // A column no wall touches: its lift.
  const auto bare = stormCases(c, paths, 2, {}, ratio, {1, 2, 3, 4});
  ASSERT_EQ(bare.size(), 4u);
  EXPECT_NEAR(bare[1].footKn, 2, 1e-12);
  // A storey whose 検定比 is not known is told, and its way left out; the other way has no wall and stands.
  const std::map<int, double> none[2] = {{{1, 0.5}}, {{1, 0.5}}};
  std::set<int> lacks;
  EXPECT_EQ(stormCases(c, paths, 0, {}, none, {}, &lacks).size(), 2u);
  EXPECT_EQ(lacks, std::set<int>{2});
}

// 平12建告1454号 表二・表三, Cpi 0.
TEST(StructAudit3Law, TheRoofsLiftByTheTables) {
  EXPECT_DOUBLE_EQ(windRoofLift(21.8, 0, 1.0, 2.0), 1.0);   // along the ridge, within 0.5a of the windward end
  EXPECT_DOUBLE_EQ(windRoofLift(21.8, 0, 3.0, 2.0), 0.5);
  EXPECT_DOUBLE_EQ(windRoofLift(21.8, 1, 1.0, 2.0), 0.5);   // the lee side
  EXPECT_DOUBLE_EQ(windRoofLift(10, -1, 1.0, 2.0), 1.0);    // the windward side
  EXPECT_DOUBLE_EQ(windRoofLift(30, -1, 1.0, 2.0), 0.3);
  EXPECT_NEAR(windRoofLift(20, -1, 1.0, 2.0), 0.65, 1e-12);
  EXPECT_DOUBLE_EQ(windRoofLift(45, -1, 1.0, 2.0), 0.0);
}

// Lane structfig1: an open building's inside pressure (表五: +0.6 open to windward, -0.4 to leeward) lifts the roof over the rooms.
TEST_F(StructAudit3, AnOpenBuildingsInsidePressureLiftsTheRoof) {
  test::linkHouse(m, call(), true);
  test::linkLoads(call());
  test::linkEverything(call());
  std::map<std::string, std::vector<double>> kn;
  double q = 0, x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
  for (const char* open : {"", "windward", "leeward", "both"}) {
    run("set_wind_load", {{"openness", open}});
    q = num(run("wind_load").at("q_n_m2")) / 1000;
    auto& sum = kn[open] = std::vector<double>(4, 0);
    const json posts = chapter("posts");
    for (const auto& c : posts.at("columns")) {
      if (c.at("storey") != 1) continue;
      const double x = num(c.at("at")[0]) / 1000, y = num(c.at("at")[1]) / 1000;
      x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
      for (std::size_t w = 0; w < 4; ++w) sum[w] += num(c.at("axial").at("lift_cf_m2")[w]) * q;
    }
  }
  const double plan = (x1 - x0) * (y1 - y0);  // between the outer columns' centres; the roof's outline is the walls' outside
  for (std::size_t w = 0; w < 4; ++w) {
    const double m2 = (kn["windward"][w] - kn[""][w]) / (0.6 * q);
    EXPECT_GT(m2, 0.97 * plan);
    EXPECT_LT(m2, 1.12 * plan);
    EXPECT_NEAR(kn["both"][w], kn["windward"][w], 1e-9);
    EXPECT_LT(kn["leeward"][w], kn[""][w]);
    EXPECT_GE(kn["leeward"][w], kn[""][w] - 0.4 * q * m2 - 0.01);  // (the answer rounds each column)
  }
}

TEST_F(StructAudit3, TheRoofsLiftReachesTheJointsAndTheGround) {
  test::linkHouse(m, call(), true);
  test::linkLoads(call());
  test::linkEverything(call());
  const json posts = chapter("posts"), joints = chapter("joints"), pressure = chapter("pressure"), wind = run("wind_load");
  const double q = num(wind.at("q_n_m2")) / 1000;

  // The feet of the lowest columns have what the building's 転倒 takes off its weight.
  double foot[4] = {0, 0, 0, 0};
  std::map<std::string, json> lift;
  for (const auto& c : posts.at("columns")) {
    lift[c.at("key")] = c.at("axial").at("lift_cf_m2");
    for (int w = 0; c.at("storey") == 1 && w < 4; ++w) foot[w] += num(lift[c.at("key")][w]) * q;
  }
  // By hand, the wind along Y (square to the ridge): the two slopes' plan area with −0.5 behind and 表三 before, and the overhang's underside.
  EXPECT_GT(foot[2], 20);
  EXPECT_NEAR(foot[0], foot[1], foot[0] * 0.02);  // a house alike both ways
  EXPECT_NEAR(foot[2], foot[3], foot[2] * 0.02);
  int storms = 0;
  for (const auto& o : pressure.at("overturning")) {
    if (o.at("cause") == "earthquake") {
      EXPECT_FALSE(o.contains("lift_kn"));
      continue;
    }
    ++storms;
    const int w = o.at("direction") == "X" ? 0 : 2;
    ASSERT_EQ(o.at("lift_kn").size(), 2u);
    for (int i = 0; i < 2; ++i) EXPECT_NEAR(num(o.at("lift_kn")[i]), foot[w + i], 0.01);
    EXPECT_GT(num(o.at("eccentricity_most_m")), num(o.at("eccentricity_without_live_m")));
  }
  EXPECT_EQ(storms, 2);

  // The columns inside with no wall: the greatest lift less the fixed load, in the list with its joint asked for.
  int bare = 0;
  for (const auto& c : joints.at("columns")) {
    const auto& all = c.at("cases");
    if (std::any_of(all.begin(), all.end(), [](const json& k) { return std::abs(num(k.at("own_foot_kn"))) > 1e-9 || !k.at("upper").empty(); })) continue;
    ++bare;
    const json& cf = lift.at("member:" + c.at("column").get<std::string>() + "@" + std::to_string(c.at("storey").get<int>()));
    double most = 0;
    for (const auto& v : cf) most = std::max(most, num(v) * q);
    EXPECT_NEAR(num(c.at("ends").at("foot").at("pull_kn")), most - num(c.at("nw_kn")), 1e-3) << c.at("column");
    EXPECT_EQ(c.at("ends").at("foot").at("status"), "within");
  }
  EXPECT_GT(bare, 0);

  // Its joint taken away: it is asked for, and the chapter is no longer 以内.
  for (const auto& c : joints.at("columns"))
    if (c.at("storey") == 2 && c.at("at")[1] > 100 && c.at("at")[1] < 5000 && c.at("at")[0] > 100 && c.at("at")[0] < 7000) {
      run("set_column_joints", {{"items", json::array({{{"key", c.at("ends").at("head").at("key")}, {"mark", ""}}})}});
      EXPECT_EQ(chapter("joints").at("status"), "partial") << chapter("joints").at("status");
      break;
    }
}

// No wind worked out: no joint is 以内 with the lift left out in silence.
TEST_F(StructAudit3, WithoutTheWindTheLiftIsAskedFor) {
  test::linkHouse(m, call(), true);
  test::linkLoads(call());
  test::linkEverything(call());
  run("set_wind_load", {{"roughness", nullptr}});
  const json joints = chapter("joints");
  EXPECT_NE(joints.at("status"), "ok");
  EXPECT_NE(joints.at("missing").dump().find("吹上げ"), std::string::npos) << joints.at("missing").dump().substr(0, 800);
  for (const auto& c : joints.at("columns"))
    for (const char* end : {"head", "foot"}) EXPECT_NE(c.at("ends").at(end).at("status"), "within");
  const json posts = chapter("posts");
  for (const auto& c : posts.at("columns")) EXPECT_TRUE(c.at("axial").at("lift_cf_m2").is_null());
}

// α = the upper storey's 検定比 ÷ this storey's, both of one load: the greatest of the two quotients, not the quotient of the greatest.
TEST_F(StructAudit3, AlphaIsOfOneLoad) {
  test::linkHouse(m, call(), true);
  test::linkLoads(call());
  test::linkEverything(call());
  const json walls = chapter("wall_lines"), joints = chapter("joints"), beams = chapter("foundation_beams");
  int seen = 0, apart = 0;
  for (const int d : {0, 1}) {
    const auto total = [&](int storey, const char* of) { return num(walls.at("storeys").at(storey).at("directions").at(d).at("total").at(of)); };
    const double quake = total(1, "earthquake_ratio") / total(0, "earthquake_ratio"), wind = total(1, "wind_ratio") / total(0, "wind_ratio"),
                 mixed = std::max(total(1, "earthquake_ratio"), total(1, "wind_ratio")) / std::max(total(0, "earthquake_ratio"), total(0, "wind_ratio"));
    const double own = std::min(1.0, std::max(quake, wind));
    apart += own > mixed + 0.005;  // this way tells the two apart
    for (const auto& c : joints.at("columns")) {
      if (c.at("storey") != 1) continue;
      for (const auto& one : c.at("cases")) {
        if (one.at("direction") != walls.at("storeys").at(0).at("directions").at(d).at("direction") || one.at("storm").get<bool>()) continue;
        for (const auto& u : one.at("upper"))
          if (num(u.at("dq")) > 0.01) {
            EXPECT_NEAR(num(u.at("alpha")), own, 1e-6);
            ++seen;
          }
      }
    }
  }
  EXPECT_GT(seen, 0);
  EXPECT_GT(apart, 0);
  EXPECT_NE(beams.dump().find("上の階の低減"), std::string::npos);
}

// A storey with no slab: a 吹抜け parted from the room beside it by a drawn line is no floor (its weight was laid on the storey).
TEST_F(StructAudit3, AVoidPartedByALineIsNoFloor) {
  test::linkHouse(m, call(), true);
  const auto floors = [&] {
    std::vector<double> out;
    const json table = run("area_table");
    for (const auto& l : table.at("levels")) out.push_back(num(l.at("legal_floor")));
    return out;
  };
  const auto before = floors();
  ASSERT_EQ(before.size(), 2u);
  double z = 0;
  for (const auto& l : m.levels()) z = l.name.find("2FL") != std::string::npos ? l.elevation : z;
  ASSERT_GT(z, 0);
  constexpr double M = 910;
  run("divide_room", {{"points", {{4 * M, 6 * M}, {4 * M, 4 * M}, {6 * M, 4 * M}, {6 * M, 6 * M}}}, {"at", {5 * M, 5 * M}}, {"base", z}, {"name", "吹抜け"}});
  run("create_room", {{"at", {2 * M, 2 * M}}, {"base", z}, {"name", "洋室"}});
  const auto after = floors();
  EXPECT_NEAR(before[0], after[0], 1e-6);
  EXPECT_NEAR(before[1] - after[1], 4 * 0.91 * 0.91, 1e-3);
}
