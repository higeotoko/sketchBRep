// Lane sway1 (docs/lanes/sway1.md): the 振れ止め of a 和小屋 (令46条3項「小屋組には振れ止めを設けなければならない」).
// check_frame SWAY-01: on a frame whose 小屋ばり組 the person declared as 平28国交告691号 第三号 (令和5年国交告第229号),
// each 小屋束 longer than 600 mm (第三号ホ) with no 小屋貫 / 桁行筋かい against it fails with its fix; any other frame gets
// a row to show the 振れ止め on the drawings (not evaluated, never a fail). generate_frame's roof_sway makes the 小屋貫
// (27×105) or 桁行筋かい (15×90, N50 × 2) along each 母屋・棟木; the 小屋伏図 shows them dashed with their legend.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Sway1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 600);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  // A one-storey 和小屋 8 x 6 bays, a 切妻 at 5 寸: the 小屋束 near the ridge are longer than 600 mm, those near the eaves not.
  json house(json sway = json()) {
    json in = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}, {"roof_pitch", 5}};
    if (!sway.is_null()) in["roof_sway"] = sway;
    return frame(in);
  }
  std::vector<const doc::Object*> parts(const std::string& kind) const {
    std::vector<const doc::Object*> out;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind) out.push_back(&o);
    return out;
  }
  json sway() {
    const json r = call("check_frame", {{"rules", {"SWAY-01", "COM-01"}}});
    return r;
  }
  static std::vector<json> rows(const json& r, const std::string& rule, const std::string& status = std::string()) {
    std::vector<json> out;
    for (const auto& x : r.at("results"))
      if (x.at("rule") == rule && (status.empty() || x.at("status") == status)) out.push_back(x);
    return out;
  }
  int postsOver600() const {
    int n = 0;
    for (const auto* o : parts("roof_post")) {
      const Bnd_Box b = m.document().worldBounds(*o);
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      n += z1 - z0 > 600 + 1e-6;
    }
    return n;
  }
};
}  // namespace

// Not the 第三号 route: one row to show the 振れ止め on the drawings (令46条3項 gives no size): never a fail.
TEST_F(Sway1, WithoutTheRouteTheSwayIsToBeShownNotFailed) {
  house();
  ASSERT_GT(parts("roof_post").size(), 4u);
  ASSERT_GT(postsOver600(), 0);
  const json r = sway();
  const auto all = rows(r, "SWAY-01");
  ASSERT_EQ(all.size(), 1u) << r.dump().substr(0, 800);
  EXPECT_EQ(all[0].at("status"), "not_evaluated");
  EXPECT_EQ(all[0].at("reason_code"), "sway_show_on_drawing");
  EXPECT_NE(all[0].at("message").get<std::string>().find("令46条3項"), std::string::npos);
  EXPECT_EQ(all[0].at("measured").at("over_600").get<int>(), postsOver600());
}

// On the 第三号 route: each 小屋束 over 600 mm with nothing against it fails, with its fix; those of 600 mm or less do not.
TEST_F(Sway1, OnTheThirdRouteAPostOver600WithoutSwayFailsWithItsFix) {
  house({{"members", "none"}, {"route", "notice691_3"}});
  const json r = sway();
  const auto fails = rows(r, "SWAY-01", "fail");
  EXPECT_EQ(static_cast<int>(fails.size()), postsOver600());
  ASSERT_FALSE(fails.empty());
  for (const auto& f : fails) {
    EXPECT_GT(f.at("measured").at("post_height_mm").get<double>(), 600);
    EXPECT_EQ(f.at("required").at("fix").at("command"), "generate_frame");
    EXPECT_NE(f.at("message").get<std::string>().find("第三号ホ"), std::string::npos);
  }
  EXPECT_TRUE(rows(r, "SWAY-01", "pass").empty());
}

// 小屋貫 27×105 along each 母屋・棟木 between the posts over 600 mm: horizontal, face to face, no clash; the route then passes.
TEST_F(Sway1, NukiAreMadeAlongThePurlinsAndHoldThePosts) {
  const json made = house({{"members", "nuki"}, {"route", "notice691_3"}});
  const auto nuki = parts("roof_nuki");
  ASSERT_FALSE(nuki.empty()) << made.value("roof_sway", json()).dump();
  EXPECT_EQ(made.at("roof_sway").at("made").get<int>(), static_cast<int>(nuki.size()));
  for (const auto* o : nuki) {
    const Bnd_Box b = m.document().worldBounds(*o);
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    EXPECT_NEAR(z1 - z0, 105, 1.0);        // horizontal, 105 high
    EXPECT_GT(x1 - x0, y1 - y0);           // along the ridge (x): the 桁行方向
    EXPECT_NEAR(y1 - y0, 27, 1.0);
  }
  const json r = sway();
  EXPECT_TRUE(rows(r, "SWAY-01", "fail").empty()) << r.dump().substr(0, 800);
  EXPECT_EQ(rows(r, "SWAY-01", "pass").size(), 1u);
  EXPECT_TRUE(rows(r, "COM-01", "fail").empty()) << rows(r, "COM-01", "fail").front().dump().substr(0, 600);
  // 'all': every pair of posts under a purlin, not only those over 600 mm.
  const int over = static_cast<int>(nuki.size());
  frame({{"roof_sway", {{"members", "nuki"}, {"when", "all"}, {"route", "notice691_3"}}}});
  EXPECT_GT(static_cast<int>(parts("roof_nuki").size()), over);
}

// 桁行筋かい 15×90 on the posts' faces, turning each bay on the other face, its nails told: no clash; the route passes.
TEST_F(Sway1, BracesAreMadeOnThePostsFacesAndHoldThePosts) {
  house({{"members", "brace"}, {"route", "notice691_3"}});
  const auto braces = parts("roof_sway_brace");
  ASSERT_FALSE(braces.empty());
  for (const auto* o : braces) EXPECT_NE(o->attributes.at("nails").find("N50"), std::string::npos);
  const json r = sway();
  EXPECT_TRUE(rows(r, "SWAY-01", "fail").empty());
  EXPECT_TRUE(rows(r, "COM-01", "fail").empty()) << rows(r, "COM-01", "fail").front().dump().substr(0, 600);
  // made without the route: still a row to show them, now counting them (no fail, no pass)
  frame({{"roof_sway", {{"route", nullptr}}}});
  const auto shown = rows(sway(), "SWAY-01");
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_EQ(shown[0].at("status"), "not_evaluated");
  EXPECT_GT(shown[0].at("measured").at("braces").get<int>(), 0);
}

// A wrong input is refused (nothing made); the 小屋伏図 draws the 小屋貫 dashed with its legend.
TEST_F(Sway1, BadInputsAreRefusedAndThePlanShowsTheNuki) {
  house();
  const json bad = call("generate_frame", {{"replace", frameId}, {"inputs", {{"roof_sway", {{"members", "rope"}}}}}, {"preview", false},
                                           {"expected_revision", m.history().revision()}},
                        false);
  EXPECT_NE(bad.dump().find("roof_sway"), std::string::npos);
  frame({{"roof_sway", {{"members", "nuki"}}}});
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec) << spec.error();
  const auto view = draw::makeView(m.document(), *spec);
  ASSERT_TRUE(view) << view.error();
  const int dashed = static_cast<int>(std::count_if(view->items.begin(), view->items.end(), [](const draw::Item& i) {
    return i.legend.rfind("小屋貫", 0) == 0 && i.pen == draw::Pen::Hidden;
  }));
  EXPECT_EQ(dashed, static_cast<int>(parts("roof_nuki").size()));
  EXPECT_TRUE(view->symbols.count("roof_sway"));  // its legend row on the framing plan
}
