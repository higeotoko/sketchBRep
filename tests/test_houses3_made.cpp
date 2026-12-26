// Lane houses3 (docs/lanes/houses3.md §11): the four houses drawn by an AI through the commands alone, made again from their
// calls (tools/examples/houses3/): every call still goes through, and what was wrong in them on the unsafe side is right.
#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../src/core/src/DrawingInternal.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Houses3Made : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json saved = json::object();
  json lookup(const std::string& path) const {
    std::stringstream in(path);
    std::string part;
    std::getline(in, part, '.');
    json v = saved.at(part);
    while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
    return v;
  }
  json filled(const json& v) const {
    if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(v.get<std::string>().substr(1));
    if (!v.is_structured()) return v;
    json out = v;
    for (auto& x : out) x = filled(x);
    return out;
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void make(const std::string& name) {
    std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/examples/houses3/house_" + name + "_calls.json", std::ios::binary);
    ASSERT_TRUE(in);
    const json calls = json::parse(in);
    // Every call that does not go through is told, not the first alone (what comes after it may fail with it).
    std::size_t n = 0;
    std::string failed;
    for (const auto& c : calls) {
      ++n;
      const std::string tool = c.at("tool");
      if (tool == "save" || tool == "save_copy" || tool.rfind("export_", 0) == 0) continue;
      const std::string which = "call " + std::to_string(n) + " " + tool + ": ";
      json args;
      try {
        args = filled(c.value("args", json::object()));
      } catch (const std::exception& e) {
        failed += which + "an earlier answer has no " + e.what() + "\n";
        continue;
      }
      const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
      if (!r.value("ok", false)) failed += which + r.value("error", std::string()).substr(0, 400) + "\n";
      else if (c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json::object());
    }
    EXPECT_TRUE(failed.empty()) << failed;
  }
  // The 1st storey's column at a place in the N values.
  json column(const json& n, double x, double y) const {
    for (const auto& c : n.at("columns"))
      if (c.value("storey", 0) == 1 && std::abs(c.at("at")[0].get<double>() - x) < 1 && std::abs(c.at("at")[1].get<double>() - y) < 1) return c;
    return json::object();
  }
};
}  // namespace

TEST_F(Houses3Made, AShedRoofOnOneStorey) { make("a"); }

// 家 B: the 見付面積 with the windows that face each other: 58.44 and 18.56 before, 0.33 and 0.27 short.
TEST_F(Houses3Made, TheWindAreaOfTheFlagLotsHouse) {
  make("b");
  if (HasFailure()) return;
  const json floors = ok("structure_assist", {{"brief", true}}).at("suggested_wall_floors");
  EXPECT_NEAR(floors.at(0).at("wind_x_m2").get<double>(), 58.44 + 0.33, 0.05);
  EXPECT_NEAR(floors.at(0).at("wind_y_m2").get<double>(), 18.56 + 0.27, 0.05);
  const json q = ok("check_wall_quantity");
  for (const auto& r : q.at("rows")) EXPECT_EQ(r.at("status"), "pass") << r.dump();
}

// 家 C: the columns of the 下屋 in the notch of the second storey's L: nothing over them. Their marks were い い い ろ.
TEST_F(Houses3Made, TheNValuesUnderTheLeanToOfAnL) {
  make("c");
  if (HasFailure()) return;
  const json floors = ok("structure_assist", {{"brief", true}}).at("suggested_wall_floors");
  EXPECT_NEAR(floors.at(0).at("wind_y_m2").get<double>(), 42.60 + 0.33, 0.05);
  const json n = ok("column_n_values");
  struct Want {
    double x, y;
    const char* joint;
  };
  for (const Want& w : {Want{910, 5460, "(ろ)"}, Want{1820, 5460, "(ろ)"}, Want{2730, 5460, "(ろ)"}, Want{0, 4550, "(に)"},
                        Want{2730, 7280, "(と)"}, Want{0, 5460, "(と)"}}) {
    const json c = column(n, w.x, w.y);
    ASSERT_TRUE(c.contains("joint")) << w.x << " " << w.y << " " << c.dump();
    EXPECT_EQ(c.at("second_floor_above"), false) << c.dump();
    EXPECT_EQ(c.at("joint"), w.joint) << c.dump();
  }
  EXPECT_EQ(column(n, 0, 0).at("second_floor_above"), true);
  const json q = ok("check_wall_quantity");
  for (const auto& r : q.at("rows")) EXPECT_EQ(r.at("status"), "pass") << r.dump();
}

// 家 D: its wall calculation calls the floors 1F and 2F: the four 引き寄せ金物 at the first storey's feet are found; the steel
// floor posts stand on the deep mat; the porch is GL+360.
TEST_F(Houses3Made, TheHoldDownsAndPostsOnASlope) {
  make("d");
  if (HasFailure()) return;
  int feet = 0;
  for (const auto& h : draw::detail::holdDownColumns(m.document())) feet += h.firstStorey && h.foot;
  EXPECT_EQ(feet, 4);
  const json s = ok("check_foundation_supports");
  for (const auto& r : s.at("rows"))
    if (r.value("role", std::string()) == "floor_post") EXPECT_EQ(r.at("status"), "detected") << r.dump();
  const auto porches = porchesIn(m.document());
  ASSERT_EQ(porches.size(), 1u);
  EXPECT_NEAR(porches[0].topZ - porches[0].glZ, 360, 1);
}
