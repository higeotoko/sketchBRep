// Lane shapes3 (docs/lanes/shapes3.md): six made-up houses of shapes no example has, made by the commands alone
// (tools/examples/shapes3/house_*_calls.json, written by house_*.py --record), and what was wrong in them.
#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct House {
  Modeler m;
  api::CommandApi api{m};
  std::vector<json> answers;
  std::string failed;  // every call that did not go through

  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // "$revision", or "$<call>.<path>": the answer of an earlier call.
  json filled(const json& v) {
    if (v.is_string() && v.get_ref<const std::string&>().rfind("$", 0) == 0) {
      const std::string s = v.get<std::string>().substr(1);
      if (s == "revision") return m.history().revision();
      std::stringstream in(s);
      std::string part;
      std::getline(in, part, '.');
      json at = answers.at(std::stoul(part));
      while (std::getline(in, part, '.')) at = at.is_array() ? json(at.at(std::stoul(part))) : json(at.at(part));
      return at;
    }
    if (!v.is_structured()) return v;
    json out = v;
    for (auto& x : out) x = filled(x);
    return out;
  }
  void make(const std::string& name) {
    std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/examples/shapes3/house_" + name + "_calls.json", std::ios::binary);
    if (!in) {
      failed = "no calls";
      return;
    }
    const json calls = json::parse(in);
    for (const auto& c : calls) {
      const std::string which = "call " + std::to_string(answers.size()) + " " + c.at("tool").get<std::string>() + ": ";
      json r;
      try {
        r = run(c.at("tool"), filled(c.at("args")));
        if (!r.value("ok", false)) failed += which + r.value("error", std::string()).substr(0, 400) + "\n";
      } catch (const std::exception& e) {
        failed += which + "an earlier answer has no " + e.what() + "\n";
      }
      answers.push_back(r.value("result", json::object()));
    }
  }
};
}  // namespace

namespace {
// What every one of the houses has to come out as: every call through, the areas as worked out by hand, no failed rule in the frame.
void checkHouse(House& h, const std::string& name, double building, double floors) {
  h.make(name);
  EXPECT_EQ(h.failed, "");
  const json area = h.ok("area_table");
  EXPECT_NEAR(area.value("building_area", 0.0), building, 0.01);
  EXPECT_NEAR(area.value("total_legal_floor", 0.0), floors, 0.01);
  const json frame = h.ok("check_frame", {{"brief", true}});
  std::string told;
  for (const auto& r : frame.value("results", json::array()))
    if (r.value("status", std::string()) == "fail" && told.size() < 1500) told += r.dump() + "\n";
  EXPECT_EQ(frame.at("counts").value("fail", -1), 0) << told;
  for (const auto& r : h.ok("check_wall_quantity").at("rows"))
    EXPECT_NE(r.value("status", std::string()), "fail") << r.dump().substr(0, 600);
}
}  // namespace

// L 字に小さい 2 階、斜めの敷地と 2 つの道路
TEST(Shapes3, HouseA) {
  House h;
  checkHouse(h, "a", 61.28, 96.06);
}
// T 字に小さい 2 階、床を下げた室 2 つ
TEST(Shapes3, HouseB) {
  House h;
  checkHouse(h, "b", 59.62, 86.12);
}
// 1,000 の割付、段違いの片流れ
TEST(Shapes3, HouseC) {
  House h;
  checkHouse(h, "c", 56.0, 112.0);
}
// 天井の高い居間、坂の敷地
TEST(Shapes3, HouseD) {
  House h;
  checkHouse(h, "d", 63.76, 98.54);
}
// 間口 3.7 m
TEST(Shapes3, HouseE) {
  House h;
  checkHouse(h, "e", 38.85, 77.7);
  EXPECT_TRUE(Modeler::stairFloorIssues(h.m.document()).empty());  // the hole the frame made for the stair is a hole
}
// 平屋のコの字
TEST(Shapes3, HouseF) {
  House h;
  checkHouse(h, "f", 79.50, 79.50);
}
