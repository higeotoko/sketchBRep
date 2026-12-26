// Lane sameid1 (docs/lanes/sameid1.md): a timber frame made again on other grid lines keeps each part's id on the part standing
// where it stood, with what a saved selection or a follower names by it.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "../src/core/src/FrameSameParts.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

namespace {
using nlohmann::json;
using sbr::doc::Object;
constexpr double M = 910;

struct Part {
  std::string kind, key;
  std::array<double, 6> box{};
  double x() const { return (box[0] + box[3]) / 2; }
  double y() const { return (box[1] + box[4]) / 2; }
};
using Parts = std::map<std::string, Part>;

struct SameId : testing::Test {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  std::string frame;
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json apply(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  std::string saved() const { return sbr::doc::serializeDocument(m.document()); }
  json make(json args) {
    const json r = apply("generate_frame", args);
    frame = r.at("frame");
    return r;
  }
  json again(json inputs = json::object()) { return make({{"replace", frame}, {"inputs", inputs}}); }
  json fromWalls() {
    json args = {{"from_walls", true}};
    if (!frame.empty()) args["replace"] = frame;
    return make(args);
  }
  std::vector<std::string> outer;
  // The house of the finding: 7,280 x 5,460, its west wall at `west`.
  void walls(double west = 0) {
    if (!outer.empty()) ok("delete", {{"ids", outer}});
    outer = ok("create_wall", {{"points", {{west, 0}, {west, 6 * M}, {8 * M, 6 * M}, {8 * M, 0}, {west, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}})
                .at("ids")
                .get<std::vector<std::string>>();
  }
  std::string partition(double x) {
    return ok("create_wall", {{"points", {{x, 0}, {x, 6 * M}}}, {"type", "interior_board"}, {"height", 2700}, {"base", 600}}).at("ids").at(0);
  }
  Parts parts() const {
    Parts out;
    for (const auto& id : m.document().subtree(frame)) {
      const Object* o = m.document().find(id);
      const auto key = o->attributes.find("frame_key");
      if (key == o->attributes.end() || key->second.rfind("grid/", 0) == 0) continue;
      Part p;
      p.key = key->second;
      if (const auto k = o->attributes.find("kind"); k != o->attributes.end()) p.kind = k->second;
      const auto b = m.document().worldBounds(*o);
      if (b.IsVoid()) continue;
      b.Get(p.box[0], p.box[1], p.box[2], p.box[3], p.box[4], p.box[5]);
      out[id] = p;
    }
    return out;
  }
  static bool post(const Part& p) { return p.kind == "column" || p.kind == "through_column" || p.kind == "floor_post" || p.kind == "stud"; }
  // Every part with an id it had stands where that one stood (seen through `at`), and as many have one as can.
  void onTheirPlaces(const Parts& was, const Parts& now, double leastKept, const std::function<double(double)>& at = [](double x) { return x; }) {
    int kept = 0, posts = 0, there = 0;
    for (const auto& [id, p] : now) {
      const auto it = was.find(id);
      if (it == was.end()) continue;
      ++kept;
      const Part& q = it->second;
      EXPECT_EQ(p.kind, q.kind);
      if (post(p)) {
        EXPECT_NEAR(p.x(), at(q.x()), 155) << p.key;
        EXPECT_NEAR(p.y(), q.y(), 155) << p.key;
      } else {  // a member: over where it was (between two lines, one of them moved, up to that much aside)
        const double x0 = std::max(p.box[0], at(q.box[0])), x1 = std::min(p.box[3], at(q.box[3])), y0 = std::max(p.box[1], q.box[1]), y1 = std::min(p.box[4], q.box[4]);
        EXPECT_GT(x1 - x0, -105) << p.key << " was " << q.key;
        EXPECT_GT(y1 - y0, -5) << p.key << " was " << q.key;
      }
    }
    // the posts that stand where one stood are that one
    for (const auto& [id, q] : was) {
      if (q.kind != "column") continue;
      for (const auto& [other, p] : now)
        if (p.kind == "column" && std::abs(p.x() - at(q.x())) < 1 && std::abs(p.y() - q.y()) < 1 && std::abs(p.box[2] - q.box[2]) < 1) ++posts, there += id == other;
    }
    EXPECT_EQ(there, posts);
    EXPECT_GT(posts, 4);
    EXPECT_GE(kept, leastKept * static_cast<double>(was.size())) << kept << " of " << was.size() << ", now " << now.size();
  }
  std::string columnAt(double x, double y) {
    for (const auto& [id, p] : parts())
      if ((p.kind == "column" || p.kind == "through_column") && std::abs(p.x() - x) < 2 && std::abs(p.y() - y) < 2) return id;
    ADD_FAILURE() << "no column at " << x << "," << y;
    return {};
  }
  std::string box(double x, double y, const char* name = nullptr) {
    const std::string id = ok("create_box", {{"origin", {x, y, 1500}}, {"width", 100}, {"depth", 100}, {"height", 100}}).at("id");
    if (name) ok("rename", {{"id", id}, {"name", name}});
    return id;
  }
  double left(const std::string& id) const {
    double a, b, c, d, e, f;
    m.document().worldBounds(*m.document().find(id)).Get(a, b, c, d, e, f);
    return a;
  }
  // One undo gives the bytes before; redo the ones after.
  void oneUndo(const std::string& before) {
    const std::string after = saved();
    ASSERT_TRUE(m.undo());
    EXPECT_EQ(saved(), before);
    ASSERT_TRUE(m.redo());
    EXPECT_EQ(saved(), after);
  }
};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}  // namespace

// The lines alone: added, taken away, moved, all of another pitch.
TEST(SameId1Lines, WhichLineIsWhich) {
  using sbr::construction::axisMoves;
  auto m = axisMoves({0, 910, 1820}, {0, 500, 910, 1820});
  EXPECT_EQ(m.to, (std::vector<int>{0, 2, 3}));
  EXPECT_FALSE(m.moved);
  EXPECT_FALSE(m.sameLines());
  m = axisMoves({0, 910, 1820}, {-910, 0, 910, 1820});
  EXPECT_EQ(m.to, (std::vector<int>{1, 2, 3}));
  m = axisMoves({0, 910, 1820}, {0, 1820});
  EXPECT_EQ(m.to, (std::vector<int>{0, -1, 1}));
  m = axisMoves({0, 910, 1820}, {0, 1000, 1820});
  EXPECT_EQ(m.to, (std::vector<int>{0, 1, 2}));
  EXPECT_TRUE(m.moved && m.sameLines());
  EXPECT_NEAR(m.at(910), 1000, 1e-9);
  EXPECT_NEAR(m.at(455), 500, 1e-9);
  EXPECT_NEAR(m.at(1820), 1820, 1e-9);
  m = axisMoves({0, 910, 1820}, {0, 1000, 2000});
  EXPECT_EQ(m.to, (std::vector<int>{0, 1, 2}));
  EXPECT_NEAR(m.at(1865), 2045, 1e-9);
}

TEST_F(SameId, APartitionAddedBetweenTheLines) {
  walls();
  fromWalls();
  const Parts was = parts();
  ASSERT_GT(was.size(), 100u);
  const std::string east = columnAt(8 * M, 0), thing = box(8 * M + 60, 200);
  ok("save_selection", {{"name", "東の隅の柱"}, {"ids", {east}}});
  ok("set_follow", {{"ids", {thing}}, {"host", east}});
  const double stood = left(thing);
  const std::string wall = partition(2275);
  const std::string before = saved();
  const json r = fromWalls();
  onTheirPlaces(was, parts(), 0.8);
  EXPECT_EQ(columnAt(8 * M, 0), east);
  EXPECT_EQ(left(thing), stood);
  EXPECT_TRUE(r.at("let_go").empty()) << r.at("let_go").dump();
  EXPECT_GT(r.at("same_parts").at("new").get<int>(), 0);
  oneUndo(before);
  // The line taken away again: the parts there before still are the first ones, and what stood on it is told.
  const Parts with = parts();
  const std::string own = columnAt(2275, 0), sign = box(2275 + 60, 200, "札");
  ok("save_selection", {{"name", "間仕切りの柱"}, {"ids", {own, east}}});
  ok("set_follow", {{"ids", {sign}}, {"host", own}});
  ok("delete", {{"ids", {wall}}});
  const std::string second = saved();
  const json gone = fromWalls();
  onTheirPlaces(with, parts(), 0.8);
  EXPECT_EQ(columnAt(8 * M, 0), east);
  EXPECT_EQ(m.document().find(own), nullptr);
  const std::string told = gone.at("warnings").dump();
  EXPECT_TRUE(has(told, "「間仕切りの柱」の 1 個") && has(told, "「札」")) << told;
  EXPECT_FALSE(has(told, "東の隅の柱")) << told;
  EXPECT_EQ(gone.at("let_go").at("selections").at(0).at("parts"), 1);
  oneUndo(second);
}

TEST_F(SameId, TheWestWallSetOut) {
  walls();
  fromWalls();
  const Parts was = parts();
  const std::string east = columnAt(8 * M, 6 * M);
  ok("save_selection", {{"name", "東"}, {"ids", {east}}});
  walls(-M);
  const std::string before = saved();
  fromWalls();
  onTheirPlaces(was, parts(), 0.7);
  EXPECT_EQ(columnAt(8 * M, 6 * M), east);
  oneUndo(before);
}

// A line of the frame's own grid moved: the parts on it go with it, and what follows them.
TEST_F(SameId, ALineOfItsOwnMoved) {
  walls();
  std::string wall = partition(2275);
  fromWalls();
  const Parts was = parts();
  const std::string on = columnAt(2275, 0), east = columnAt(8 * M, 0), thing = box(2275 + 60, 200);
  ok("set_follow", {{"ids", {thing}}, {"host", on}});
  const double stood = left(thing);
  ok("move", {{"ids", {wall}}, {"vector", {100, 0, 0}}});
  const std::string before = saved();
  fromWalls();
  onTheirPlaces(was, parts(), 0.8, [](double x) { return std::abs(x - 2275) < 60 ? x + 100 : x; });
  EXPECT_EQ(columnAt(2375, 0), on);
  EXPECT_EQ(columnAt(8 * M, 0), east);
  EXPECT_NEAR(left(thing), stood + 100, 1e-6);
  oneUndo(before);
  // It still follows from there: made again as it is, it stays.
  fromWalls();
  EXPECT_NEAR(left(thing), stood + 100, 1e-6);
}

// A grid of the person's own: a line added, moved, taken away.
TEST_F(SameId, ThePersonsGrid) {
  const std::string grid = ok("create_grid", {{"x_spacings", {2 * M, 2 * M, 2 * M}}, {"y_spacings", {2 * M, 2 * M}}}).at("grid");
  make({{"inputs", {{"grid", grid}}}});
  const Parts was = parts();
  const std::string far = columnAt(6 * M, 0), third = columnAt(4 * M, 0), thing = box(6 * M + 60, 200);
  ok("set_follow", {{"ids", {thing}}, {"host", far}});
  const double stood = left(thing);
  const auto lines = [&] {
    json out = json::array();
    for (const auto& a : m.gridSpec(grid)->x) out.push_back({{"id", a.id}, {"name", a.name}, {"position", a.offset}});
    return out;
  };
  json now = lines();
  now.insert(now.begin() + 1, json{{"name", "X1a"}, {"position", M}});
  ok("set_grid", {{"grid", grid}, {"x", now}});
  again();
  onTheirPlaces(was, parts(), 0.6);
  EXPECT_EQ(columnAt(6 * M, 0), far);
  EXPECT_EQ(columnAt(4 * M, 0), third);
  // A brace in the bay X2-X3, then a line before it: in the same bay still. Its line taken away: left out, and told.
  again({{"braces", {{{"storey", 1}, {"from", {2, 0}}, {"to", {3, 0}}}}}});
  const auto brace = [&] {
    for (const auto& [id, p] : parts())
      if (p.kind == "brace") return p.x();
    return -1.0;
  };
  EXPECT_NEAR(brace(), 3 * M, 5);
  now = lines();
  now.insert(now.begin() + 1, json{{"name", "X1b"}, {"position", 455}});
  ok("set_grid", {{"grid", grid}, {"x", now}});
  again();
  EXPECT_NEAR(brace(), 3 * M, 5);
  now = lines();
  now.erase(1);
  ok("set_grid", {{"grid", grid}, {"x", now}});
  again();
  EXPECT_NEAR(brace(), 3 * M, 5);
  now = lines();
  now.back()["position"] = 6 * M + 455;
  ok("set_grid", {{"grid", grid}, {"x", now}});
  again();
  EXPECT_EQ(columnAt(6 * M + 455, 0), far);
  EXPECT_NEAR(left(thing), stood + 455, 1e-6);
  now = lines();
  now.erase(3);
  ok("set_grid", {{"grid", grid}, {"x", now}});
  const json less = again();
  EXPECT_EQ(columnAt(6 * M + 455, 0), far);
  EXPECT_EQ(m.document().find(third), nullptr);
  EXPECT_LT(brace(), 0);
  EXPECT_TRUE(has(less.at("warnings").dump(), "筋かい 1 か所")) << less.at("warnings").dump();
}

TEST_F(SameId, AnotherModule) {
  make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}});
  const Parts was = parts();
  const std::string far = columnAt(6 * M, 4 * M);
  const std::string before = saved();
  again({{"module", 1000}});
  EXPECT_EQ(columnAt(6000, 4000), far);
  int kept = 0;
  for (const auto& [id, p] : parts())
    if (const auto it = was.find(id); it != was.end()) {
      ++kept;
      EXPECT_EQ(p.kind, it->second.kind);
    }
  EXPECT_GT(kept, 0.7 * static_cast<double>(was.size()));
  oneUndo(before);
}

// What is kept by a part's key: a section chosen for one beam, a post's product.
TEST_F(SameId, WhatIsKeptByAPartsKey) {
  walls();
  fromWalls();
  const Parts was = parts();
  std::string beam, post;
  for (const auto& [id, p] : was) {
    if (p.kind == "roof_beam" && (beam.empty() || p.box[0] > was.at(beam).box[0])) beam = id;
    if (p.kind == "floor_post" && (post.empty() || p.x() > was.at(post).x())) post = id;
  }
  ASSERT_FALSE(beam.empty());
  apply("set_frame_member_sections", {{"members", {beam}}, {"section", "TIMBER-105x240"}});
  const auto deep = [&] {
    std::vector<std::string> out;
    for (const auto& [id, p] : parts())
      if (p.kind == "roof_beam" && std::abs(p.box[5] - p.box[2] - 240) < 1) out.push_back(id);
    return out;
  };
  const auto first = deep();
  ASSERT_FALSE(post.empty());
  ok("set_floor_post_products", {{"products", {{{"name", "A（架空）"}, {"adjust_min_mm", 300}, {"adjust_max_mm", 500}, {"source", "（架空）"}}}}});
  ok("set_floor_post_product", {{"ids", {post}}, {"product", "A（架空）"}});
  const std::string key = parts().at(post).key;
  const std::string end = [&] {
    for (const auto& [id, p] : parts())
      if (p.kind == "column_connection" && std::abs(p.x() - 8 * M) < 100 && std::abs(p.y()) < 100 && p.key.size() > 5 && p.key.substr(p.key.size() - 5) == "/foot") return id;
    return std::string();
  }();
  ASSERT_FALSE(end.empty());
  ok("set_column_joints", {{"items", {{{"key", parts().at(end).key}, {"mark", "(と)"}}}}});
  partition(2275);
  const std::string before = saved();
  fromWalls();
  EXPECT_EQ(deep(), first);
  EXPECT_NE(parts().at(post).key, key);
  const auto posts = m.floorPostProductsOf(m.document()).posts;
  ASSERT_EQ(posts.size(), 1u);
  EXPECT_EQ(posts.begin()->first, parts().at(post).key);
  const auto joints = m.columnJointsOf(m.document());
  ASSERT_EQ(joints.size(), 1u);
  EXPECT_EQ(joints.begin()->first, parts().at(end).key);
  oneUndo(before);
}

// A bearing wall put in before the line: it stays in its own wall.
TEST_F(SameId, ABearingWallStaysInItsWall) {
  walls();
  make({{"from_walls", true}, {"inputs", {{"braces", {{{"storey", 1}, {"from", {6, 0}}, {"to", {8, 0}}}}}}}});
  const auto braces = [&] {
    std::vector<std::array<int, 2>> out;
    for (const auto& [id, p] : parts())
      if (p.kind == "brace") out.push_back({static_cast<int>(std::lround(p.x())), static_cast<int>(std::lround(p.y()))});
    std::sort(out.begin(), out.end());
    return out;
  };
  const auto first = braces();
  ASSERT_FALSE(first.empty());
  const std::string wall = partition(2275);
  fromWalls();
  EXPECT_EQ(braces(), first);
  ok("delete", {{"ids", {wall}}});
  fromWalls();
  EXPECT_EQ(braces(), first);
  walls(-M);
  fromWalls();
  EXPECT_EQ(braces(), first);
}

// A foundation made from every sill picked one by one: a sill more has nothing under it.
TEST_F(SameId, ASillMoreThanTheFoundationHas) {
  walls();
  fromWalls();
  json sills = json::array();
  for (const auto& [id, p] : parts())
    if (p.kind == "sill") sills.push_back(id);
  const std::string plan = apply("generate_foundation", {{"inputs", {{"sources", sills}}}}).at("foundation");
  const auto status = [&] { return json::parse(*sbr::construction::checkFoundation(m.document(), json{{"foundation", plan}}.dump())).at("plans").at(0); };
  EXPECT_EQ(status().at("status"), "current");
  fromWalls();
  EXPECT_EQ(status().at("status"), "current");
  EXPECT_TRUE(sbr::construction::foundationSillsAdded(m.document()).empty());
  partition(2275);
  fromWalls();
  const json now = status();
  EXPECT_EQ(now.at("status"), "needs_regeneration");
  EXPECT_TRUE(has(now.at("reasons").dump(), "選びに入っていない土台が")) << now.at("reasons").dump();
  const auto added = sbr::construction::foundationSillsAdded(m.document());
  ASSERT_EQ(added.size(), 1u);
  EXPECT_EQ(now.at("added_sills").size(), added[0].sills.size());
  EXPECT_TRUE(has(ok("permit_checks", {{"stage", 8}}).dump(), "土台が増えました"));
  apply("generate_foundation", json::parse(added[0].args));
  EXPECT_EQ(status().at("status"), "current");
  EXPECT_TRUE(sbr::construction::foundationSillsAdded(m.document()).empty());
}

// Some sills left out on purpose: no word of them.
TEST_F(SameId, SillsLeftOutOnPurpose) {
  walls();
  fromWalls();
  std::string one;
  for (const auto& [id, p] : parts())
    if (p.kind == "sill") one = id;
  const std::string plan = apply("generate_foundation", {{"inputs", {{"sources", {one}}}}}).at("foundation");
  EXPECT_EQ(ok("check_foundation", {{"foundation", plan}}).at("plans").at(0).at("status"), "current");
  EXPECT_TRUE(sbr::construction::foundationSillsAdded(m.document()).empty());
}
