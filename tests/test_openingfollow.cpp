// Lane guide2 (docs/lanes/guide2.md, 3 回目): a window or a door moved, made wider, added or taken away takes the columns at
// its sides, its まぐさ, its 窓台 and the 間柱 along; the frame is not generated again; sizes, materials and hardware given by
// hand stay; a column that must not move stays, with why and what to do; one step of undo; the same through the AI's commands.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp.hxx>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/OpeningFollow.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct OpeningFollowTest : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  void house(const char* letter) { ASSERT_TRUE(m.load(std::string(SBR_SOURCE_DIR) + "/examples/example_" + letter + ".sbr")); }
  // Example H's window with posts of its own at both sides: 1200 wide in its bay of 1820, the frame made again. (As saved since lane
  // examplefix5 it is 1500 wide with the grid's columns for its sides; that house is AGridColumnThatWasTheSideGoesToTheEdge's.)
  void houseWithPosts() {
    house("h");
    const auto w = window();
    ASSERT_TRUE(m.setOpeningSize(w.host, {w.index}, 1200, std::nullopt));
    ObjectId frame;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
    const auto made = m.generateFrame(json{{"replace", frame}, {"inputs", json::object()}}.dump());
    ASSERT_TRUE(made) << made.error();
    m.takeFrameFollowed();
    for (const char* key : {"opening/13/post/0", "opening/13/post/1", "opening/13/head", "opening/13/sill", "column/4/0/2"}) ASSERT_TRUE(part(key)) << key;
  }
  json run(const std::string& command, const json& args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  const Object* part(const std::string& key) const {
    for (const auto& o : m.document().objects())
      if (const auto it = o.attributes.find("frame_key"); it != o.attributes.end() && it->second == key) return &o;
    return nullptr;
  }
  Bnd_Box box(const ObjectId& id) const { return m.document().worldBounds(*m.document().find(id)); }
  double x(const ObjectId& id) const { return (box(id).CornerMin().X() + box(id).CornerMax().X()) / 2; }
  double wide(const ObjectId& id) const { return box(id).CornerMax().X() - box(id).CornerMin().X(); }
  std::vector<OpeningRow> walls() const {
    std::vector<OpeningRow> out;
    for (const auto& r : openingSchedule(m.document()).rows)
      if (std::abs(r.normal.Z()) < 1e-6) out.push_back(r);
    return out;
  }
  // Example H: the window on the left of the second storey's south wall (the one the 15 minutes' guide moves), 1500 wide at
  // x 1070..2570, its posts opening/13/post/0 and /1.
  OpeningRow window() const {
    for (const auto& r : walls())
      if (r.mark == "AW4" && std::abs(r.center.Y()) < 200 && std::abs(r.center.X() - 1820) < 30) return r;
    ADD_FAILURE() << "the window of example H is not where it was";
    return {};
  }
  Status move(const OpeningRow& r, double by) { return m.moveOpening(r.host, r.index, gp_Vec(gp::DZ().Crossed(r.normal)) * by); }
  FollowPlan told() {
    const auto all = m.takeFrameFollowed();
    EXPECT_EQ(all.size(), 1u);
    return all.empty() ? FollowPlan{} : *all.front().plan;
  }
  std::string text() const { return serializeDocument(m.document()); }
  static bool says(const FollowPlan& p, const std::string& words) { return followWords(p).find(words) != std::string::npos; }
};
}  // namespace

TEST_F(OpeningFollowTest, TheWindowTakesItsFrameAlongInOneStep) {
  houseWithPosts();
  if (HasFatalFailure()) return;
  const auto w = window();
  const Object* left = part("opening/13/post/0");
  const Object* right = part("opening/13/post/1");
  const Object* head = part("opening/13/head");
  const Object* sill = part("opening/13/sill");
  ASSERT_TRUE(left && right && head && sill);
  const std::vector<ObjectId> ids{left->id, right->id, head->id, sill->id};
  std::map<ObjectId, double> was;
  for (const auto& id : ids) was[id] = x(id);
  const std::string before = text();
  const auto steps = m.history().undoCount();
  std::set<ObjectId> others;
  for (const auto& o : m.document().objects()) others.insert(o.id);

  ASSERT_TRUE(move(w, 455));
  for (const auto& id : ids) EXPECT_NEAR(x(id), was[id] + 455, 0.6) << id;  // the same things, moved
  const auto plan = told();
  EXPECT_TRUE(plan.stays.empty()) << followWords(plan);
  // Nothing was generated again: all but the few that went are the very things they were.
  std::size_t kept = 0;
  for (const auto& o : m.document().objects()) kept += others.count(o.id);
  EXPECT_LE(others.size() - kept, 12u);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  m.history().undo();
  EXPECT_EQ(text(), before);
  m.history().redo();
  EXPECT_NEAR(x(ids[0]), was[ids[0]] + 455, 0.6);
}

TEST_F(OpeningFollowTest, WhatIsMovedIsNoHandEditAndTheFrameMadeAgainIsTheSame) {
  house("h");
  // Lane roughopen1: the frame of the file was made with the timbers on the opening itself (内のり); made again first, by the
  // rule of now, so that what follows and what is made again are one rule's.
  const auto remake = [&] {
    ObjectId frame;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
    return m.generateFrame(json{{"replace", frame}, {"inputs", json::object()}}.dump());
  };
  const auto first = remake();
  ASSERT_TRUE(first) << first.error();
  ASSERT_TRUE(move(window(), 455));
  std::map<std::string, std::string> mine;
  const auto places = [&] {
    std::multiset<std::string> out;
    for (const auto& o : m.document().objects()) {
      const auto key = o.attributes.find("frame_key"), kind = o.attributes.find("kind");
      if (key == o.attributes.end() || kind == o.attributes.end() || o.shape.IsNull()) continue;
      if (!std::set<std::string>{"column", "through_column", "lintel", "window_sill", "stud", "brace"}.count(kind->second)) continue;
      const auto a = box(o.id).CornerMin(), b = box(o.id).CornerMax();
      char s[200];
      std::snprintf(s, sizeof s, "%s %.0f %.0f %.0f %.0f %.0f %.0f", kind->second.c_str(), a.X(), b.X(), a.Y(), b.Y(), a.Z(), b.Z());
      out.insert(s);
    }
    return out;
  };
  const auto followedPlaces = places();
  // (refused with "edited by hand" were a part moved here taken for one)
  const auto again = remake();
  ASSERT_TRUE(again) << again.error();
  EXPECT_EQ(places(), followedPlaces);
}

// Lane roughopen1: a column of the grid lines that was the window's side, 107.5 off its edge (1,500 in a bay of 1,820), goes along as
// the window's own post: 25 off the edge, not those 107.5; back on its grid line when the window comes back.
TEST_F(OpeningFollowTest, AGridColumnThatWasTheSideGoesToTheEdge) {
  house("h");
  ObjectId frame;
  for (const auto& o : m.document().objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
  ASSERT_TRUE(m.generateFrame(json{{"replace", frame}, {"inputs", json::object()}}.dump()));
  const auto w = window();
  ASSERT_NEAR(w.width, 1500, 0.1);
  // The nearest column's face on the right of a place on the window's wall, at the window's height.
  const auto face = [&](double from) {
    double best = 1e9;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "through_column") || o.shape.IsNull()) continue;
      const auto lo = box(o.id).CornerMin(), hi = box(o.id).CornerMax();
      if (std::abs((lo.Y() + hi.Y()) / 2) < 5 && lo.Z() < w.center.Z() && hi.Z() > w.center.Z() && lo.X() > from) best = std::min(best, lo.X());
    }
    return best;
  };
  const double grid = face(w.center.X());
  EXPECT_NEAR(grid, 2730 - 52.5, 0.6);
  ASSERT_TRUE(move(w, 455));
  EXPECT_NEAR(face(w.center.X() + 455), w.center.X() + 455 + 750 + 25, 0.6);
  ASSERT_TRUE(move(w, -455));
  EXPECT_NEAR(face(w.center.X()), grid, 0.6);
}

TEST_F(OpeningFollowTest, ThereAndBackIsWhereItWas) {
  houseWithPosts();
  if (HasFatalFailure()) return;
  const auto w = window();
  const ObjectId left = part("opening/13/post/0")->id, right = part("opening/13/post/1")->id;
  const double a = x(left), b = x(right);
  const auto parts = [&] {
    std::size_t n = 0;
    for (const auto& o : m.document().objects()) n += o.attributes.count("frame_key");
    return n;
  };
  const auto had = parts();
  ASSERT_TRUE(move(w, 455));
  EXPECT_FALSE(part("column/4/0/2"));
  ASSERT_TRUE(move(w, -455));
  EXPECT_EQ(parts(), had);
  EXPECT_NEAR(x(left), a, 0.01);
  EXPECT_NEAR(x(right), b, 0.01);
  EXPECT_TRUE(part("column/4/0/2")) << "the grid's column the window had swallowed stands again";
}

TEST_F(OpeningFollowTest, SizeMaterialAndHardwareGivenByHandStay) {
  houseWithPosts();
  if (HasFatalFailure()) return;
  const ObjectId left = part("opening/13/post/0")->id;
  run("change_member", {{"id", left}, {"catalog", "TIMBER-120x120"}});
  run("set_attribute", {{"ids", json::array({left})}, {"key", "timber_species"}, {"value", "ひのき"}});
  ASSERT_TRUE(part("opening/13/post/0/foot"));
  const ObjectId footId = part("opening/13/post/0/foot")->id;
  run("set_attribute", {{"ids", json::array({footId})}, {"key", "memo"}, {"value", "HD20"}});
  ASSERT_NEAR(wide(left), 120, 0.1);
  const double was = x(left);
  m.takeFrameFollowed();
  ASSERT_TRUE(move(window(), 455));
  EXPECT_NEAR(x(left), was + 455, 0.6);
  EXPECT_NEAR(wide(left), 120, 0.1);
  EXPECT_EQ(m.document().find(left)->attributes.at("timber_species"), "ひのき");
  ASSERT_TRUE(m.document().find(footId));
  EXPECT_NEAR(x(footId), was + 455, 1);
  EXPECT_EQ(m.document().find(footId)->attributes.at("memo"), "HD20");
  EXPECT_TRUE(told().stays.empty());
}

TEST_F(OpeningFollowTest, ALockedColumnStaysAndSaysWhy) {
  houseWithPosts();
  if (HasFatalFailure()) return;
  const ObjectId right = part("opening/13/post/1")->id;
  ASSERT_TRUE(m.setLocked({right}, true));
  const double was = x(right);
  ASSERT_TRUE(move(window(), 455));  // the window itself is never held back (docs/90 B-08)
  EXPECT_NEAR(x(right), was, 0.01);
  const auto plan = told();
  ASSERT_EQ(plan.stays.size(), 1u);
  EXPECT_EQ(plan.stays.front().id, right);
  EXPECT_TRUE(plan.stays.front().inTheWay);
  EXPECT_TRUE(says(plan, "ロックしてある柱")) << followWords(plan);
  EXPECT_FALSE(plan.proposals.empty());
}

TEST_F(OpeningFollowTest, ColumnsThatHoldTheHouseStayWithAProposalThatWorks) {
  house("h");
  int held = 0, tried = 0;
  for (const auto& r : walls()) {
    if (r.center.Z() < 3500 || held >= 3) continue;
    std::map<ObjectId, double> through;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "through_column") through[o.id] = x(o.id);
    if (!move(r, 455)) continue;
    ++tried;
    const auto all = m.takeFrameFollowed();
    int steps = 1;
    for (const auto& [id, at] : through) EXPECT_NEAR(x(id), at, 1e-6);
    if (!all.empty()) {
      const auto& plan = *all.front().plan;
      for (const auto& s : plan.stays) EXPECT_FALSE(s.reasons.empty()) << s.label;
      const bool blocked = std::any_of(plan.stays.begin(), plan.stays.end(), [](const FollowStay& s) { return s.inTheWay && !s.id.empty(); });
      if (blocked && plan.moveBy) {
        ++held;
        // As proposed, nothing is in the opening any more.
        for (const auto& now : walls())
          if (now.host == r.host && now.index == r.index) {
            ASSERT_TRUE(move(now, *plan.moveBy)) << r.hostName;
            ++steps;
            const auto next = m.takeFrameFollowed();
            if (!next.empty())
              for (const auto& s : next.front().plan->stays) EXPECT_FALSE(s.inTheWay) << r.hostName << ": " << s.label;
            break;
          }
      }
    }
    while (steps--) m.history().undo();
  }
  EXPECT_GE(tried, 3);
  EXPECT_GE(held, 2);
}

TEST_F(OpeningFollowTest, WiderNarrowerAndTakenAway) {
  houseWithPosts();
  if (HasFatalFailure()) return;
  auto w = window();
  const ObjectId left = part("opening/13/post/0")->id, right = part("opening/13/post/1")->id, head = part("opening/13/head")->id;
  const double a = x(left), b = x(right);
  const auto steps = m.history().undoCount();
  ASSERT_TRUE(m.setOpeningSize(w.host, {w.index}, w.width - 300, std::nullopt));
  EXPECT_NEAR(x(left), a + 150, 0.6);
  EXPECT_NEAR(x(right), b - 150, 0.6);
  EXPECT_LT(wide(head), 1200);
  ASSERT_TRUE(m.removeOpenings(w.host, {w.index}));
  EXPECT_FALSE(m.document().find(head));
  EXPECT_FALSE(part("opening/13/sill") && std::abs(x(part("opening/13/sill")->id) - 1820) < 700);
  // The next opening's parts go by its number now.
  EXPECT_TRUE(part("opening/13/head"));
  EXPECT_FALSE(part("opening/14/head"));
  while (m.history().undoCount() > steps) m.history().undo();
  EXPECT_NEAR(x(left), a, 1e-6);
  EXPECT_TRUE(part("opening/14/head"));
}

TEST_F(OpeningFollowTest, ANewWindowIsGivenItsFrame) {
  house("h");
  const auto w = window();
  ASSERT_TRUE(m.removeOpenings(w.host, {w.index}));
  m.takeFrameFollowed();
  const std::string before = text();
  const json r = run("place_openings", {{"host", w.host}, {"at", {1820, w.center.Y(), w.center.Z()}}, {"count", 1}, {"width", 1200}, {"height", 700}, {"sill", 1340}});
  ASSERT_TRUE(r.contains("frame_followed")) << r.dump().substr(0, 800);
  std::map<std::string, int> made;
  for (const auto& c : r["frame_followed"].value("added", json::array())) ++made[c.value("kind", "")];
  EXPECT_EQ(made["lintel"], 1) << r["frame_followed"].dump();
  EXPECT_EQ(made["window_sill"], 1);
  m.history().undo();
  EXPECT_EQ(text(), before);
}

TEST_F(OpeningFollowTest, TheSameThroughTheCommandAndNoneWhenAskedNot) {
  houseWithPosts();
  if (HasFatalFailure()) return;
  const auto w = window();
  const ObjectId left = part("opening/13/post/0")->id;
  const double was = x(left);
  const std::string before = text();
  const json args{{"host", w.host}, {"opening", w.index}, {"by", {455, 0, 0}}};
  const json r = run("move_opening", args);
  EXPECT_NEAR(x(left), was + 455, 0.6);
  ASSERT_TRUE(r.contains("frame_followed"));
  const json& f = r["frame_followed"];
  EXPECT_GE(f.value("moved", json::array()).size(), 4u) << f.dump();
  EXPECT_FALSE(f.value("text", "").empty());
  ASSERT_TRUE(f.contains("checks"));
  EXPECT_FALSE(f["checks"].value("text", "").empty()) << f["checks"].dump();
  m.history().undo();
  EXPECT_EQ(text(), before);
  // Left alone when asked, for that command alone.
  json still = args;
  still["frame_follows"] = false;
  EXPECT_FALSE(run("move_opening", still).contains("frame_followed"));
  EXPECT_NEAR(x(left), was, 1e-6);
  EXPECT_TRUE(m.frameFollows());
  m.history().undo();
  // A batch: one step, told once.
  const auto steps = m.history().undoCount();
  json half = args;
  half["by"] = {228, 0, 0};
  const json b = run("batch", {{"commands", json::array({json{{"command", "move_opening"}, {"args", half}}, json{{"command", "move_opening"}, {"args", half}}})}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_NEAR(x(left), was + 456, 0.6);
  EXPECT_TRUE(b.contains("frame_followed")) << b.dump().substr(0, 600);
  m.history().undo();
  EXPECT_EQ(text(), before);
}

namespace {
// Every window and door of a house, each moved, made wider and taken away: one step, and back as it was.
void everyOpening(OpeningFollowTest& t, Modeler& m, const std::vector<OpeningRow>& rows, std::size_t every) {
  std::size_t followed = 0, n = 0;
  const std::string before = serializeDocument(m.document());
  for (const auto& r : rows) {
    if (n++ % every) continue;
    for (const int what : {0, 1, 2}) {
      const auto steps = m.history().undoCount();
      const Status s = what == 0   ? m.moveOpening(r.host, r.index, gp_Vec(gp::DZ().Crossed(r.normal)) * 227.5)
                       : what == 1 ? m.setOpeningSize(r.host, {r.index}, r.width - 100, std::nullopt)
                                   : m.removeOpenings(r.host, {r.index});
      if (!s) continue;
      for (const auto& f : m.takeFrameFollowed()) {
        ++followed;
        for (const auto& stay : f.plan->stays) EXPECT_FALSE(stay.reasons.empty()) << r.hostName;
      }
      EXPECT_EQ(m.history().undoCount(), steps + 1) << r.hostName << " " << what;
      m.history().undo();
      EXPECT_TRUE(serializeDocument(m.document()) == before) << r.hostName << " " << what;
    }
  }
  EXPECT_GE(followed, 6u);
  (void)t;
}
}  // namespace

TEST_F(OpeningFollowTest, ExampleE) {
  house("e");
  everyOpening(*this, m, walls(), 2);
}
TEST_F(OpeningFollowTest, ExampleK) {
  house("k");
  everyOpening(*this, m, walls(), 4);
}
TEST_F(OpeningFollowTest, ExampleH) {
  house("h");
  everyOpening(*this, m, walls(), 4);
}
