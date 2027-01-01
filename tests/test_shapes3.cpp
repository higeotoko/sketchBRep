// Lane shapes3 (docs/lanes/shapes3.md): six made-up houses of shapes no example has, made by the commands alone
// (tools/examples/shapes3/house_*_calls.json, written by house_*.py --record), and what was wrong in them.
#include <gtest/gtest.h>

#include <cmath>
#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/ShadowRegulation.h"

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
void checkHouse(House& h, const std::string& name, double building, double floors, const std::string& shortWalls = "") {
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
  std::string few;  // the storeys and directions with less wall than required: the numbers, not a status
  int rows = 0;
  const json walls = h.ok("check_wall_quantity");  // (kept: a range over a temporary's .at() reads what is gone)
  for (const auto& r : walls.at("rows")) {
    const double needed = std::max(r.at("earthquake_m").get<double>(), r.at("wind_m").get<double>());
    EXPECT_GT(needed, 0.0);
    ++rows;
    if (r.at("known_existing_m").get<double>() < needed) few += r.at("floor").get<std::string>() + r.at("direction").get<std::string>();
  }
  EXPECT_EQ(rows, name == "f" ? 2 : 4);
  EXPECT_EQ(few, shortWalls);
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
  // Lane outerdefault1: nothing of the lowered floors is in another part (their boards were 7.5 mm in the outline's beams).
  const json met = h.ok("check_interference");
  for (const auto& c : met.value("clashes", json::array())) {
    const std::string text = c.dump();
    if (c.value("a_kind", std::string()) == "wall" || c.value("b_kind", std::string()) == "wall") continue;  // (a wall is drawn as thick as all its layers)
    for (const char* part : {"段差の立上り板", "下げた床", "上がり框"}) EXPECT_EQ(text.find(part), std::string::npos) << text;
  }
}
// 1,000 の割付、段違いの片流れ
TEST(Shapes3, HouseC) {
  House h;
  checkHouse(h, "c", 56.0, 112.0);
  // Between the roofs the wall of Y5 goes up to the higher one (it stopped at the lower one: open to the air), and is told as the high side.
  const auto high = highWallTopZ(h.m.document(), *eaveBeamTopZ(h.m.document()));
  ASSERT_TRUE(high);
  EXPECT_NEAR(*high, 7250, 45);
  // Nothing of a wall, nor of a stud in one, over the roof it is under.
  int looked = 0;
  for (const Object& o : h.m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || (kind->second != "wall" && kind->second != "stud")) continue;
    const Bnd_Box box = h.m.document().worldBounds(o);
    if (box.IsVoid() || box.CornerMax().Z() < 6300) continue;
    ++looked;
    EXPECT_LT(box.CornerMax().Z(), 7290) << o.name;
    if (box.CornerMin().Y() > 4100) {
      EXPECT_LT(box.CornerMax().Z(), 6050 + (7000 - box.CornerMin().Y()) * 0.2 + 60) << o.name;
    }
  }
  EXPECT_GT(looked, 4);
  // The 延焼 range on the gable wall goes by its two tops: nothing of it over the lower roof (from 6,050 up 2 in 10 to Y5).
  int seen = 0;
  for (const auto& a : fireSpreadAreas(h.m.document(), gp_Dir(1, 0, 0)))
    for (std::size_t i = 0; i < a.corners.size(); ++i) {
      const gp_Pnt &p = a.corners[i], &q = a.corners[(i + 1) % a.corners.size()];
      for (const double t : {0.0, 0.25, 0.5, 0.75}) {
        const double y = p.Y() + (q.Y() - p.Y()) * t, z = p.Z() + (q.Z() - p.Z()) * t;
        if (y < 4010) continue;
        ++seen;
        EXPECT_LT(z, 6050 + (7000 - y) * 0.2 + 60) << y;
      }
    }
  EXPECT_GT(seen, 0);
}
// 天井の高い居間、坂の敷地
TEST(Shapes3, HouseD) {
  House h;
  checkHouse(h, "d", 63.76, 98.54);
}
// 間口 3.7 m
TEST(Shapes3, HouseE) {
  House h;
  checkHouse(h, "e", 38.85, 77.7, "2FX");  // 3.7 m wide: no room for the wind on the long side, and layout_bearing_walls says so (short)
  EXPECT_TRUE(Modeler::stairFloorIssues(h.m.document()).empty());  // the hole the frame made for the stair is a hole
}
// 平屋のコの字
TEST(Shapes3, HouseF) {
  House h;
  checkHouse(h, "f", 79.50, 79.50);
}
