// Lane frame-roof (roadmap C2-5): the frame's 小屋組 follows the roofs standing in the model (create_roof: 切妻・寄棟・
// 片流れ, an L with its valley, a lean-to cut by the upper storey). The roof is read from its solid (the planes of its
// underside and the lines where they meet), and the rafters, purlins, ridges, hip and valley rafters and posts are
// made on it; a part with no roof, and a roof of the frame's own form, is the frame as before.
// docs/lanes/frame-roof.md.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <Bnd_Box.hxx>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
using construction::RoofFitLine;

namespace {
constexpr double M = 910;

struct RoofFitTest : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json::object());
  }
  // Makes the frame, or makes it again (the same inputs unless given).
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  double level(const json& result, const char* key) const {
    const std::string id = result.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  std::map<std::string, const Object*> byKey() const {
    std::map<std::string, const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key")) out[o.attributes.at("frame_key")] = &o;
    return out;
  }
  std::vector<const Object*> parts(const std::string& prefix, const std::string& role) const {
    std::vector<const Object*> out;
    for (const auto& [key, o] : byKey())
      if (key.rfind(prefix, 0) == 0 && o->attributes.count("kind") && o->attributes.at("kind") == role &&
          !o->attributes.count("display_only"))
        out.push_back(o);
    return out;
  }
  std::array<double, 6> box(const Object& o) const {
    std::array<double, 6> a{};
    m.document().worldBounds(o).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  std::map<std::string, std::array<double, 6>> places() const {
    std::map<std::string, std::array<double, 6>> out;
    for (const auto& [key, o] : byKey())
      if (key.rfind("grid/", 0) != 0 && !m.document().worldBounds(*o).IsVoid()) out[key] = box(*o);
    return out;
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  static json zone(const json& result, const std::string& name) {
    for (const auto& z : result.value("roof_fit", json::array()))
      if (z.value("zone", std::string()) == name) return z;
    return json::object();
  }
  // Example G's plan: an L (a band 13 x 6 bays and a wing 5 x 4 on its north-west), the second floor on the band's
  // east 7 x 6 bays; the lean-to is the L that is left on the west.
  static json gInputs() {
    return {{"x_bays", 13}, {"y_bays", 10}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
            {"first_floor", {{"outline", json::array({{0, 0}, {13, 0}, {13, 6}, {5, 6}, {5, 10}, {0, 10}})}}},
            {"second_floor", {{"x", {6, 13}}, {"y", {0, 6}}}}};
  }
  // Its lean-to roof as cut_roof_by_upper_storey leaves it: a 寄棟 over the west L, ending at the upper storey's wall.
  json gLeanTo(double height) {
    return call("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {5 * M, 6 * M}, {5 * M, 10 * M}, {0, 10 * M}})},
                                {"kind", "hip"}, {"height", height}, {"pitch", 4}, {"eave", 600}, {"wall_sides", json::array({1})}});
  }
};
}  // namespace

// The roof is read from its solid: a 寄棟 over a rectangle is four planes, four 隅棟 and a 棟.
TEST_F(RoofFitTest, AHipRoofIsFourPlanesFourHipsAndARidge) {
  call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "hip"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}});
  const auto roofs = construction::roofsToFit(m.document(), gp_Trsf());
  ASSERT_EQ(roofs.size(), 1u);
  const auto& roof = roofs.front();
  EXPECT_EQ(roof.kind, "hip");
  EXPECT_NEAR(roof.bearing, 3000, 1e-6);
  EXPECT_EQ(roof.planes.size(), 4u);
  int hips = 0, ridges = 0, valleys = 0;
  for (const auto& l : roof.lines) {
    hips += l.kind == RoofFitLine::Kind::Hip;
    ridges += l.kind == RoofFitLine::Kind::Ridge;
    valleys += l.kind == RoofFitLine::Kind::Valley;
    if (l.kind == RoofFitLine::Kind::Ridge) {  // along X, in the middle, 3 bays x 0.4 above the plates
      EXPECT_NEAR(l.from.Y(), 3 * M, 1e-3);
      EXPECT_NEAR(l.to.Y(), 3 * M, 1e-3);
      EXPECT_NEAR(l.from.X(), 3 * M, 1e-3);
      EXPECT_NEAR(l.to.X(), 5 * M, 1e-3);
      EXPECT_NEAR(l.from.Z(), 3000 + 0.4 * 3 * M, 1e-3);
    } else {  // a hip from the eave's corner (lower) up to the ridge's end
      EXPECT_LT(l.from.Z(), l.to.Z());
      EXPECT_NEAR(l.to.Z(), 3000 + 0.4 * 3 * M, 1e-3);
      EXPECT_NEAR(l.from.Z(), 3000 - 0.4 * 600, 1e-3);
    }
  }
  EXPECT_EQ(hips, 4);
  EXPECT_EQ(ridges, 1);
  EXPECT_EQ(valleys, 0);
  // Every plane's height over the plates' line is the bearing height; the planes cover the plan and its overhangs.
  double area = 0;
  for (const auto& p : roof.planes) {
    area += p.planArea();
    EXPECT_NEAR(p.slope(), 0.4, 1e-9);
  }
  EXPECT_NEAR(area, (8 * M + 1200) * (6 * M + 1200), 1.0);
  EXPECT_GE(roof.planeAt(-300, 100), 0);  // under the eave
  EXPECT_LT(roof.planeAt(-700, 100), 0);  // beyond it
  const int south = roof.planeAt(4 * M, 100);
  ASSERT_GE(south, 0);
  EXPECT_NEAR(roof.planes[south].z(4 * M, 0), 3000, 1e-6);
  // A line along the plane's fall is cut to the plane: from the eave's edge to the ridge.
  const auto parts = roof.planes[south].clip(4 * M, 0, 0, 1);
  ASSERT_EQ(parts.size(), 1u);
  EXPECT_NEAR(parts[0].first, -600, 0.1);
  EXPECT_NEAR(parts[0].second, 3 * M, 0.1);
}

// An L's 寄棟 has a valley from its inner corner, and where it ends against the upper storey's wall there is no plane.
TEST_F(RoofFitTest, AnLHasAValley) {
  gLeanTo(3000);
  const auto roofs = construction::roofsToFit(m.document(), gp_Trsf());
  ASSERT_EQ(roofs.size(), 1u);
  int hips = 0, ridges = 0, valleys = 0;
  for (const auto& l : roofs[0].lines) {
    hips += l.kind == RoofFitLine::Kind::Hip;
    ridges += l.kind == RoofFitLine::Kind::Ridge;
    if (l.kind == RoofFitLine::Kind::Valley) {
      ++valleys;
      // From the eaves' inner corner, through the walls' inner corner (X6/Y7), up to the wing's ridge.
      EXPECT_NEAR(l.from.X(), 5 * M + 600, 1e-3);
      EXPECT_NEAR(l.from.Y(), 6 * M + 600, 1e-3);
      EXPECT_NEAR(l.to.X(), 2.5 * M, 1e-3);
      EXPECT_NEAR(l.to.Y(), 3.5 * M, 1e-3);
    }
  }
  EXPECT_EQ(valleys, 1);
  EXPECT_EQ(ridges, 2);  // the band's (along X) and the wing's (along Y)
  EXPECT_EQ(hips, 4);    // the three outer corners, and the short one between the two ridges
  EXPECT_LT(roofs[0].planeAt(6 * M + 100, 3 * M), 0);  // nothing beyond the wall
}

// Example G's form: the lean-to's 小屋組 follows the L's 寄棟 (not the 片流れ of each strip).
TEST_F(RoofFitTest, ALeanToFollowsTheLShapedHipRoof) {
  const json first = frame(gInputs());
  EXPECT_TRUE(warns(first, "片流れの概略形"));
  EXPECT_EQ(zone(first, "lower").value("status", std::string()), "no_roof");
  const double fl2 = level(first, "second_fl"), eaves = level(first, "eave_top");
  // The roofs: the second floor's 切妻 as the frame's own, and the lean-to's 寄棟 on the lean-to's 桁.
  call("create_roof", {{"outline", json::array({{6 * M, 0}, {13 * M, 0}, {13 * M, 6 * M}, {6 * M, 6 * M}})}, {"kind", "gable"},
                       {"height", eaves}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", json::array({1, 3})}});
  const std::string leanTo = gLeanTo(fl2).at("id");
  const auto before = places();
  const json r = frame();
  // Told: which roof each part followed.
  EXPECT_EQ(zone(r, "main").value("status", std::string()), "same") << r.at("roof_fit").dump();
  const json low = zone(r, "lower");
  ASSERT_EQ(low.value("status", std::string()), "fitted") << r.at("roof_fit").dump();
  ASSERT_EQ(low.at("roofs").size(), 1u);
  EXPECT_EQ(low.at("roofs")[0].at("id"), leanTo);
  EXPECT_EQ(low.at("roofs")[0].at("kind"), "hip");
  EXPECT_NE(low.at("text").get<std::string>().find("寄棟"), std::string::npos);
  EXPECT_FALSE(warns(r, "片流れの概略形"));
  EXPECT_FALSE(warns(r, "載る高さ"));
  EXPECT_FALSE(warns(r, "屋根がありません"));
  EXPECT_EQ(low.value("bays_without_roof", -1), 0);
  // The second floor's roof is the frame's own form: its parts are where they were.
  const auto after = places();
  for (const auto& [key, place] : before)
    if (key.rfind("roof/main/", 0) == 0) {
      ASSERT_TRUE(after.count(key)) << key;
      for (int k = 0; k < 6; ++k) EXPECT_NEAR(after.at(key)[k], place[k], 1e-6) << key;
    }
  // The lean-to: the 隅木 at the three outer corners and between the ridges, the 谷木, the two 棟木.
  const std::string fit = "roof/fit/" + leanTo;
  EXPECT_EQ(parts(fit + "/hip/", "hip_rafter").size(), 4u);
  EXPECT_EQ(parts(fit + "/valley/", "valley_rafter").size(), 1u);
  EXPECT_EQ(parts(fit + "/ridge/", "ridge").size(), 2u);
  EXPECT_EQ(low.at("roofs")[0].at("counts").value("hip_rafter", 0), 4);
  EXPECT_EQ(low.at("roofs")[0].at("counts").value("valley_rafter", 0), 1);
  EXPECT_TRUE(parts("roof/lower/0/", "rafter").empty());  // none of the strips' 片流れ
  // No rafter, purlin or 隅木 goes past the upper storey's wall (the strips' rafters went 600 into it), and none
  // beyond the eaves' edge.
  const auto rafters = parts(fit + "/rafter/", "rafter");
  EXPECT_GT(rafters.size(), 60u);
  for (const char* role : {"rafter", "purlin", "hip_rafter", "valley_rafter", "ridge", "roof_post"})
    for (const auto* o : parts(fit + "/", role)) {
      const auto b = box(*o);
      EXPECT_LE(b[3], 6 * M + 60) << o->attributes.at("frame_key");
      EXPECT_GE(b[0], -600 - 60) << o->attributes.at("frame_key");
      EXPECT_GE(b[1], -600 - 60) << o->attributes.at("frame_key");
      EXPECT_LE(b[4], 10 * M + 600 + 60) << o->attributes.at("frame_key");
      EXPECT_LT(b[5], fl2 + 0.4 * 3 * M + 200) << o->attributes.at("frame_key");  // under the band's ridge
    }
  // The rafters fall four ways (a 寄棟), not one: some along X, some along Y.
  int alongX = 0, alongY = 0;
  for (const auto* o : rafters) {
    const auto b = box(*o);
    (b[3] - b[0] > b[4] - b[1] ? alongX : alongY)++;
  }
  EXPECT_GT(alongX, 10);
  EXPECT_GT(alongY, 10);
  // Every 小屋束 stands on a beam's top: the lean-to's 桁・小屋梁 (2FL) or the 胴差 at the wall.
  const auto posts = parts(fit + "/post/", "roof_post");
  EXPECT_GT(posts.size(), 10u);
  for (const auto* o : posts) {
    const auto b = box(*o);
    EXPECT_GT(b[5] - b[2], 1) << o->attributes.at("frame_key");
    EXPECT_LE(b[2], fl2 + 1e-6) << o->attributes.at("frame_key");
    EXPECT_GE(b[2], fl2 - 100) << o->attributes.at("frame_key");
  }
  // The 桁 go round the lean-to's outline, not along the upper storey's wall (the 胴差 is there).
  for (const auto* o : parts("roof/lower/eaves/", "eave_beam")) {
    const auto b = box(*o);
    EXPECT_FALSE(b[0] > 6 * M - 100 && b[3] < 6 * M + 100 && b[4] - b[1] > 500) << o->attributes.at("frame_key");
  }
  EXPECT_FALSE(parts("roof/lower/eaves/", "eave_beam").empty());
  EXPECT_FALSE(parts("roof/lower/tie/", "roof_beam").empty());
  // The framing plan of the roof is drawn with them, the member table has the new roles, and check_frame reads it.
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec);
  const auto view = draw::makeView(m.document(), *spec);
  ASSERT_TRUE(view);
  EXPECT_FALSE(view->items.empty());
  // The rafters running into the 隅木 (each a different length, so a mark of its own) are marked once a row, with
  // the lowest of their marks, ほか and their pitch; without that every one of them would carry a mark.
  int ranged = 0, rafterMarks = 0;
  for (const auto& mark : view->parts) {  // lane plainframe1: the 部材符号表's marks
    ranged += mark.text.find(" ほか ") != std::string::npos && mark.text.find(" @") != std::string::npos;
    rafterMarks += mark.text.rfind("R", 0) == 0;
  }
  // (wave 1 merge: roofframe D-21 draws only the first rafters of each run and the 下屋 on its own sheet; with drawlabels
  // D-19 the rows left are 3)
  EXPECT_GE(ranged, 3);
  // (lane drawlabels D-19: rafters in line along their own length are no longer one 「@」 row - only side by side ones)
  EXPECT_LT(rafterMarks, 40);
  const json take = call("take_off", {{"system", "timber"}});
  bool hip = false, valley = false;
  for (const auto& row : take.value("rows", json::array())) {
    hip = hip || row.value("role", std::string()) == "hip_rafter";
    valley = valley || row.value("role", std::string()) == "valley_rafter";
  }
  EXPECT_TRUE(hip) << take.dump().substr(0, 600);
  EXPECT_TRUE(valley);
  const auto checked = construction::checkFrame(m.document());
  ASSERT_TRUE(checked) << checked.error();
  // Made again, it is the same (the keys are the roof's).
  const auto once = places();
  frame();
  EXPECT_EQ(places().size(), once.size());
  for (const auto& [key, place] : places()) {
    ASSERT_TRUE(once.count(key)) << key;
    for (int k = 0; k < 6; ++k) EXPECT_NEAR(once.at(key)[k], place[k], 1e-6) << key;
  }
}

// A roof of the frame's own form (切妻 over the rectangle, the frame's pitch and overhangs) changes nothing; a 寄棟
// over the same rectangle gives the 隅木 and rafters on four sides, on the same 桁 and 小屋梁.
TEST_F(RoofFitTest, TheFramesOwnFormStaysAndAHipRoofIsFollowed) {
  const json in = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}};
  const json first = frame(in);
  EXPECT_EQ(zone(first, "main").value("status", std::string()), "no_roof");
  const double eaves = level(first, "eave_top");
  const auto plain = places();
  const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}});
  const std::string roof = call("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eaves}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
  const json same = frame();
  EXPECT_EQ(zone(same, "main").value("status", std::string()), "same") << same.at("roof_fit").dump();
  EXPECT_EQ(places().size(), plain.size());
  for (const auto& [key, place] : places()) {
    ASSERT_TRUE(plain.count(key)) << key;
    for (int k = 0; k < 6; ++k) EXPECT_NEAR(plain.at(key)[k], place[k], 1e-6) << key;
  }
  // The roof made a 寄棟: the frame follows it.
  call("change_roof", {{"id", roof}, {"kind", "hip"}});
  const json hip = frame();
  ASSERT_EQ(zone(hip, "main").value("status", std::string()), "fitted") << hip.at("roof_fit").dump();
  const std::string fit = "roof/fit/" + roof;
  EXPECT_EQ(parts(fit + "/hip/", "hip_rafter").size(), 4u);
  EXPECT_EQ(parts(fit + "/ridge/", "ridge").size(), 1u);
  EXPECT_TRUE(parts("roof/main/rafter/", "rafter").empty());
  EXPECT_TRUE(parts("roof/main/purlin/", "purlin").empty());
  // The 桁 and 小屋梁 are the same parts (the same keys in the same places); lane examplefix1: the 切妻's 桁 along the eaves
  // run 450 out to the verges, the 寄棟's stop at the corners (so do their joints).
  for (const auto& [key, place] : plain)
    if (key.rfind("roof/main/eaves/0,0-8,0", 0) == 0 || key.rfind("roof/main/eaves/0,6-8,6", 0) == 0) {
      if (key.find("/", 16) != std::string::npos) continue;
      const auto now = places();
      ASSERT_TRUE(now.count(key)) << key;
      EXPECT_NEAR(place[0], -450, 1) << key;
      EXPECT_NEAR(place[3], 8 * M + 450, 1) << key;
      EXPECT_NEAR(now.at(key)[0], 0, 1) << key;
      EXPECT_NEAR(now.at(key)[3], 8 * M, 1) << key;
    } else if (key.rfind("roof/main/eaves/", 0) == 0 || key.rfind("roof/main/tie/", 0) == 0) {
      const auto now = places();
      ASSERT_TRUE(now.count(key)) << key;
      for (int k = 0; k < 6; ++k) EXPECT_NEAR(now.at(key)[k], place[k], 1e-6) << key;
    }
  // The ridge is shorter than the 切妻's (it ends where the 隅木 meet it), and rafters fall to the two ends too.
  const auto ridge = box(*parts(fit + "/ridge/", "ridge").front());
  EXPECT_NEAR(ridge[0], 3 * M, 60);
  EXPECT_NEAR(ridge[3], 5 * M, 60);
  int ends = 0;
  for (const auto* o : parts(fit + "/rafter/", "rafter")) {
    const auto b = box(*o);
    ends += b[3] - b[0] > b[4] - b[1];
  }
  EXPECT_GT(ends, 10);
  // The purlins of a slope stop at the 隅木: the one a bay up from the south 桁 runs between X2 and X8 (grid 1..7).
  bool found = false;
  for (const auto* o : parts(fit + "/purlin/", "purlin")) {
    const auto b = box(*o);
    if (std::abs((b[1] + b[4]) / 2 - M) < 60 && b[3] - b[0] > 1000) {
      found = true;
      EXPECT_NEAR(b[0], M, 1);
      EXPECT_NEAR(b[3], 7 * M, 1);
    }
  }
  EXPECT_TRUE(found);
  // The posts: one at a place, each on a beam.
  std::set<std::pair<long, long>> at;
  for (const auto* o : parts(fit + "/post/", "roof_post")) {
    const auto b = box(*o);
    EXPECT_TRUE(at.emplace(std::lround((b[0] + b[3]) / 2), std::lround((b[1] + b[4]) / 2)).second);
    EXPECT_NEAR(b[2], eaves, 1e-6);
  }
  EXPECT_GT(at.size(), 5u);
  // Switched off, the frame is the 切妻 of its inputs again, and says so.
  const json off = frame({{"roof_fit", "off"}});
  EXPECT_EQ(zone(off, "main").value("status", std::string()), "off");
  EXPECT_EQ(places().size(), plain.size());
  EXPECT_TRUE(parts(fit + "/", "hip_rafter").empty());
}

// A 片流れ lean-to against the wall (example F's form): the rafters stop at the wall, the purlin at the wall stays.
TEST_F(RoofFitTest, AShedLeanToStopsAtTheWall) {
  const json in = {{"x_bays", 12}, {"y_bays", 8}, {"storeys", 2}, {"second_floor", {{"x", {0, 8}}, {"y", {0, 8}}}}};
  const json first = frame(in);
  const double fl2 = level(first, "second_fl");
  // With no roof drawn, the strip's rafters stop at the wall's face (lane upperfree, wallframe.md §10: they went on 600
  // past the wall line into the upper storey, through its columns and studs: COM-01).
  double reach = 1e9;
  for (const auto* o : parts("roof/lower/0/rafter/", "rafter")) reach = std::min(reach, box(*o)[0]);
  EXPECT_LT(reach, 1e8);
  EXPECT_GT(reach, 8 * M + 1);
  const std::string roof = call("create_roof", {{"outline", json::array({{8 * M, 0}, {12 * M, 0}, {12 * M, 8 * M}, {8 * M, 8 * M}})},
                                                {"kind", "shed"}, {"height", fl2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450},
                                                {"fall", {1, 0}}, {"wall_sides", json::array({3})}}).at("id");
  const json r = frame();
  ASSERT_EQ(zone(r, "lower").value("status", std::string()), "fitted") << r.at("roof_fit").dump();
  EXPECT_FALSE(warns(r, "片流れの概略形"));
  const std::string fit = "roof/fit/" + roof;
  const auto rafters = parts(fit + "/rafter/", "rafter");
  EXPECT_GT(rafters.size(), 10u);
  for (const auto* o : rafters) {
    const auto b = box(*o);
    EXPECT_NEAR(b[0], 8 * M, 60);            // at the wall
    EXPECT_NEAR(b[3], 12 * M + 600, 60);     // to the eave's edge
  }
  // Purlins on X10, X11, X12, each on posts on the 小屋梁 (none along the wall: the rafters end on it); no 隅木, no 棟木.
  EXPECT_EQ(parts(fit + "/purlin/", "purlin").size(), 3u);
  EXPECT_TRUE(parts(fit + "/", "hip_rafter").empty());
  EXPECT_TRUE(parts(fit + "/", "ridge").empty());
  EXPECT_GT(parts(fit + "/post/", "roof_post").size(), 8u);
}

// What cannot be followed is told in plain words: a roof bearing at another height, bays with no roof over them.
TEST_F(RoofFitTest, WhatDoesNotFitIsTold) {
  // Lean-tos on the east and on the north; a roof over the east one only, 300 above the lean-to's 桁.
  const json in = {{"x_bays", 12}, {"y_bays", 8}, {"storeys", 2}, {"second_floor", {{"x", {0, 8}}, {"y", {0, 6}}}}};
  const json first = frame(in);
  const double fl2 = level(first, "second_fl");
  call("create_roof", {{"outline", json::array({{8 * M, 0}, {12 * M, 0}, {12 * M, 8 * M}, {8 * M, 8 * M}})}, {"kind", "shed"},
                       {"height", fl2 + 300}, {"pitch", 4}, {"eave", 600}, {"fall", {1, 0}}, {"wall_sides", json::array({3})}});
  const json r = frame();
  ASSERT_EQ(zone(r, "lower").value("status", std::string()), "fitted") << r.at("roof_fit").dump();
  EXPECT_TRUE(warns(r, "300 高い")) << r.at("warnings").dump();
  EXPECT_TRUE(warns(r, "屋根がありません")) << r.at("warnings").dump();
  EXPECT_EQ(zone(r, "lower").value("bays_without_roof", 0), 8 * 2);
  // The bays with no roof keep their 桁 and 小屋梁.
  EXPECT_FALSE(parts("roof/lower/eaves/", "eave_beam").empty());
  EXPECT_FALSE(parts("roof/lower/tie/", "roof_beam").empty());
  // A wrong value is refused with the choices.
  const auto bad = json::parse(api.execute(json{{"command", "generate_frame"},
                                                {"args", {{"inputs", {{"roof_fit", "maybe"}}}, {"preview", true}}}}.dump()));
  EXPECT_FALSE(bad.value("ok", true));
  EXPECT_NE(bad.value("error", std::string()).find("roof_fit must be auto or off"), std::string::npos);
}

// Lane shapes3 (C-1): 段違いの屋根 - two 片流れ on one storey whose high edges meet on one line, one higher than the other. Both
// had their own 小屋束 and 母屋 on that line (the same place twice: 45 COM-01 in a house of 8 x 7 bays). The higher one keeps
// them; the lower one's 垂木 stop at the face of its 小屋束 on a 垂木掛け there, as a 下屋's on the upper storey's wall.
namespace {
struct Stepped : RoofFitTest {
  json steppedRoofs(double pitchA, double pitchB, int storeys = 1, bool sideways = false, bool walls = true) {
    // the roofs bear on the frame's own 桁
    const json bare = call("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 6}, {"storeys", storeys}, {"roof", "shed"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    double z = 0;
    for (const auto& [key, o] : byKey())
      if (o->attributes.count("kind") && o->attributes.at("kind") == "eave_beam") z = std::max(z, box(*o)[5]);
    EXPECT_GT(z, 2000);
    EXPECT_TRUE(m.history().undo());
    const auto at = [&](double u, double v) { return sideways ? json{v, u} : json{u, v}; };
    const auto ring = [&](double v0, double v1) {
      json r = json::array({at(0, v0), at(6 * M, v0), at(6 * M, v1), at(0, v1)});
      return r;
    };
    const auto fall = [&](double d) { return sideways ? json{d, 0} : json{0, d}; };
    // the edge on the shared line, of the ring as given: 2 of the first, 0 of the second
    call("create_roof", {{"outline", ring(0, 4 * M)}, {"kind", "shed"}, {"fall", fall(-1)}, {"height", z}, {"pitch", pitchA}, {"eave", 600}, {"gable_eave", 300}, {"wall_sides", walls ? json::array({2}) : json::array()}});
    call("create_roof", {{"outline", ring(4 * M, 7 * M)}, {"kind", "shed"}, {"fall", fall(1)}, {"height", z}, {"pitch", pitchB}, {"eave", 600}, {"gable_eave", 300}, {"wall_sides", walls ? json::array({0}) : json::array()}});
    return frame({{"x_bays", sideways ? 7 : 6}, {"y_bays", sideways ? 6 : 7}, {"storeys", storeys}, {"roof", "shed"}});
  }
  int clashes(std::string* first) {
    const auto r = construction::checkFrame(m.document(), json{{"rules", json::array({"COM-01", "COM-02"})}}.dump());
    EXPECT_TRUE(r) << r.error();
    int n = 0, seen = 0;
    const json report = r ? json::parse(*r) : json{{"results", json::array()}};
    for (const auto& i : report.at("results")) {
      ++seen;
      if (i.at("status") == "fail" && !n++) *first = i.dump().substr(0, 900);
    }
    EXPECT_GT(seen, 0);
    return n;
  }
  int onLine(const std::string& role, bool sideways = false) const {  // members lying (or standing) on the shared line
    int n = 0;
    for (const auto* o : parts("roof/fit/", role)) {
      const auto b = box(*o);
      n += b[sideways ? 0 : 1] > 4 * M - 70 && b[sideways ? 3 : 4] < 4 * M + 70;
    }
    return n;
  }
};
}  // namespace
TEST_F(Stepped, TheLowerRoofHangsOnTheHigherOnesPosts) {
  const json r = steppedRoofs(3, 2);
  std::string first;
  EXPECT_EQ(clashes(&first), 0) << first;
  EXPECT_EQ(onLine("roof_post"), 7);  // one at each grid line, the higher roof's
  EXPECT_EQ(onLine("purlin"), 1);
  EXPECT_GE(parts("roof/fit/", "rafter_hanger").size(), 1u);
  EXPECT_TRUE(warns(r, "段違い")) << r.value("warnings", json::array()).dump();
}
TEST_F(Stepped, OnTheUpperOfTwoStoreysAndTheOtherWayRound) {
  steppedRoofs(2, 4, 2, true);
  std::string first;
  EXPECT_EQ(clashes(&first), 0) << first;
  EXPECT_EQ(onLine("purlin", true), 1);
  EXPECT_GE(parts("roof/fit/", "rafter_hanger").size(), 1u);
}
// Two halves that meet at one height are a 切妻 in two pieces: one 母屋 and one row of 小屋束 for both.
TEST_F(Stepped, TwoHalvesOfOneHeightShareThePurlin) {
  steppedRoofs(3, 4);  // 4 bays x 0.3 = 3 bays x 0.4
  std::string first;
  EXPECT_EQ(clashes(&first), 0) << first;
  EXPECT_EQ(onLine("purlin"), 1);
  EXPECT_EQ(onLine("roof_post"), 7);
  EXPECT_EQ(parts("roof/fit/", "rafter_hanger").size(), 0u);
}
// With its overhang left on that edge the lower roof runs in under the higher one: told, with what to change.
TEST_F(Stepped, AnOverhangUnderTheHigherRoofIsTold) {
  const json r = steppedRoofs(3, 2, 1, false, false);
  EXPECT_TRUE(warns(r, "高い方の屋根の下に入っています")) << r.value("warnings", json::array()).dump();
  EXPECT_TRUE(warns(r, "wall_sides"));
}

// Lane shapes3 (E-3, E-4): a house 3.7 wide on lines 0 / 900 / 1,900 / 2,800 / 3,700 with a last bay of 500 (狭小). The ridge (1,850)
// stood 50 beside the 1,900 line's 母屋, each with its own 小屋束; the corner 火打 ran through the 大引 500 from the wall.
TEST_F(Stepped, ARidgeBesideAGridLineAndANarrowLastBay) {
  const auto inputs = [](double) {
    return json{{"axes", {{"x", {0, 900, 1900, 2800, 3700}}, {"y", {0, 1000, 2000, 3000, 4000, 5000, 5500}}}}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "y"}};
  };
  call("generate_frame", {{"inputs", inputs(0)}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double z = 0;
  for (const auto& [key, o] : byKey())
    if (o->attributes.count("kind") && o->attributes.at("kind") == "eave_beam") z = std::max(z, box(*o)[5]);
  EXPECT_TRUE(m.history().undo());
  call("create_roof", {{"outline", json::array({{0, 0}, {3700, 0}, {3700, 5500}, {0, 5500}})}, {"kind", "gable"}, {"height", z}, {"pitch", 4}, {"eave", 400}, {"gable_eave", 200}, {"gable_sides", {0, 2}}});
  frame(inputs(0));
  std::string first;
  EXPECT_EQ(clashes(&first), 0) << first;
  EXPECT_EQ(parts("roof/fit/", "ridge").size(), 1u);
  EXPECT_EQ(parts("roof/fit/", "purlin").size(), 2u);  // 900 and 2,800
}
