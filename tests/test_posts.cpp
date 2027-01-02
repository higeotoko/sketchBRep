// Lane posts (docs/lanes/posts.md, docs/453 §4.2 D-5・D-15・D-16): the posts of a frame and what the drawings say of them -
// the through columns at the corners and the key points only, a second-storey column with no column under it marked
// 上階柱 on its 受け梁, a second-storey bearing wall over none told (BRC-03), the members carrying a balcony and a bay
// window - on small houses of these tests' own (not an example's), so they hold for any house.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct Posts : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  json make(json args) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Part> parts(const std::string& kind) {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind || o.attributes.count("display_only")) continue;
      const auto key = o.attributes.find("frame_key");
      if (key == o.attributes.end()) continue;
      Part p{k->second, key->second, o.id};
      m.document().worldBounds(o).Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  std::string attr(const Part& p, const char* key) {
    const auto& a = m.document().find(p.id)->attributes;
    const auto it = a.find(key);
    return it == a.end() ? std::string() : it->second;
  }
  std::set<std::string> throughKeys() {
    std::set<std::string> out;
    for (const auto& p : parts("through_column")) out.insert(p.key);
    return out;
  }
  json frameChecks(const std::vector<std::string>& rules) {
    return ok("check_frame", {{"rules", rules}}).at("results");
  }
  int failsOf(const char* rule, std::string* text = nullptr) {
    int n = 0;
    const json all = ok("check_frame");  // kept: a range-for over a temporary's member would dangle
    for (const auto& r : all.at("results"))
      if (r.at("rule") == rule && r.at("status") == "fail") {
        ++n;
        if (text) *text += r.value("message", std::string()) + "\n";
      }
    return n;
  }
  // A 2-storey house of 6 × 4 bays from walls, the same plan on both storeys.
  ObjectId south1, south2, east1;
  void house() {
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      if (e < 300 && f < FL2 + 100) south1 = o.id;
      if (e < 300 && c > FL2 - 100) south2 = o.id;
      if (a > 6 * M - 300 && f < FL2 + 100) east1 = o.id;
    }
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  }
};
}  // namespace

// D-15: the default through columns are the second floor's corners and the first storey's corners on the second floor's
// outline; every outline column with perimeter (the default before), the corners only with corners.
TEST_F(Posts, ThroughColumnsAtTheCornersAndTheKeyPoints) {
  const json rect = make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}}}});
  EXPECT_EQ(throughKeys(), (std::set<std::string>{"column/0/0/1", "column/6/0/1", "column/6/4/1", "column/0/4/1"}));
  // the side's middle is a pair of 管柱, the 胴差 over it
  bool pair = false;
  for (const auto& p : parts("column")) pair |= p.key == "column/3/0/2";
  EXPECT_TRUE(pair);
  bool told = false;
  for (const auto& w : rect.at("warnings")) told |= w.get<std::string>().find("隅と要所") != std::string::npos ||
                                                  w.get<std::string>().find("1 階の隅が 2 階の外周に来る所") != std::string::npos;
  EXPECT_TRUE(told);
  // perimeter: all the outline's columns (6 × 4: 20 points)
  make({{"replace", rect.at("frame")}, {"inputs", {{"through_columns", "perimeter"}}}});
  EXPECT_EQ(throughKeys().size(), 20u);
  // an L-shaped first storey under a rectangle: the first storey's 入隅 (4, 2) is on the second floor's outline
  const json l = make({{"replace", rect.at("frame")},
                       {"inputs", {{"through_columns", nullptr},
                                   {"first_floor", {{"outline", json::array({{0, 0}, {6, 0}, {6, 2}, {4, 2}, {4, 4}, {0, 4}})}}},
                                   {"second_floor", {{"x", {0, 6}}, {"y", {0, 2}}}}}}});
  EXPECT_EQ(throughKeys(), (std::set<std::string>{"column/0/0/1", "column/6/0/1", "column/6/2/1", "column/0/2/1", "column/4/2/1"}))
      << l.at("warnings").dump().substr(0, 2000);
  // the checks stay as they were: TMB-03 (the through columns go on) and no fail
  const json checked = ok("check_frame");  // kept: a range-for over a temporary's member would dangle
  for (const auto& r : checked.at("results")) EXPECT_NE(r.at("status"), "fail") << r.dump().substr(0, 600);
}

// D-15: a 軸組図 draws a through column on past the 胴差 framing into it, told in its legend; the plans ring it as before.
TEST_F(Posts, AFrameElevationDrawsTheThroughColumnOnPastTheBeams) {
  make({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2}}}});
  draw::ViewSpec s = draw::sectionView(gp_Pnt(2 * M, -150, 0), gp_Dir(0, -1, 0));
  s.sectionDepth = 300;
  s.tags = {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"};
  s.memberLabels = true;
  s.fill = false;
  const auto view = draw::makeView(m.document(), s);
  ASSERT_TRUE(view.ok()) << view.error();
  EXPECT_TRUE(view->symbols.count("through_column_elevation"));
}

// D-5: a second-storey column over a first-storey opening (its column left out there) stands on the 胴差: told, marked
// 上階柱 and its beam 受け梁 (TMB-01 要確認), drawn on the 2階床伏図 and the 軸組図.
TEST_F(Posts, AnUpperColumnOverAnOpeningIsToldAndDrawn) {
  house();
  // a 1,650 window on the first storey's south wall round X4 (x = 3M): the first storey's column there is left out
  ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, FL1 + 1500}},
                        {"width", 1650}, {"height", 1100}, {"sill", 900}});
  const json made = make({{"from_walls", true}});
  bool found = false;
  for (const auto& n : made.at("upper_columns_on_beams"))
    if (n.at("at") == "X4Y1") {
      found = true;
      EXPECT_NE(n.at("why").get<std::string>().find("1階の開口の上"), std::string::npos);
      EXPECT_FALSE(n.at("beams").empty());
    }
  ASSERT_TRUE(found) << made.at("upper_columns_on_beams").dump();
  std::string column;
  for (const auto& p : parts("column"))
    if (std::abs((p.x0 + p.x1) / 2 - 3 * M) < 1 && std::abs((p.y0 + p.y1) / 2) < 1 && p.z0 > FL2 - 800) {
      column = p.id;
      EXPECT_FALSE(attr(p, "upper_column_on_beam").empty());
      EXPECT_FALSE(attr(p, "beam_over_opening").empty());
    }
  ASSERT_FALSE(column.empty());
  int carriers = 0;
  for (const auto& p : parts("rim_beam")) carriers += !attr(p, "carries_columns").empty();
  EXPECT_GE(carriers, 1);
  // TMB-01: 要確認 for it (never a pass on the beam's size)
  bool tmb = false;
  for (const auto& r : frameChecks({"TMB-01"}))
    for (const auto& t : r.at("targets"))
      if (t == column) tmb = r.at("status") == "not_evaluated";
  EXPECT_TRUE(tmb);
  // drawn: the 2階床伏図 and the south 軸組図
  const auto plan = draw::framingView(m.document(), "second_floor", "", false, {});
  ASSERT_TRUE(plan.ok());
  const auto planView = draw::makeView(m.document(), *plan);
  ASSERT_TRUE(planView.ok());
  EXPECT_TRUE(planView->symbols.count("upper_column"));
  // lane structdraw (A-4): on the plan the 上階柱 is its symbol and the 受け梁 a thick line on the beam (no floating words)
  int thick = 0;
  for (const auto& i : planView->items) thick += i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Cut;
  EXPECT_GE(thick, 1);
  for (const auto& b : planView->bracingMarks) EXPECT_TRUE(b.text != "上階柱" && b.text != "受け梁") << b.text;
  draw::ViewSpec s = draw::sectionView(gp_Pnt(3 * M, -150, 0), gp_Dir(0, -1, 0));
  s.sectionDepth = 300;
  s.tags = {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"};
  s.memberLabels = true;
  s.fill = false;
  const auto elevation = draw::makeView(m.document(), s);
  ASSERT_TRUE(elevation.ok());
  EXPECT_TRUE(elevation->symbols.count("upper_column"));
}

// D-5: BRC-03, a second-storey brace with a first-storey one under it passes; with only the 胴差 under it, 要確認.
TEST_F(Posts, AnUpperBraceOverNoBearingWallIsTold) {
  make({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2},
                    {"braces", json::array({{{"storey", 1}, {"from", {2, 0}}, {"to", {3, 0}}},
                                            {{"storey", 2}, {"from", {2, 0}}, {"to", {3, 0}}},
                                            {{"storey", 2}, {"from", {0, 3}}, {"to", {1, 3}}}})}}}});
  int pass = 0, told = 0;
  for (const auto& r : frameChecks({"BRC-03"})) {
    if (r.at("status") == "pass") ++pass;
    if (r.at("status") == "not_evaluated") {
      ++told;
      EXPECT_EQ(r.at("reason_code"), "bearing_wall_on_beam");
      EXPECT_NE(r.at("message").get<std::string>().find("要確認"), std::string::npos);
    }
    EXPECT_NE(r.at("status"), "fail");
  }
  EXPECT_GE(pass, 1);
  EXPECT_GE(told, 1);
}

// Lane fuzz1: a second balcony on the same wall cut the same 胴差 again, its pieces under the first one's keys: no frame at all
// ("Duplicate recipe key").
TEST_F(Posts, TwoBalconiesOnOneWall) {
  house();
  ok("create_balcony", {{"host", south2}, {"at", {3 * M, -500}}, {"top", FL2 - 30}, {"width", 2730}, {"depth", 910}});
  ok("create_balcony", {{"host", south2}, {"at", {4 * M, -500}}, {"top", FL2 - 30}, {"width", 2730}, {"depth", 910}});
  const json made = make({{"from_walls", true}});
  std::size_t balconies = 0;
  for (const auto& n : made.at("overhang_members")) balconies += n.at("kind") == "balcony";
  EXPECT_EQ(balconies, 2u);
}

// D-16: a balcony on the second floor: the floor beams across its wall run out under it (跳ね出し梁), a front beam joins
// their ends, the 胴差 is cut at them (no collision), the 引き込み told against twice the reach (慣行の目安).
TEST_F(Posts, ABalconyIsCarriedOnCantilevers) {
  house();
  ok("create_balcony", {{"host", south2}, {"at", {3 * M, -500}}, {"top", FL2 - 30}, {"width", 2730}, {"depth", 910}});
  const json made = make({{"from_walls", true}});
  json note;
  for (const auto& n : made.at("overhang_members"))
    if (n.at("kind") == "balcony") note = n;
  ASSERT_TRUE(note.is_object()) << made.at("overhang_members").dump() << made.at("warnings").dump().substr(0, 3000);
  ASSERT_TRUE(note.contains("beams")) << note.dump();
  EXPECT_GE(note.at("beams").size(), 2u);
  for (const auto& b : note.at("beams")) EXPECT_GE(b.at("back_mm").get<double>(), 2 * 910 - 1);
  int out = 0;
  for (const auto& p : parts("floor_beam"))
    if (attr(p, "overhang") == "cantilever") {
      ++out;
      EXPECT_LT(p.y0, -700);  // out under the balcony
    }
  EXPECT_GE(out, 2);
  bool front = false;
  for (const auto& p : parts("floor_beam")) front |= p.key.find("/front") != std::string::npos && attr(p, "overhang") == "carried";
  EXPECT_TRUE(front);
  std::string text;
  EXPECT_EQ(failsOf("COM-01", &text), 0) << text.substr(0, 3000);
  // drawn: the 2階床伏図 names them
  const auto plan = draw::framingView(m.document(), "second_floor", "", false, {});
  ASSERT_TRUE(plan.ok());
  const auto view = draw::makeView(m.document(), *plan);
  ASSERT_TRUE(view.ok());
  int words = 0;
  for (const auto& b : view->bracingMarks) words += b.text.find("跳ね出し梁") != std::string::npos;
  EXPECT_GE(words, 1);
  // off: none
  const json none = make({{"replace", made.at("frame")}, {"inputs", {{"overhang_members", "off"}}}});
  EXPECT_TRUE(none.at("overhang_members").empty());
}

// D-16: a bay window: a 持ち出し材 (bracket) each side under its base, from the wall's centre line out to its face.
TEST_F(Posts, ABayWindowIsCarriedOnBrackets) {
  house();
  ok("place_openings", {{"host", east1}, {"face_normal", {1, 0, 0}}, {"at", {6 * M, 2 * M, FL1 + 1300}},
                        {"width", 1650}, {"height", 1100}, {"sill", 800}});
  ok("make_bay_window", {{"host", east1}, {"opening", 1}, {"room_ceiling", 2400}});
  const json made = make({{"from_walls", true}});
  const auto brackets = parts("bracket");
  ASSERT_EQ(brackets.size(), 2u) << made.at("overhang_members").dump() << made.at("warnings").dump().substr(0, 2000);
  for (const auto& b : brackets) {
    EXPECT_LT(b.x0, 6 * M + 60);   // from the wall's line
    EXPECT_GT(b.x1, 6 * M + 300);  // out under the bay
    EXPECT_EQ(attr(b, "overhang_member"), "持ち出し材（出窓）");
  }
  std::string text;
  EXPECT_EQ(failsOf("COM-01", &text), 0) << text.substr(0, 3000);
}
