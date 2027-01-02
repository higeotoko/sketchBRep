// Lane roofframe (docs/lanes/roofframe.md, docs/453 §4.2 D-6・D-7・D-14・D-21・D-23): the 小屋組's own rules - the
// 火打梁 at the 小屋ばり組's corners (and the floors' at every corner), the 垂木掛け under a 下屋's rafters, the 隅木・谷木's
// own marks, the 小屋伏図 and the 下屋伏図 apart with the 垂木 in part and the 小屋束 marked, the gable walls' 妻小屋束・間柱
// - on small frames of these tests' own (not an example's), so they hold for any house.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct RoofFrame : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  json check(json options = {{"rules", {"COM-01"}}}) {
    const auto result = construction::checkFrame(m.document(), options.dump());
    EXPECT_TRUE(result) << result.error();
    return result ? json::parse(*result) : json::object();
  }
  static int count(const json& report, const std::string& rule, const std::string& status) {
    int n = 0;
    for (const auto& r : report.value("results", json::array()))
      n += r.value("rule", "") == rule && r.value("status", "") == status;
    return n;
  }
  double level(const json& made, const char* key) {
    const std::string id = made.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Part> parts(const std::string& kind, const std::string& prefix = "") {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind"), key = o.attributes.find("frame_key");
      if (k == o.attributes.end() || key == o.attributes.end() || k->second != kind || o.attributes.count("display_only")) continue;
      if (!prefix.empty() && key->second.rfind(prefix, 0) != 0) continue;
      Part p{k->second, key->second, o.id};
      m.document().worldBounds(o).Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  const Object& object(const Part& p) { return *m.document().find(p.id); }
  // the fails of a rule, by the frame keys of their targets
  std::string fails(const json& report, const std::string& rule = "COM-01") {
    std::string out;
    for (const auto& r : report.value("results", json::array())) {
      if (r.value("rule", "") != rule || r.value("status", "") != "fail") continue;
      for (const auto& t : r.value("targets", json::array()))
        if (const Object* o = m.document().find(t.get<std::string>()); o && o->attributes.count("frame_key"))
          out += o->attributes.at("frame_key") + " ";
      out += "| ";
      if (out.size() > 3000) break;
    }
    return out;
  }
};
}  // namespace

// D-6: the 小屋ばり組 of a 和小屋 gets a 火打梁 at each of its outer corners, at the 桁's top, across the corner inside (as the
// floors'); roof_braces: false leaves them out. A floor whose corner is in an opening (a stair) keeps its 火打梁 there
// (it is on the outline's beams): every corner of every floor has one, and it is told.
TEST_F(RoofFrame, EveryCornerOfTheRoofAndTheFloorsHasAHorizontalBrace) {
  const json made = frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                           {"floor_openings", json::array({{{"storey", 2}, {"x", {0, 2}}, {"y", {0, 1}}}})}});
  const double eaves = level(made, "eave_top");
  const auto roof = parts("horizontal_brace", "roof/");
  ASSERT_EQ(roof.size(), 4u) << made.value("roof_braces", json()).dump();
  const double corners[4][2] = {{0, 0}, {6 * M, 0}, {0, 4 * M}, {6 * M, 4 * M}};
  for (const auto& corner : corners) {
    int near = 0;
    for (const auto& b : roof) {
      EXPECT_NEAR(b.z1, eaves, 1) << b.key << ": its top with the 桁's";
      // both ends within a module of the corner, inside the plan
      if (std::abs((b.x0 + b.x1) / 2 - corner[0]) < M && std::abs((b.y0 + b.y1) / 2 - corner[1]) < M) ++near;
      EXPECT_GE(b.x0, -60) << b.key;
      EXPECT_LE(b.x1, 6 * M + 60) << b.key;
    }
    EXPECT_EQ(near, 1) << corner[0] << "," << corner[1];
  }
  EXPECT_EQ(parts("horizontal_brace", "floor/1/").size(), 4u);
  EXPECT_TRUE(parts("horizontal_brace", "floor/2/").empty()) << "the second floor is a 剛床 (joistless): none (lane ownerans1)";
  const auto report = check();
  EXPECT_EQ(count(report, "COM-01", "fail"), 0) << fails(report);
  // a joist second floor has them, the corner in the stair's opening too (told)
  const json joist = frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                            {"second_floor_system", "joist"},
                            {"floor_openings", json::array({{{"storey", 2}, {"x", {0, 2}}, {"y", {0, 1}}}})}});
  EXPECT_EQ(parts("horizontal_brace", "floor/2/").size(), 4u) << "the corner in the stair's opening keeps its brace";
  bool told = false;
  for (const auto& w : joist.at("warnings")) told = told || w.get<std::string>().find("床の隅の火打梁") != std::string::npos;
  EXPECT_TRUE(told);
  frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"}, {"roof_braces", false}});
  EXPECT_TRUE(parts("horizontal_brace", "roof/").empty());
}

// D-6: a 下屋 has its corners too (at its 桁's top), as the roof over the second storey.
TEST_F(RoofFrame, TheLeanToHasCornerBracesToo) {
  const json made = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                           {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  EXPECT_EQ(parts("horizontal_brace", "roof/main/").size(), 4u);
  const auto lower = parts("horizontal_brace", "roof/lower/");
  EXPECT_EQ(lower.size(), 4u) << made.value("roof_braces", json()).dump();
  const double low = level(made, "second_fl");
  for (const auto& b : lower) {
    EXPECT_NEAR(b.z1, low, 1) << b.key;
    EXPECT_GE(b.y0, 4 * M - 60) << b.key << " in the 下屋";
  }
}

// D-7: a 下屋's 垂木 stop at the face of the second storey's wall; a 垂木掛け runs along that face under their top ends (its
// inner face on the wall's face, its top on their underside at its outer face), from grid line to grid line, and each of
// them is told which 垂木掛け it sits on. Nothing clashes. With a lean-to drawn (the roof tool's) and with none (the
// frame's own 片流れ).
namespace {
struct LeanTo : RoofFrame {
  void run(bool drawn) {
    const json made = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                             {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
    const double low = level(made, "second_fl");
    json again = made;
    if (drawn) {
      call("create_roof", {{"outline", json::array({{0, 4 * M}, {8 * M, 4 * M}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "shed"},
                           {"height", low}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", json::array({0, 1})},
                           {"wall_sides", json::array({0})}});
      again = frame();
    }
    // one run along the wall, in pieces of the stock (4,000) at most jointed at grid lines (no COM-03)
    auto hangers = parts("rafter_hanger");
    ASSERT_FALSE(hangers.empty()) << again.value("rafter_hangers", json()).dump();
    std::sort(hangers.begin(), hangers.end(), [](const Part& a, const Part& b) { return a.x0 < b.x0; });
    const std::string run = object(hangers[0]).attributes.at("rafter_hanger_run");
    for (std::size_t k = 0; k < hangers.size(); ++k) {
      const auto& h = hangers[k];
      EXPECT_EQ(object(h).attributes.at("rafter_hanger_run"), run);
      EXPECT_NEAR(h.y0, 4 * M + 52.5, 1) << "its inner face on the wall's face (the columns' half: 105)";
      EXPECT_NEAR(h.y1 - h.y0, 45, 1);
      EXPECT_NEAR(h.z1 - h.z0, 105, 1);
      EXPECT_LE(h.x1 - h.x0, 4000 + 1);
      EXPECT_NEAR(std::fmod(h.x0 + 1e-6, M), 0, 1) << "jointed at a grid line";
      if (k) EXPECT_NEAR(h.x0, hangers[k - 1].x1, 1);
      EXPECT_EQ(object(h).attributes.at("roof_zone"), "lower");
    }
    EXPECT_NEAR(hangers.front().x0, 0, 1);
    EXPECT_NEAR(hangers.back().x1, 8 * M, 1);
    const auto& h = hangers.front();
    int seated = 0;
    for (const auto& r : parts("rafter")) {
      const auto& o = object(r);
      if (!o.attributes.count("upper_wall_end")) continue;
      if (r.x1 <= 0 || r.x0 >= 8 * M) continue;  // in the gable's overhang, past the wall
      ++seated;
      EXPECT_EQ(o.attributes.count("rafter_hanger") ? o.attributes.at("rafter_hanger") : "", run) << r.key;
      // its top end over the hanger: the rafter's underside at the hanger's outer face is the hanger's top
      // (the rafter falls away from the wall at 4/10; its axis is its top edge)
      const double topAtWall = r.z1, under = topAtWall - 0.4 * (h.y1 - r.y0) - 60 * std::sqrt(1 + 0.16);
      EXPECT_NEAR(h.z1, under, 20) << r.key;
    }
    EXPECT_GT(seated, 10);
    const auto report = check({{"rules", {"COM-01", "COM-03"}}});
    EXPECT_EQ(count(report, "COM-01", "fail"), 0) << fails(report);
    EXPECT_EQ(count(report, "COM-03", "fail"), 0) << fails(report, "COM-03");
  }
};
}  // namespace
TEST_F(LeanTo, RaftersOfTheFramesOwnLeanToSitOnARafterHanger) { run(false); }
TEST_F(LeanTo, RaftersOfADrawnLeanToSitOnARafterHanger) { run(true); }

// D-14: the 隅木・谷木 have marks of their own (SG・TG), not the 母屋's B nor the 垂木's R, and their section is not the 垂木's.
TEST_F(RoofFrame, HipsAndValleysHaveTheirOwnMarks) {
  const json made = frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}});
  call("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "hip"},
                       {"height", level(made, "eave_top")}, {"pitch", 4}, {"eave", 600}});
  frame();
  const auto hips = parts("hip_rafter");
  ASSERT_EQ(hips.size(), 4u);
  const auto rafter = parts("rafter");
  ASSERT_FALSE(rafter.empty());
  const auto takeOff = json::parse(*construction::takeOff(m.document(), "{}"));
  std::set<std::string> hipMarks, others, hipSections, rafterSections;
  for (const auto& p : takeOff.at("parts")) {
    const std::string role = p.value("role", ""), mark = p.value("mark", "");
    (role == "hip_rafter" ? hipMarks : others).insert(mark);
    if (role == "hip_rafter") hipSections.insert(p.value("section", ""));
    if (role == "rafter") rafterSections.insert(p.value("section", ""));
  }
  for (const auto& s : hipSections) EXPECT_FALSE(rafterSections.count(s)) << s;
  ASSERT_FALSE(hipMarks.empty());
  for (const auto& mark : hipMarks) {
    EXPECT_EQ(mark.rfind("SG", 0), 0u) << mark;
    EXPECT_FALSE(others.count(mark)) << mark;
  }
}

// D-23: the gable walls' triangles over the 桁 are filled: a 妻小屋束 at each grid line and a 間柱 in each bay's middle
// (@455), standing on the 桁 and reaching the roof's underside (the 母屋's 束 already there stay). The verge is carried by
// the 母屋・棟木 run out past the gable wall (出し母屋). Nothing clashes.
TEST_F(RoofFrame, GableWallsHavePostsAndStudsAt455) {
  const json made = frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}});
  const double eaves = level(made, "eave_top");
  for (const double wall : {0.0, 6 * M}) {
    for (int k = 1; k < 8; ++k) {
      const double y = k * M / 2;
      bool found = false;
      for (const char* role : {"roof_post", "stud"})
        for (const auto& p : parts(role, "roof/"))
          if (std::abs((p.x0 + p.x1) / 2 - wall) < 1 && std::abs((p.y0 + p.y1) / 2 - y) < 1) {
            found = true;
            EXPECT_NEAR(p.z0, eaves, 1) << p.key << ": on the 桁";
            // the roof's underside over it: 4/10 up from the eave line to the ridge
            const double underside = eaves + 0.4 * (2 * M - std::abs(y - 2 * M));
            EXPECT_LE(p.z1, underside + 1) << p.key;
            EXPECT_GE(p.z1, underside - 120) << p.key;
            EXPECT_EQ(std::string(role), k % 2 ? "stud" : "roof_post") << p.key;
          }
      EXPECT_TRUE(found) << "x " << wall << " y " << y << " " << made.value("gable_walls", json()).dump();
    }
  }
  // the eaves' walls have nothing over their 桁
  for (const char* role : {"roof_post", "stud"})
    for (const auto& p : parts(role, "roof/"))
      EXPECT_FALSE(std::abs((p.y0 + p.y1) / 2) < 1 || std::abs((p.y0 + p.y1) / 2 - 4 * M) < 1) << p.key;
  // 出し母屋: the 棟木 and the 母屋 reach the verge
  for (const char* role : {"ridge", "purlin"})
    for (const auto& p : parts(role)) {
      EXPECT_LT(p.x0, -300) << p.key;
      EXPECT_GT(p.x1, 6 * M + 300) << p.key;
    }
  const auto report = check();
  EXPECT_EQ(count(report, "COM-01", "fail"), 0) << fails(report);
}

// D-23 under a 登り梁 roof: the gable wall's triangle under the 登り梁 lying along it is filled the same way, up to its
// underside.
TEST_F(RoofFrame, GableWallsUnderASlopedBeamAreFilled) {
  const json made = frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"},
                           {"roof_framing", "noboribari"}});
  const double eaves = level(made, "eave_top");
  call("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", eaves}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const json again = frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"},
                            {"roof_framing", "noboribari"}});
  ASSERT_FALSE(parts("sloped_beam").empty());
  int filled = 0;
  for (const char* role : {"roof_post", "stud"})
    for (const auto& p : parts(role, "roof/"))
      if (std::abs((p.x0 + p.x1) / 2) < 1 && p.z1 - p.z0 > 100) {
        ++filled;
        EXPECT_NEAR(p.z0, eaves, 1) << p.key;
      }
  EXPECT_GE(filled, 5) << again.value("gable_walls", json()).dump();
  // (this bare test frame's 桁 and 登り梁 meet as they did before: only the gable walls' own parts are looked at here)
  const auto report = check();
  EXPECT_EQ(fails(report).find("/gable/"), std::string::npos) << fails(report);
}

// D-21: a frame with a 下屋 has a 小屋伏図 and a 下屋伏図 apart: the 下屋's members (its 垂木掛け) only on the 下屋伏図, the
// upper roof's only on the 小屋伏図. On both the 垂木 are drawn in part (told under the drawing) and each 小屋束 is marked (the
// legend's 小屋束).
TEST_F(RoofFrame, TheLeanToHasAFramingPlanOfItsOwn) {
  frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
         {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  int roofSheets = 0, lowerSheets = 0;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    const std::string& name = set->names[i];
    if (name.find("部材符号表") != std::string::npos) continue;
    roofSheets += name.rfind("小屋伏図", 0) == 0;
    lowerSheets += name.rfind("下屋伏図", 0) == 0;
  }
  EXPECT_GE(roofSheets, 1);
  EXPECT_GE(lowerSheets, 1);
  std::string all;
  for (const auto& n : set->names) all += n + " / ";
  EXPECT_GE(lowerSheets, 1) << all;
  // the views: the 垂木掛け's mark only on the 下屋伏図
  const auto base = draw::framingView(m.document(), "roof", "", false, {});
  ASSERT_TRUE(base) << base.error();
  for (const char* zone : {"main", "lower"}) {
    auto spec = *base;
    spec.roofZone = zone;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    bool hanger = false;
    for (const auto& member : view->parts) hanger = hanger || member.text.rfind("TK", 0) == 0;
    EXPECT_EQ(hanger, std::string(zone) == "lower") << zone;
    EXPECT_TRUE(view->symbols.count("roof_post")) << zone;
    bool told = false;
    for (const auto& note : view->calculationNotes) told = told || note.find("垂木は屋根面ごとに端の") != std::string::npos;
    EXPECT_FALSE(told) << zone << ": lane plainframe1 (5): every rafter is drawn, so nothing is told of the ones not drawn";
  }
  // a frame with no 下屋: one 小屋伏図, as before
  frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
         {"second_floor", {{"x", {0, 8}}, {"y", {0, 6}}}}});
  int lowerParts = 0;
  for (const auto& o : m.document().objects())
    lowerParts += o.attributes.count("roof_zone") && m.document().isVisible(o.id);
  EXPECT_EQ(lowerParts, 0);
  const auto plain = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(plain) << plain.error();
  for (const auto& n : plain->names) EXPECT_EQ(n.find("下屋伏図"), std::string::npos) << n;
}

