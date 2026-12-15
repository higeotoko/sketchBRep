// Lane framefix (docs/lanes/framefix.md, docs/453 §4.2 D-1〜D-4): the frame's own rules for the uprights beside the
// openings, the floor's girders and posts, the interior walls' columns and the 頭つなぎ under a 登り梁 roof - on a small
// house of these tests' own (not an example's), so they hold for any house.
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

struct FrameFix : testing::Test {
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
  ObjectId wall(json points, double base, double height, const char* type = "interior_board") {
    return ok("create_wall", {{"points", points}, {"type", type}, {"base", base}, {"height", height}}).at("ids")[0];
  }
  json make(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
    double cx() const { return (x0 + x1) / 2; }
    double cy() const { return (y0 + y1) / 2; }
  };
  // the members (and with marks, the marks of the frame too: a 鋼製束 is one)
  std::vector<Part> parts(const std::string& kind = "", bool marks = false) {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || (!kind.empty() && k->second != kind)) continue;
      const auto key = o.attributes.find("frame_key");
      if (key == o.attributes.end() || (!marks && o.attributes.count("display_only"))) continue;
      Part p{k->second, key->second, o.id};
      m.document().worldBounds(o).Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  const Object& object(const Part& p) { return *m.document().find(p.id); }
  // check_structure's fails by rule, but for the parts under roof/ (the 小屋組's own matters, as wallframe2's tests)
  std::map<std::string, std::vector<std::string>> failKeys;
  int fails(const std::set<std::string>& rules) {
    failKeys.clear();
    int n = 0;
    const json s = ok("check_structure");
    for (const auto& r : s.at("checks")) {
      if (r.at("status") != "fail" || !rules.count(r.at("rule").get<std::string>())) continue;
      bool roof = false;
      std::string keys;
      for (const auto& t : r.value("targets", json::array()))
        if (const Object* o = m.document().find(t.get<std::string>()); o && o->attributes.count("frame_key")) {
          keys += o->attributes.at("frame_key") + " ";
          roof = roof || o->attributes.at("frame_key").rfind("roof/", 0) == 0;
        }
      if (roof) continue;
      failKeys[r.at("rule").get<std::string>()].push_back(keys + r.value("text", std::string()));
      ++n;
    }
    return n;
  }
  std::string failText() const { return json(failKeys).dump().substr(0, 3000); }

  // A 2-storey house of 6 × 4 bays, both storeys the same, a gable roof with its ridge along X over Y3 (y = 2M). The
  // first storey has an interior wall on X4 (x = 3M) from the south to the north wall; the second storey an interior
  // wall on Y3 (y = 2M, under the ridge) from the west to the east wall.
  ObjectId south1, south2, x4, y3;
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
    }
    x4 = wall(json::array({{3 * M, 0}, {3 * M, 4 * M}}), FL1, FL2 - FL1);
    y3 = wall(json::array({{0, 2 * M}, {6 * M, 2 * M}}), FL2, PLATE - FL2);
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  }
  // The openings: a 掃き出し (1,450, to the floor) on the first storey's south wall over the grid line X3 (x = 2M), a
  // window (1,200) on the second storey's south wall over X4 (x = 3M), and a door (780) in the interior wall X4.
  void openings() {
    ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, FL1 + 1000}},
                          {"width", 1450}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"host", south2}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, FL2 + 1500}},
                          {"width", 1200}, {"height", 1100}, {"sill", 900}});
    ok("place_openings", {{"host", x4}, {"face_normal", {1, 0, 0}}, {"at", {3 * M, 1 * M, FL1 + 1000}},
                          {"width", 780}, {"height", 2000}, {"sill", 0}});
  }
};
}  // namespace

// D-1: beside every opening edge with no column at it stands a post of the columns' section (窓柱・戸の柱), one each side,
// from the sill / the floor beam up to the 横架材 over it; the lintel (and the window sill) runs from post to post; no
// 30 mm 受け is left and no stud stands where a post does. Nothing clashes and MOD-01 takes the posts as designed.
TEST_F(FrameFix, PostsBesideTheOpeningsAreColumns) {
  house();
  openings();
  const json made = make();
  EXPECT_TRUE(made.value("opening_posts_not_made", json::array()).empty()) << made.at("opening_posts_not_made").dump();
  for (const auto& s : parts("stud")) EXPECT_FALSE(object(s).attributes.count("opening_jack")) << s.key;
  std::vector<Part> posts;
  for (const auto& c : parts("column"))
    if (object(c).attributes.count("opening_post")) posts.push_back(c);
  // 掃き出し 2, the window 2, the door 2 (no column of the grid within a column's width of any of the edges)
  ASSERT_EQ(posts.size(), 6u) << made.value("opening_framing", json()).dump().substr(0, 2000);
  for (const auto& p : posts) {
    EXPECT_NEAR(std::min(p.x1 - p.x0, p.y1 - p.y0), 105, 1) << p.key;  // the columns' section
    // a foot on a sill or a floor beam, a head under a 横架材
    bool foot = false, head = false;
    for (const auto& q : parts()) {
      if (q.kind != "sill" && q.kind != "floor_beam" && q.kind != "rim_beam" && q.kind != "eave_beam" && q.kind != "roof_beam") continue;
      if (p.cx() < q.x0 - 1 || p.cx() > q.x1 + 1 || p.cy() < q.y0 - 1 || p.cy() > q.y1 + 1) continue;
      foot = foot || std::abs(q.z1 - p.z0) < 2;
      head = head || std::abs(q.z0 - p.z1) < 2;
    }
    EXPECT_TRUE(foot) << p.key;
    EXPECT_TRUE(head) << p.key;
    // no stud where it stands
    for (const auto& s : parts("stud"))
      if (std::abs(s.cx() - p.cx()) < 1 || std::abs(s.cy() - p.cy()) < 1) {
        const double along = std::abs(s.cx() - p.cx()) < 1 ? std::abs(s.cy() - p.cy()) : std::abs(s.cx() - p.cx());
        if (s.z1 > p.z0 + 1 && s.z0 < p.z1 - 1) EXPECT_GE(along, (105 + 30) / 2.0 - 1) << s.key << " beside " << p.key;
      }
  }
  // the lintels end at the posts' (or a column's) centres: every lintel end has a column there
  for (const auto& l : parts("lintel")) {
    const bool alongX = l.x1 - l.x0 > l.y1 - l.y0;
    for (const double end : {alongX ? l.x0 : l.y0, alongX ? l.x1 : l.y1}) {
      bool on = false;
      for (const auto& c : parts())
        if ((c.kind == "column" || c.kind == "through_column") && std::abs((alongX ? c.cy() : c.cx()) - (alongX ? l.cy() : l.cx())) < 1 &&
            std::abs((alongX ? c.cx() : c.cy()) - end) < 105 / 2.0 + 1)
          on = true;
      EXPECT_TRUE(on) << l.key;
    }
  }
  EXPECT_EQ(fails({"COM-01", "COM-02"}), 0) << failText();
  const json mod = ok("check_frame", {{"system", "timber"}, {"rules", {"MOD-01"}}});
  int modFails = 0;
  for (const auto& r : mod.at("results")) modFails += r.value("rule", std::string()) == "MOD-01" && r.value("status", std::string()) == "fail";
  EXPECT_EQ(modFails, 0) << mod.dump().substr(0, 1500);
}

// D-2: the first floor's girders (大引) lie on every grid line a module apart, and along each the floor posts (床束) and
// the sills it rests on are no farther apart than a module; the 1階床伏図 marks the posts. girder_spacing two_modules
// keeps the old layout (every second line).
TEST_F(FrameFix, GirdersAndFloorPostsAModuleApart) {
  house();
  make();
  std::set<long long> lines;
  for (const auto& g : parts("floor_girder")) lines.insert(std::llround(g.cy()));
  EXPECT_EQ(lines, (std::set<long long>{std::llround(M), std::llround(2 * M), std::llround(3 * M)}));
  const auto posts = parts("floor_post", true);
  ASSERT_FALSE(posts.empty());
  for (const long long y : lines) {
    std::vector<double> at{0, 3 * M, 6 * M};  // the sills under it: the outline's and the interior wall X4's
    for (const auto& p : posts)
      if (std::abs(p.cy() - y) < 1) at.push_back(p.cx());
    std::sort(at.begin(), at.end());
    for (std::size_t k = 0; k + 1 < at.size(); ++k) EXPECT_LE(at[k + 1] - at[k], M + 1) << "girder at y " << y;
  }
  // the 1階床伏図 and the 基礎・土台伏図 mark them
  for (const char* preset : {"first_floor", "foundation"}) {
    const auto spec = draw::framingView(m.document(), preset, "", false, {});
    ASSERT_TRUE(spec) << spec.error();
    const auto view = draw::makeView(m.document(), *spec);
    ASSERT_TRUE(view) << view.error();
    EXPECT_TRUE(view->symbols.count("floor_post")) << preset;
  }
  // the old layout, when asked
  std::string frame;
  for (const auto& o : m.document().objects())
    if (o.parent.empty() && o.isContainer() && o.name.find("木造架構") != std::string::npos) frame = o.id;
  ASSERT_FALSE(frame.empty());
  make({{"from_walls", true}, {"replace", frame}, {"on_modified", "preserve"}, {"inputs", {{"girder_spacing", "two_modules"}}}});
  lines.clear();
  for (const auto& g : parts("floor_girder")) lines.insert(std::llround(g.cy()));
  EXPECT_EQ(lines, (std::set<long long>{std::llround(M), std::llround(3 * M)}));
}

// D-3: the interior walls have columns at their ends, crossings and beside their openings, no farther apart than 1,820,
// and studs between: the first storey's X4 (with its door) and the second storey's Y3.
TEST_F(FrameFix, InteriorWallsHaveColumnsAndStuds) {
  house();
  openings();
  make();
  const auto uprights = [&](bool alongX, double c, double z) {
    std::vector<double> at;
    for (const auto& p : parts())
      if ((p.kind == "column" || p.kind == "through_column") && std::abs((alongX ? p.cy() : p.cx()) - c) < 1 && p.z0 < z && p.z1 > z)
        at.push_back(alongX ? p.cx() : p.cy());
    std::sort(at.begin(), at.end());
    return at;
  };
  // X4 on the first storey: 0 .. 4M; the door (y 520 .. 1,300) between its posts
  const auto a = uprights(false, 3 * M, FL1 + 1000);
  ASSERT_GE(a.size(), 4u);
  EXPECT_NEAR(a.front(), 0, 1);
  EXPECT_NEAR(a.back(), 4 * M, 1);
  for (std::size_t k = 0; k + 1 < a.size(); ++k)
    if (!(a[k] < 1 * M && a[k + 1] > 1 * M)) EXPECT_LE(a[k + 1] - a[k], 2 * M + 1) << json(a).dump();  // (the door's span apart)
  // Y3 on the second storey: 0 .. 6M
  const auto b = uprights(true, 2 * M, FL2 + 1000);
  ASSERT_GE(b.size(), 4u);
  for (std::size_t k = 0; k + 1 < b.size(); ++k) EXPECT_LE(b[k + 1] - b[k], 2 * M + 1) << json(b).dump();
  // studs in both
  int studsX4 = 0, studsY3 = 0;
  for (const auto& s : parts("stud")) {
    studsX4 += std::abs(s.cx() - 3 * M) < 1 && s.z0 < FL2;
    studsY3 += std::abs(s.cy() - 2 * M) < 1 && s.z0 > FL2 - 100;
  }
  EXPECT_GT(studsX4, 0);
  EXPECT_GT(studsY3, 0);
}

// D-4: under a 登り梁 roof the second storey's interior wall under the 棟木 gets a 頭つなぎ at the 桁's height, cut at the
// 棟持ち柱 rising through it: a brace in that wall runs from the floor beam to the 頭つなぎ (not up to the 棟木), the
// studs reach it, every 束 stands on a 横架材, and nothing clashes.
TEST_F(FrameFix, AHeadTieUnderASlopedBeamRoof) {
  house();
  json args = {{"from_walls", true}, {"inputs", {{"roof_framing", "noboribari"},
                                                 {"braces", json::array({{{"storey", 2}, {"from", {1, 2}}, {"to", {2, 2}}}})}}}};
  json made = make(args);
  for (const auto& z : made.value("noboribari", json::array()))
    if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) ok("change_roof", z.at("roof_adjust").at("change_roof"));
  args["replace"] = made.at("frame");
  args["on_modified"] = "preserve";
  made = make(args);
  ASSERT_FALSE(made.value("head_ties", json::array()).empty()) << made.value("warnings", json()).dump().substr(0, 2000);
  double tieZ0 = 0, tieZ1 = 0;
  int ties = 0;
  for (const auto& p : parts("roof_beam"))
    if (object(p).attributes.count("head_tie")) {
      ++ties;
      EXPECT_NEAR(p.cy(), 2 * M, 1) << p.key;
      tieZ0 = p.z0, tieZ1 = p.z1;
    }
  if (ties == 0)
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.at("frame_key").rfind("head_tie", 0) == 0)
        ADD_FAILURE() << o.attributes.at("frame_key") << " kind " << o.attributes.at("kind") << " " << o.attributes.count("head_tie");
  ASSERT_GT(ties, 0) << made.at("head_ties").dump();
  // the 桁's top
  double eaveTop = 0;
  for (const auto& e : parts("eave_beam")) eaveTop = std::max(eaveTop, e.z1);
  EXPECT_NEAR(tieZ1, eaveTop, 1);
  // the brace: its head at the 頭つなぎ's underside
  bool brace = false;
  for (const auto& b : parts("brace"))
    if (std::abs(b.cy() - 2 * M) < 60 && b.z0 > FL2 - 500) {
      brace = true;
      EXPECT_LE(b.z1, tieZ0 + 30) << b.key << " reaches past the 頭つなぎ";
    }
  EXPECT_TRUE(brace);
  // no stud of that wall told headless
  for (const auto& n : made.at("interior_studs").value("no_head", json::array())) EXPECT_NE(n.value("storey", 0), 2) << n.dump();
  // every 束 stands on a 横架材
  for (const auto& post : parts("roof_post")) {
    bool on = false;
    for (const auto& q : parts())
      if ((q.kind == "eave_beam" || q.kind == "roof_beam" || q.kind == "rim_beam" || q.kind == "floor_beam") &&
          post.cx() > q.x0 - 1 && post.cx() < q.x1 + 1 && post.cy() > q.y0 - 1 && post.cy() < q.y1 + 1 && std::abs(q.z1 - post.z0) < 2)
        on = true;
    EXPECT_TRUE(on) << post.key;
  }
  EXPECT_EQ(fails({"COM-01", "BRC-01"}), 0) << failText();
}
