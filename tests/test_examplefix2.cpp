// Lane examplefix2 (docs/lanes/examplefix2.md): things put where another one is already, found on the examples' drawings: the
// frame and the foundation keep out of each other's way, and what they cannot do is said (SiteFitPlaces.cpp). Small models;
// every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct ExampleFix2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json made(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  std::vector<SiteFit> of(const std::string& kind) const {
    std::vector<SiteFit> out;
    for (const SiteFit& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(f);
    return out;
  }
  std::vector<Bnd_Box> boxes(const std::string& kind) const {
    std::vector<Bnd_Box> out;
    for (const Object& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind && !o.shape.IsNull()) out.push_back(m.document().worldBounds(o));
    return out;
  }
  int boltsIn(const json& passage) const {
    int n = 0;
    for (const Bnd_Box& b : boxes("anchor_bolt")) {
      const double x = (b.CornerMin().X() + b.CornerMax().X()) / 2, y = (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
      n += std::abs(y - passage.at("at")[1].get<double>()) < 60 && std::abs(x - passage.at("at")[0].get<double>()) < passage.at("width").get<double>() / 2;
    }
    return n;
  }
  // Two storeys of 8 x 4 bays with a 1,650 window in the south wall upstairs, its middle at `x`; the stock 4,000 long.
  void windowOver(double x) {
    const json ring = {{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}, {0, 0}};
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
    json walls = json::array();
    for (const double base : {600.0, 3500.0}) {
      const json ring4 = ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"base", base}, {"height", base < 1000 ? 2900 : 2700}});
      for (const auto& id : ring4.at("ids")) {
        walls.push_back(id);
        if (base > 1000 && m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300)
          ok("place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {x, 0, 4950}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
      }
    }
    const auto& levels = m.document().settings().levels;
    made("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", 4000}, {"opening_hosts", walls},
                                       {"levels", {{"first_fl", levels[1].id}, {"second_fl", levels[2].id}}}}}});
  }
  // The joints of the south 胴差, from the west.
  std::vector<double> rimJoints() const {
    std::vector<double> out;
    for (const Bnd_Box& b : boxes("joint"))
      if (b.CornerMax().Y() < 200 && b.CornerMin().Z() > 3000 && b.CornerMin().Z() < 3600) out.push_back((b.CornerMin().X() + b.CornerMax().X()) / 2);
    std::sort(out.begin(), out.end());
    return out;
  }
};
}  // namespace

// H: the only bay with no brace has the sill's joint in it, and the bolts beside the braced posts are in all the others.
TEST_F(ExampleFix2, ThePassageGetsThePlaceTheSillsJointWasIn) {
  json braces = json::array();
  for (int i = 0; i < 8; ++i)
    if (i != 4) braces.push_back({{"storey", 1}, {"from", {i, 2}}, {"to", {i + 1, 2}}});
  const std::string frame = made("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}, {"stock_length", 4000}, {"braces", braces},
                                                               {"interior_sills", json::array({{{"from", {0, 2}}, {"to", {8, 2}}}})}}}}).at("frame");
  json f = made("generate_foundation", {{"inputs", {{"frame", frame}}}});
  ASSERT_EQ(f.at("auto_passages").size(), 1u);
  EXPECT_GT(boltsIn(f.at("auto_passages")[0]), 0);
  const json all = ok("check_drawing_set", {{"limit", 1}});
  std::string words;
  for (const auto& e : all.at("model"))
    if (e.value("kind", std::string()) == "bolt_in_passage") words = e.at("text");
  EXPECT_TRUE(has(words, "土台の継手が、置ける所")) << words;
  EXPECT_TRUE(has(words, "架構を作り直すと")) << words;
  // as it says: the frame, then the foundation
  made("generate_frame", {{"replace", frame}, {"inputs", json::object()}});
  f = made("generate_foundation", {{"replace", f.at("foundation")}, {"inputs", json::object()}});
  ASSERT_EQ(f.at("auto_passages").size(), 1u);
  const json now = f.at("auto_passages")[0];
  EXPECT_EQ(boltsIn(now), 0) << now.dump();
  EXPECT_GT(now.at("at")[0].get<double>(), 4 * M);
  EXPECT_LT(now.at("at")[0].get<double>(), 5 * M);
  EXPECT_FALSE(now.contains("sill_joint")) << now.dump();
  // and it stays so when both are made once more
  made("generate_frame", {{"replace", frame}, {"inputs", json::object()}});
  f = made("generate_foundation", {{"replace", f.at("foundation")}, {"inputs", json::object()}});
  EXPECT_EQ(boltsIn(f.at("auto_passages")[0]), 0);
}

// H: a 胴差's joint 150 past a post of the storey below was right under the post beside a window of the storey over it.
TEST_F(ExampleFix2, ABeamsJointKeepsOffThePostsOnIt) {
  windowOver(4667);  // its west post at 3,790: where the joint would be
  EXPECT_TRUE(of("joint_under_post").empty());
  const auto joints = rimJoints();
  ASSERT_FALSE(joints.empty());
  for (const double at : joints)
    for (const Bnd_Box& b : boxes("column"))
      if (b.CornerMax().Y() < 200 && b.CornerMin().Z() > 3300 && b.CornerMin().Z() < 3600) {
        EXPECT_GE(std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - at), (b.CornerMax().X() - b.CornerMin().X()) / 2 + kJointFromPostMm - 1) << at;
      }
  // a post put on a joint afterwards is told
  Modeler::MemberSpec s;
  s.start = {joints[0] + 20, 0, 3460}, s.end = {joints[0] + 20, 0, 6000};
  s.section.width = s.section.depth = 105;
  s.role = "column", s.materialClass = "timber";
  ASSERT_TRUE(m.createMember(s));
  const auto told = of("joint_under_post");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "胴差の継手が、上の階の柱の足元に当たる")) << told[0].text;
  EXPECT_TRUE(has(told[0].text, "20 mm")) << told[0].text;
  EXPECT_EQ(told[0].ids.size(), 2u);
}

// Where no post is in the way the joints are where they were: 150 past the post below.
TEST_F(ExampleFix2, AJointWithNothingOverItStaysPastItsSupport) {
  windowOver(6000);
  const auto joints = rimJoints();
  ASSERT_FALSE(joints.empty());
  EXPECT_NEAR(joints[0], 4 * M + 150, 1);
}

// N: the 床下点検口 on the crossing of the grid lines is over the 大引 and the 床束; the place told has neither.
TEST_F(ExampleFix2, AFloorHatchOverTheFramingIsToldWithAFreePlace) {
  const std::string level = made("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}}).at("levels").at("first_fl");
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == level) fl = l.elevation;
  ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "LDK"}});
  const std::string hatch = ok("place_device", {{"kind", "floor_hatch"}, {"position", {3 * M, 2 * M, fl}}}).at("id");
  const auto told = of("hatch_over_framing");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "大引")) << told[0].text;
  EXPECT_TRUE(has(told[0].text, "600 角とみて")) << told[0].text;
  ASSERT_TRUE(has(told[0].todo, "いちばん近い空いた所は（")) << told[0].todo;
  double x = 0, y = 0;
  ASSERT_EQ(std::sscanf(told[0].todo.c_str() + told[0].todo.find("（") + std::string("（").size(), "%lf, %lf", &x, &y), 2);
  ok("change_device", {{"id", hatch}, {"position", {x, y, fl}}});
  EXPECT_TRUE(of("hatch_over_framing").empty());
  // a size in its note is the one looked at
  ok("change_device", {{"id", hatch}, {"position", {3 * M, 2 * M, fl}}, {"note", "450×450"}});
  ASSERT_EQ(of("hatch_over_framing").size(), 1u);
  EXPECT_TRUE(has(of("hatch_over_framing")[0].text, "450 角）")) << of("hatch_over_framing")[0].text;
}

// E: a kitchen before a door; N, H: a hood away from the wall it blows to.
TEST_F(ExampleFix2, AKitchenBeforeADoorAndAHoodOffItsWallAreTold) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  std::string south;
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  for (const auto& id : walls.at("ids")) {
    const Bnd_Box b = m.document().worldBounds(*m.document().find(id.get<std::string>()));
    if (b.CornerMax().Y() < 300) south = id.get<std::string>();
  }
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "swing_single"}}}});
  ok("create_room", {{"at", {3 * M, 3 * M}}, {"base", 600}, {"name", "LDK"}});
  const std::string product = ok("fixture_catalog", {{"kind", "kitchen"}}).at("families")[0].at("products")[0].at("id");
  const json kitchen = ok("place_fixture", {{"product", product}, {"position", {2000, 400, 600}}, {"front", {0, 1}}});
  EXPECT_TRUE(has(kitchen.value("note", std::string()), "前をふさぎ")) << kitchen.dump();
  EXPECT_EQ(of("fixture_before_door").size(), 1u);
  const json moved = ok("change_fixture", {{"id", kitchen.at("id")}, {"position", {5500, 400, 600}}});
  EXPECT_FALSE(moved.contains("note")) << moved.dump();
  EXPECT_TRUE(of("fixture_before_door").empty());

  const std::string hood = ok("place_device", {{"kind", "range_hood"}, {"position", {1200, 3000, 2700}}, {"airflow", {-1, 0}}}).at("id");
  ASSERT_EQ(of("hood_off_wall").size(), 1u);
  EXPECT_TRUE(has(of("hood_off_wall")[0].text, "間のダクトが未入力")) << of("hood_off_wall")[0].text;
  ok("change_device", {{"id", hood}, {"duct", "φ150（架空）"}});
  EXPECT_TRUE(of("hood_off_wall").empty());
  ok("change_device", {{"id", hood}, {"duct", ""}, {"position", {300, 3000, 2700}}});
  EXPECT_TRUE(of("hood_off_wall").empty());
}

// E: the 汚水管 under the porch; on the site plan and not on the 耐力壁配置図, whose name ends the same.
TEST_F(ExampleFix2, ADrainUnderThePorchIsToldOnTheSitePlan) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  std::string south;
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  for (const auto& id : walls.at("ids"))
    if (m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300) south = id.get<std::string>();
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("make_porch", {{"host", south}, {"opening", 1}, {"depth", 1200}});
  const auto drain = [&](double y) {
    ok("set_site_drainage", {{"points", json::array()}, {"routes", json::array({{{"kind", "sewage"}, {"points", {{-1500, y}, {9000, y}}}}})}, {"source", "架空の現況図"}});
  };
  drain(-700);
  const auto told = of("drain_under_porch");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_TRUE(has(told[0].text, "汚水管")) << told[0].text;
  const auto notes = [&](const std::string& sheet) {
    std::string all;
    for (const std::string& n : siteFitNotes(siteFits(m.document()), sheet)) all += n;
    return all;
  };
  EXPECT_TRUE(has(notes("配置図"), "汚水管"));
  EXPECT_FALSE(has(notes("耐力壁配置図（1階）"), "汚水管"));
  drain(-5000);
  EXPECT_TRUE(of("drain_under_porch").empty());
}

// G: 3.564 m to the porch on one sheet, 3.575 m (the canopy) typed for the 道路斜線: each says what it is.
TEST_F(ExampleFix2, TheTwoDistancesToTheRoadSayWhatTheyAre) {
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 5700}});
  ok("set_site_boundary", {{"points", {{-3000, -3000}, {10000, -3000}, {10000, 9000}, {-3000, 9000}}}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {-3000, -3000, 0}}, {"end", {10000, -3000, 0}}, {"width_m", 6.0}, {"frontage_m", 13.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  std::vector<ObjectId> walls;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") walls.push_back(o.id);
  const auto nearest = measureRoadBuildingSetback(m.document(), walls);
  ASSERT_TRUE(nearest) << nearest.error();
  char shown[32];
  std::snprintf(shown, sizeof shown, "%.3f m", nearest->distanceMm / 1000.0);
  EXPECT_EQ(roadClearancePart(m.document(), shown), "（" + nearest->name + " まで）");
  EXPECT_EQ(roadClearancePart(m.document(), "1.000 m"), "");  // the sheet measured something else: no name
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}, {"setback_m", 2.5}}}});
  EXPECT_TRUE(has(roadClearancePart(m.document(), shown), "道路斜線の後退 2.500 m は高さの検討に入力した値")) << roadClearancePart(m.document(), shown);
}
