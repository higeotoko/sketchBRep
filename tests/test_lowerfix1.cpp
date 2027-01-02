// Lane lowerfix1 (docs/lanes/lowerfix1.md): what a review of lane upperfloor1 found: the ceiling's board that went up as much as the
// floor went down, a lowered floor left in the frame when its room was deleted, posts in the lowered beams, a frame changed by hand,
// and the ends with nothing under them. Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct LowerFix1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl1 = 0, fl2 = 0;
  std::string frame, slab, below, hall, wet;
  json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"stock_length", 12000}};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  // 8 x 6 bays, two storeys. Upstairs a small room in the corner X6..X8 / Y0..Y2, the rest one room.
  void house() {
    const json f = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = f.at("frame");
    for (const auto& l : m.levels()) {
      if (l.id == f.at("levels").at("first_fl")) fl1 = l.elevation;
      if (l.id == f.at("levels").at("second_fl")) fl2 = l.elevation;
    }
    ASSERT_GT(fl2, fl1 + 2000);
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2500}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2500}, {"base", fl2}});
    ok("create_wall", {{"points", json::array({{6 * M, 0}, {6 * M, 2 * M}, {8 * M, 2 * M}})}, {"type", "interior_board"}, {"height", 2400}, {"base", fl2}});
    slab = ok("create_slab", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"top", fl2}, {"thickness", 24}}).at("id");
    below = ok("create_room", {{"at", {M, M}}, {"base", fl1}, {"name", "BELOW"}}).at("id");
    ok("set_room_finish", {{"id", below}, {"ceiling_height", 2400}});
    hall = ok("create_room", {{"at", {M, M}}, {"base", fl2}, {"name", "WIDE"}}).at("id");
    ok("set_room_finish", {{"id", hall}, {"ceiling_height", 2400}});
    wet = ok("create_room", {{"at", {7 * M, M}}, {"base", fl2}, {"name", "WET"}}).at("id");
    ok("set_room_finish", {{"id", wet}, {"ceiling_height", 2200}});
  }
  std::string of(const Object& o, const std::string& key) const {
    if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
    const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
    const auto* def = instance ? m.document().findDefinition(instance->definitionId) : nullptr;
    if (!def || def->objects.size() != 1) return {};
    const auto it = def->objects[0].attributes.find(key);
    return it == def->objects[0].attributes.end() ? std::string() : it->second;
  }
  std::array<double, 6> box(const Object& o) const {
    std::array<double, 6> a{};
    m.document().worldBounds(o).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  // Every timber and floor: frame key (or name) and its box, for "the same as before".
  std::map<std::string, std::array<long, 6>> shapes() const {
    std::map<std::string, std::array<long, 6>> out;
    int n = 0;
    for (const Object& o : m.document().objects()) {
      if (o.isContainer() || o.shape.IsNull()) continue;
      const auto b = box(o);
      std::array<long, 6> r{};
      for (int i = 0; i < 6; ++i) r[i] = std::lround(b[i]);
      const std::string key = of(o, "frame_key");
      out[key.empty() ? o.name + "#" + std::to_string(++n) : key] = r;
    }
    return out;
  }
  std::vector<const Object*> own(const std::string& kind) const {
    std::vector<const Object*> out;
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && of(o, "lowered_floor_room") == wet && (kind.empty() || of(o, "kind") == kind)) out.push_back(&o);
    return out;
  }
  json row() {
    const json all = ok("lowered_floors");
    for (const auto& e : all.at("lowered_floors"))
      if (e.at("room") == wet) return e;
    return json::object();
  }
  static std::string status(const json& row, const std::string& item) {
    for (const auto& c : row.at("checks"))
      if (c.at("item") == item) return c.at("status");
    return {};
  }
  std::vector<double> boards(const std::string& room) const {
    std::vector<double> out;
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && of(o, "kind") == "ceiling" && of(o, "room") == room) out.push_back(box(o)[2]);
    return out;
  }
  static bool noted(const json& result, const std::string& part) {
    for (const auto& n : result.at("notes"))
      if (n.is_string() && has(n.get<std::string>(), part)) return true;
    return false;
  }
  // The posts and studs of the storey below whose heads lie in a lowered beam.
  int bitten() const {
    int n = 0;
    for (const Object& o : m.document().objects()) {
      const std::string kind = o.isContainer() ? "" : of(o, "kind");
      if (kind != "column" && kind != "stud") continue;
      const auto c = box(o);
      if (c[2] > fl2 - 1500) continue;
      for (const Object* b : own("floor_beam")) {
        const auto g = box(*b);
        if (std::min(c[3], g[3]) - std::max(c[0], g[0]) > 1 && std::min(c[4], g[4]) - std::max(c[1], g[1]) > 1 && c[5] > g[2] + 1) {
          ++n;
          break;
        }
      }
    }
    return n;
  }
  void changeAColumn() {
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && of(o, "frame_key") == "column/3/6/1") {
        Modeler::MemberChange change;
        change.width = 137;
        changed = o.id;
        const auto done = m.changeMember(changed, change);
        ASSERT_TRUE(done) << done.error();
        return;
      }
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && of(o, "kind") == "through_column") {
        Modeler::MemberChange change;
        change.width = 137;
        changed = o.id;
        const auto done = m.changeMember(changed, change);
        ASSERT_TRUE(done) << done.error();
        return;
      }
    FAIL() << "no column";
  }
  std::string changed;
};
}  // namespace

// One height for the board, the finish table and the 展開図: the ceiling kept stays where it was, the ceiling height kept takes it
// down with the floor, and the words say which.
TEST_F(LowerFix1, TheCeilingsBoardIsWhereTheTablesSay) {
  house();
  ok("make_ceilings");
  ASSERT_EQ(boards(wet).size(), 1u);
  EXPECT_NEAR(boards(wet)[0], fl2 + 2200, 0.1);
  const double other = boards(hall).at(0);
  json r = ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  EXPECT_NEAR(boards(wet).at(0), fl2 + 2200, 0.1);  // (it went up to fl2 + 2300)
  EXPECT_NEAR(roomFinishOf(*m.document().find(wet)).ceilingHeight, 2300, 1e-6);
  EXPECT_TRUE(noted(r, "天井はそのままの高さ")) << r.at("notes").dump();
  ok("make_ceilings", {{"rooms", {wet}}});  // made again: the same
  EXPECT_NEAR(boards(wet).at(0), fl2 + 2200, 0.1);
  r = ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}, {"keep_ceiling", false}});
  EXPECT_NEAR(roomFinishOf(*m.document().find(wet)).ceilingHeight, 2200, 1e-6);
  EXPECT_NEAR(boards(wet).at(0), fl2 + 2100, 0.1);
  EXPECT_TRUE(noted(r, "天井の板も下げました")) << r.at("notes").dump();
  ok("restore_floor", {{"room", wet}});
  EXPECT_NEAR(boards(wet).at(0), fl2 + 2200, 0.1);
  EXPECT_NEAR(boards(hall).at(0), other, 0.1);
}

// The first storey's too, and the 展開図 measures the same height.
TEST_F(LowerFix1, TheFirstStoreysCeilingToo) {
  house();
  ok("make_ceilings");
  ok("lower_floor", {{"room", below}, {"drop", 60}});
  EXPECT_NEAR(boards(below).at(0), fl1 + 2400, 0.1);
  EXPECT_NEAR(roomFinishOf(*m.document().find(below)).ceilingHeight, 2460, 1e-6);
}

// The room deleted, its floor stays let down in the frame: told, and put back from there.
TEST_F(LowerFix1, AFloorWhoseRoomIsGoneIsToldAndPutBack) {
  house();
  const auto was = shapes();
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  EXPECT_FALSE(row().contains("room_gone"));
  ok("delete", {{"ids", {wet}}});
  const json now = row();
  ASSERT_TRUE(now.contains("room_gone")) << ok("lowered_floors").dump(1);
  EXPECT_EQ(now.at("name"), "WET");
  EXPECT_EQ(now.at("method"), "beams");
  EXPECT_NEAR(now.at("drop").get<double>(), 100, 1e-6);
  ASSERT_FALSE(now.at("problems").empty());
  EXPECT_TRUE(has(now.at("problems")[0].get<std::string>(), "restore_floor")) << now.dump(1);
  // A room made there again is not let down over it.
  const std::string again = ok("create_room", {{"at", {7 * M, M}}, {"base", fl2}, {"name", "AGAIN"}}).at("id");
  const json refused = run("lower_floor", {{"room", again}, {"drop", 100}, {"method", "beams"}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_TRUE(has(refused.value("error", std::string()), "消えた室")) << refused.dump();
  const auto steps = m.history().undoCount();
  ok("restore_floor", {{"room", wet}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_TRUE(ok("lowered_floors").at("lowered_floors").empty());
  const auto now2 = shapes();
  for (const auto& [key, b] : was)
    if (key.find('#') == std::string::npos) {
      ASSERT_TRUE(now2.count(key)) << key;
      EXPECT_EQ(now2.at(key), b) << key;
    }
  ok("lower_floor", {{"room", again}, {"drop", 100}, {"method", "beams"}});
}

TEST_F(LowerFix1, AFirstStoreysFloorWhoseRoomIsGoneToo) {
  house();
  ok("lower_floor", {{"room", below}, {"drop", 60}});
  ok("delete", {{"ids", {below}}});
  const json all = ok("lowered_floors").at("lowered_floors");
  ASSERT_EQ(all.size(), 1u) << all.dump(1);
  EXPECT_EQ(all[0].at("room"), below);
  EXPECT_EQ(all[0].value("room_gone", false), true);
  EXPECT_FALSE(all[0].contains("method"));
  ok("restore_floor", {{"room", below}});
  EXPECT_TRUE(ok("lowered_floors").at("lowered_floors").empty());
}

// No post of the storey below lies in a lowered beam without a word: shorter, or told among 納まらない所.
TEST_F(LowerFix1, ThePostsBelowEndUnderTheLoweredBeams) {
  house();
  for (const double drop : {60.0, 150.0, 300.0}) {
    ok("lower_floor", {{"room", wet}, {"drop", drop}, {"method", "beams"}});
    const auto told = upperFloorMisfits(m.document());
    const bool said = std::any_of(told.begin(), told.end(), [](const UpperFloorMisfit& w) { return w.kind == "lowered_floor_column"; });
    EXPECT_EQ(bitten() > 0, said) << drop << " " << bitten();
  }
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "beams"}});
  EXPECT_EQ(bitten(), 0);
  EXPECT_TRUE(noted(r, "1 階の柱・間柱")) << r.at("notes").dump();  // and how many were made shorter
}

// A wall of the storey below under a floor hung between the beams: its studs' heads have no beam any more, and it is told; with the
// beams let down they have one.
TEST_F(LowerFix1, TheStudsUnderAHungFloorAreTold) {
  house();
  ok("create_wall", {{"points", json::array({{6 * M, M}, {8 * M, M}})}, {"type", "interior_board"}, {"height", fl2 - fl1}, {"base", fl1}});
  ok("create_wall", {{"points", json::array({{6 * M, 0}, {6 * M, 2 * M}})}, {"type", "interior_board"}, {"height", fl2 - fl1}, {"base", fl1}});
  ok("generate_frame", {{"replace", frame}, {"from_walls", true}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto told = [&] {
    for (const auto& w : upperFloorMisfits(m.document()))
      if (w.kind == "lowered_floor_wall" && has(w.text, "間柱")) return true;
    return false;
  };
  const json hung = run("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "hung"}});
  if (hung.value("ok", false)) {
    EXPECT_TRUE(told());
    ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "beams"}});
  } else {
    EXPECT_TRUE(has(hung.value("error", std::string()), "梁を下げる")) << hung.dump();
    ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "beams"}});
  }
  EXPECT_FALSE(told());
}

// Codereview11, 3 (例題K's toilet upstairs): a fixture a person moved after the floor went down is not lifted into the air by the
// next change: only those on the lowered floor in the room go up and down, the others stay and are told by name.
TEST_F(LowerFix1, AFixtureMovedByHandIsLeftAndTold) {
  house();
  const auto products = fixtureProductsOf("toilet");
  ASSERT_FALSE(products.empty());
  const std::string wc = ok("place_fixture", {{"product", products.front()->id}, {"position", {7 * M, M, fl2}}}).at("id");
  const auto z = [&] { return fixturesIn(m.document()).at(0).position.Z(); };
  const std::string name = m.document().find(wc)->name;
  // 1: put back at the FL in the room, then the floor let down further, then restored.
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  ASSERT_NEAR(z(), fl2 - 100, 1e-6);
  ASSERT_TRUE(m.move({wc}, gp_Vec(0, 0, 100)));
  json r = ok("lower_floor", {{"room", wet}, {"drop", 120}, {"method", "beams"}});
  EXPECT_NEAR(z(), fl2, 1e-6);  // (it was fl2 + 100)
  EXPECT_TRUE(r.at("fixtures_moved").empty());
  EXPECT_TRUE(noted(r, "「" + name + "」")) << r.at("notes").dump();
  r = ok("restore_floor", {{"room", wet}});
  EXPECT_NEAR(z(), fl2, 1e-6);
  EXPECT_TRUE(noted(r, "「" + name + "」")) << r.at("notes").dump();
  // 2: taken out of the room at the FL, then restored.
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  ASSERT_NEAR(z(), fl2 - 100, 1e-6);
  ASSERT_TRUE(m.move({wc}, gp_Vec(-3 * M, 2 * M, 100)));
  r = ok("restore_floor", {{"room", wet}});
  EXPECT_NEAR(z(), fl2, 1e-6);  // (it was fl2 + 100)
  EXPECT_TRUE(noted(r, "「" + name + "」")) << r.at("notes").dump();
  // Moved along the lowered floor it still goes with it, with no word.
  ASSERT_TRUE(m.move({wc}, gp_Vec(3 * M, -2 * M, 0)));
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  ASSERT_TRUE(m.move({wc}, gp_Vec(100, 0, 0)));
  r = ok("lower_floor", {{"room", wet}, {"drop", 60}});
  EXPECT_NEAR(z(), fl2 - 60, 1e-6);
  EXPECT_FALSE(r.contains("fixtures_left"));
  r = ok("restore_floor", {{"room", wet}});
  EXPECT_NEAR(z(), fl2, 1e-6);
  EXPECT_FALSE(r.contains("fixtures_left"));
}

// A part of the frame changed by hand: asked first, then kept.
TEST_F(LowerFix1, AFrameChangedByHandIsAskedThenKept) {
  house();
  changeAColumn();
  const auto was = shapes();
  for (const json& a : {json{{"room", wet}, {"drop", 100}, {"method", "beams"}}, json{{"room", wet}, {"drop", 100}}}) {
    const json r = run("lower_floor", a);
    EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 500);
    EXPECT_TRUE(has(r.value("error", std::string()), "requires_decision")) << r.dump().substr(0, 500);
    EXPECT_EQ(shapes(), was);
  }
  EXPECT_FALSE(run("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}, {"on_modified", "sometimes"}}).value("ok", true));
  EXPECT_EQ(ok("lower_floor", {{"room", wet}, {"drop", 100}, {"on_modified", "preserve"}}).at("status"), "needs_input");
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}, {"on_modified", "preserve"}});
  ASSERT_NE(m.document().find(changed), nullptr);
  EXPECT_FALSE(own("floor_beam").empty());
  EXPECT_FALSE(run("restore_floor", {{"room", wet}}).value("ok", true));
  ok("restore_floor", {{"room", wet}, {"on_modified", "preserve"}});
  ASSERT_NE(m.document().find(changed), nullptr);
  EXPECT_TRUE(own("floor_beam").empty());
}

// The room made a 吹抜け after: the frame is made again without the lowered floor, and it is told.
TEST_F(LowerFix1, ALoweredRoomMadeAVoid) {
  house();
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  const json hole = json::array({{{"storey", 2}, {"x", {6, 8}}, {"y", {0, 2}}}});
  const json made = ok("generate_frame", {{"replace", frame}, {"inputs", {{"floor_openings", hole}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_TRUE(has(made.dump(), "吹抜け")) << made.dump().substr(0, 1500);
  EXPECT_TRUE(own("floor_beam").empty());
  const json now = row();
  ASSERT_FALSE(now.at("problems").empty());
  EXPECT_TRUE(has(now.at("problems").dump(), "吹抜け")) << now.dump(1);
  ok("restore_floor", {{"room", wet}});
  EXPECT_TRUE(ok("lowered_floors").at("lowered_floors").empty());
  // Open in part: still refused.
  ok("undo");
  const json part = json::array({{{"storey", 2}, {"x", {6, 8}}, {"y", {0, 1}}}});
  EXPECT_FALSE(run("generate_frame", {{"replace", frame}, {"inputs", {{"floor_openings", part}}}, {"preview", false}, {"expected_revision", m.history().revision()}})
                   .value("ok", true));
}
