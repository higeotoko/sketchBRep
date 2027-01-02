// Lane upperfloor1 (docs/lanes/upperfloor1.md): a room of the second storey whose floor is let down (lower_floor with a
// 'method' a person chose): the three ways, what goes with it, what is told as not fitting, and what is refused.
// Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct UpperFloor1 : testing::Test {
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
  void boardsAgainstTimbers(const char* outer);
  std::string words(const std::string& preset) {
    const auto made = draw::framingView(m.document(), preset, "", false, {});
    if (!made) return made.error();
    draw::ViewSpec spec = *made;
    spec.paperScale = 50;
    const auto view = draw::makeView(m.document(), spec);
    std::string out;
    if (!view) return view.error();
    for (const auto& i : view->items) out += i.text + "\n";
    for (const auto& n : view->calculationNotes) out += n + "\n";
    for (const auto& n : view->leftOutWords) out += n + "\n";  // lane plainframe1 (10): what is to be confirmed is told by the check
    return out;
  }
};
}  // namespace

// Nobody said how: nothing changes, and the three ways are given with whether each goes in.
TEST_F(UpperFloor1, TheWayIsAPersonsChoice) {
  house();
  const auto was = shapes();
  const auto steps = m.history().undoCount();
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 150}});
  EXPECT_EQ(r.at("status"), "needs_input");
  ASSERT_EQ(r.at("choices").size(), 3u);
  std::map<std::string, json> by;
  for (const auto& c : r.at("choices")) by[c.at("method")] = c;
  EXPECT_EQ(by.at("beams").at("possible"), true) << r.dump(1);
  EXPECT_EQ(by.at("layers").at("possible"), false) << r.dump(1);
  EXPECT_FALSE(by.at("layers").at("why").get<std::string>().empty());
  EXPECT_EQ(m.history().undoCount(), steps);
  EXPECT_EQ(shapes(), was);
  EXPECT_TRUE(loweredFloorsIn(m.document()).empty());
}

// The beams go down with the floor: one undo step; the storey's framing is out of the room; the diaphragm is never "enough".
TEST_F(UpperFloor1, TheBeamsGoDownWithTheFloor) {
  house();
  const auto was = shapes();
  const auto steps = m.history().undoCount();
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 150}, {"method", "beams"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_NEAR(r.at("top_z").get<double>(), fl2 - 150, 1e-6);
  const json now = row();
  EXPECT_EQ(now.at("method"), "beams");
  EXPECT_TRUE(now.at("problems").empty()) << now.dump(1);
  EXPECT_EQ(status(now, "水平構面"), "要確認");
  EXPECT_FALSE(own("floor_beam").empty());
  for (const Object* o : own("")) EXPECT_LE(box(*o)[5], fl2 - 150 + 0.5) << o->name;
  const Object* floor = m.document().find(r.at("floor").get<std::string>());
  ASSERT_NE(floor, nullptr);
  EXPECT_NEAR(box(*floor)[5], fl2 - 150, 0.01);
  // The ceiling stays: the room is higher; the other rooms are as they were.
  EXPECT_NEAR(roomFinishOf(*m.document().find(wet)).ceilingHeight, 2350, 1e-6);
  EXPECT_NEAR(roomFinishOf(*m.document().find(hall)).ceilingHeight, 2400, 1e-6);
  // The posts of the outer walls and of the room's outline stay where they stand; lane lowerfix1: with their heads as they were,
  // or lower under the lowered beam that ends on them (they lay in it).
  const auto now2 = shapes();
  for (const auto& [key, b] : was)
    if (key.rfind("column/", 0) == 0) {
      ASSERT_TRUE(now2.count(key)) << key;
      auto as = now2.at(key);
      EXPECT_LE(as[5], b[5]) << key;
      if (as[5] < b[5]) {
        const bool plate = key.size() > 5 && key.compare(key.size() - 5, 5, "/head") == 0;  // the mark at its head goes down whole
        const long head = plate ? (as[2] + as[5]) / 2 : as[5];
        if (plate) as[2] += b[5] - as[5];
        const auto on = own("floor_beam");
        EXPECT_TRUE(std::any_of(on.begin(), on.end(), [&](const Object* o) { return std::abs(box(*o)[2] - head) < 1; })) << key;
      }
      as[5] = b[5];
      EXPECT_EQ(as, b) << key;
    }
  // Its own storey's plan says it, the other storey's does not.
  EXPECT_TRUE(has(words("second_floor"), "150")) << words("second_floor");
  EXPECT_TRUE(has(words("second_floor"), "水平構面")) << words("second_floor");
  EXPECT_FALSE(has(words("first_floor"), "床を下げる"));
  EXPECT_FALSE(has(words("first_floor"), "水平構面が段差"));
  // Undo once: everything as it was.
  ok("undo");
  EXPECT_EQ(shapes(), was);
  ok("redo");
  // Restored: the frame is the one of before.
  const auto before = m.history().undoCount();
  ok("restore_floor", {{"room", wet}});
  EXPECT_EQ(m.history().undoCount(), before + 1);
  EXPECT_TRUE(own("").empty());
  EXPECT_EQ(shapes(), was);
  EXPECT_NEAR(roomFinishOf(*m.document().find(wet)).ceilingHeight, 2200, 1e-6);
}

// Lane outerdefault1: the upright boards and the lowered floor stop at the inner faces of the timbers that stand there, wherever
// those are: with the outline's timbers at the columns' outer faces they are further in than half their width.
void UpperFloor1::boardsAgainstTimbers(const char* outer) {
  inputs["outer_beams"] = outer;
  house();
  for (const char* method : {"beams", "hung"}) {
    SCOPED_TRACE(method);
    const json r = ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", method}});
    EXPECT_GE(r.at("boards").get<int>(), 4);
    const double top = fl2 - 60;
    std::vector<std::array<double, 6>> timbers;
    for (const Object& o : m.document().objects()) {
      const std::string kind = of(o, "kind");
      if (kind != "rim_beam" && kind != "floor_beam" && kind != "column" && kind != "through_column") continue;
      if (!o.isContainer() && !o.shape.IsNull()) timbers.push_back(box(o));
    }
    const auto into = [](const std::array<double, 6>& a, const std::array<double, 6>& b) {  // how far they are in each other
      return std::min({a[3] - b[0], b[3] - a[0], a[4] - b[1], b[4] - a[1], a[5] - b[2], b[5] - a[2]});
    };
    int touching = 0, boards = 0;
    for (const Object& o : m.document().objects()) {
      const bool board = of(o, "lowered_floor_part") == "board", floor = o.id == r.at("floor").get<std::string>();
      if (!board && !floor) continue;
      const auto b = box(o);
      double deepest = -1e9;
      for (const auto& t : timbers)
        if (t[5] > top + 1) deepest = std::max(deepest, into(b, t));
      EXPECT_LT(deepest, 0.05) << o.name;
      if (board) EXPECT_NEAR(std::min(b[3] - b[0], b[4] - b[1]), 12, 0.01);  // whole, not cut thinner
      boards += board, touching += board && deepest > -0.05;
    }
    EXPECT_EQ(touching, boards);
    const json checked = ok("check_frame");
    for (const auto& row : checked.at("results"))
      if (row.at("rule").get<std::string>().rfind("COM-01", 0) == 0) EXPECT_NE(row.at("status"), "fail") << row.dump();
    ok("restore_floor", {{"room", wet}});
  }
}
TEST_F(UpperFloor1, TheBoardsStandAgainstTimbersAtTheFaces) { boardsAgainstTimbers("column_face"); }
TEST_F(UpperFloor1, TheBoardsStandAgainstTimbersOnTheLines) { boardsAgainstTimbers("centre"); }
// A frame made again with its outline's timbers elsewhere: the boards and the floor go to their new faces in the same undo step, the
// floor by the same id; the other way back. One moved by hand stays where it is and is told.
TEST_F(UpperFloor1, TheBoardsGoWithAFrameMadeAgain) {
  inputs["outer_beams"] = "centre";
  house();
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "beams"}});
  const std::string floor = r.at("floor");
  // (by id: the parts of the same name are numbered by their order, and a part put back is the last)
  const auto places = [&] {
    std::map<std::string, std::array<double, 6>> out;
    for (const Object& o : m.document().objects())
      if (!o.isContainer() && !o.shape.IsNull()) out[o.id] = box(o);
    return out;
  };
  const auto was = places();
  const auto south = [&] { return box(*m.document().find(floor))[1]; };
  const auto boards = [&] {
    std::vector<const Object*> out;
    for (const Object& o : m.document().objects())
      if (of(o, "lowered_floor_part") == "board") out.push_back(&o);
    return out;
  };
  const auto low = [&] {
    double y = 1e9;
    for (const Object* o : boards()) y = std::min(y, box(*o)[1]);
    return y;
  };
  const auto count = boards().size();
  EXPECT_NEAR(south(), 60, 0.01);
  EXPECT_NEAR(low(), 60, 0.01);
  const auto align = [&](const char* to) {
    return ok("align_outer_beams", {{"outer_beams", to}, {"preview", false}, {"expected_revision", m.history().revision()}});
  };
  const auto steps = m.history().undoCount();
  align("column_face");
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_NEAR(south(), 67.5, 0.01);
  EXPECT_NEAR(low(), 67.5, 0.01);
  EXPECT_EQ(boards().size(), count);
  const json checked = ok("check_frame");
  for (const auto& row : checked.at("results"))
    if (row.at("rule").get<std::string>().rfind("COM-01", 0) == 0) EXPECT_NE(row.at("status"), "fail") << row.dump();
  ok("undo");
  const auto back = places();
  ASSERT_EQ(back.size(), was.size());
  for (const auto& [id, b] : was) {
    ASSERT_TRUE(back.count(id)) << id;
    for (int k = 0; k < 6; ++k) EXPECT_NEAR(back.at(id)[k], b[k], 0.01) << m.document().find(id)->name;
  }
  ok("redo");
  align("centre");
  EXPECT_NEAR(south(), 60, 0.01);
  EXPECT_NEAR(low(), 60, 0.01);
  ok("move", {{"ids", {floor}}, {"vector", {0, 0, -5}}});
  const json told = align("column_face");
  EXPECT_NEAR(south(), 60, 0.01);
  EXPECT_TRUE(has(told.at("warnings").dump(), "手で直してあるので動かしていません")) << told.at("warnings").dump();
}

// The frame's own check fails nothing but the lowered beams' own ends that come out under a beam not deep enough (told, with
// the depth it takes), in a corner and in the middle of the plan: where a long beam is
// cut at the room's outline, the beams of that line that framed into it are held (a column, a 受け梁, or made one).
TEST_F(UpperFloor1, NothingIsLeftUnheldAtTheOutline) {
  house();
  const auto held = [&](const std::string& room) {
    const json r = ok("check_frame");
    const auto told = upperFloorMisfits(m.document());
    const bool shallow = std::any_of(told.begin(), told.end(), [](const UpperFloorMisfit& w) { return w.kind == "lowered_floor_beam"; });
    std::string out;
    for (const auto& [name, list] : r.items()) {
      if (!list.is_array()) continue;
      for (const auto& e : list) {
        if (!e.is_object() || e.value("status", std::string()) != "fail") continue;
        const Object* o = e.at("targets").empty() ? nullptr : m.document().find(e.at("targets")[0].get<std::string>());
        if (!shallow || !o || of(*o, "lowered_floor_room") != room) out += e.value("rule", std::string()) + " " + (o ? of(*o, "frame_key") : "?") + "\n";
      }
    }
    return out;
  };
  EXPECT_EQ(held(wet), "");
  for (const double drop : {60.0, 150.0, 300.0}) {
    ok("lower_floor", {{"room", wet}, {"drop", drop}, {"method", "beams"}});
    EXPECT_EQ(held(wet), "") << drop;
  }
  ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "hung"}});
  EXPECT_EQ(held(wet), "");
  ok("restore_floor", {{"room", wet}});
  ok("lower_floor", {{"room", hall}, {"drop", 150}, {"method", "beams"}});  // an L: all but the corner
  EXPECT_EQ(held(hall), "");
  for (const Object& o : m.document().objects())
    if (of(o, "lowered_floor_room") == hall) EXPECT_LE(box(o)[5], fl2 - 150 + 0.5) << o.name;
}

// Joists between the beams round it: no beam of its own.
TEST_F(UpperFloor1, TheFloorIsHungBetweenTheBeams) {
  house();
  const json deep = run("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "hung"}});  // the 受け材 would come out under the beams
  EXPECT_FALSE(deep.value("ok", true));
  EXPECT_TRUE(has(deep.value("error", std::string()), "75 mm")) << deep.dump();
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "hung"}});
  const json now = row();
  EXPECT_EQ(now.at("method"), "hung") << r.dump(1);
  EXPECT_TRUE(now.at("problems").empty()) << now.dump(1);
  EXPECT_TRUE(own("floor_beam").empty());
  EXPECT_GE(own("joist").size(), 4u);
  for (const Object* o : own("joist")) EXPECT_LE(box(*o)[5], fl2 - 60 + 0.5);
  EXPECT_EQ(status(now, "水平構面"), "要確認");
}

// Only the floor's layers: the beams stay where they were, and no deeper than the layers are.
TEST_F(UpperFloor1, TheLayersAreOnlyAsDeepAsTheyAre) {
  inputs["second_floor_system"] = "joist";
  house();
  const json deep = run("lower_floor", {{"room", wet}, {"drop", 150}, {"method", "layers"}});
  EXPECT_FALSE(deep.value("ok", true)) << deep.dump();
  EXPECT_FALSE(run("lower_floor", {{"room", wet}, {"drop", 60}, {"method", "layers"}}).value("ok", true));
  EXPECT_TRUE(loweredFloorsIn(m.document()).empty());
  std::map<std::string, std::array<double, 6>> beams;
  for (const Object& o : m.document().objects())
    if (of(o, "kind") == "floor_beam" || of(o, "kind") == "rim_beam") beams[of(o, "frame_key")] = box(o);
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 32}, {"method", "layers"}});
  EXPECT_EQ(row().at("method"), "layers") << r.dump(1);
  for (const Object& o : m.document().objects())
    if (of(o, "kind") == "floor_beam" || of(o, "kind") == "rim_beam") {
      ASSERT_TRUE(beams.count(of(o, "frame_key"))) << of(o, "frame_key");
      EXPECT_EQ(beams.at(of(o, "frame_key")), box(o));
    }
}

// A frame made again keeps it, and only a change of the drop changes it.
TEST_F(UpperFloor1, AFrameMadeAgainKeepsIt) {
  house();
  ok("lower_floor", {{"room", wet}, {"drop", 150}, {"method", "beams"}});
  const auto was = shapes();
  const json plan = ok("generate_frame", {{"replace", frame}, {"preview", true}});
  ok("generate_frame", {{"replace", frame}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(shapes(), was) << plan.dump().substr(0, 400);
  EXPECT_FALSE(own("floor_beam").empty());
  // Again with another drop: the way is kept.
  ok("lower_floor", {{"room", wet}, {"drop", 100}});
  EXPECT_EQ(row().at("method"), "beams");
  for (const Object* o : own("")) EXPECT_LE(box(*o)[5], fl2 - 100 + 0.5);
  EXPECT_NEAR(roomFinishOf(*m.document().find(wet)).ceilingHeight, 2300, 1e-6);
}

// The fixtures stand on the floor: down and back with it.
TEST_F(UpperFloor1, TheFixturesStandOnTheLoweredFloor) {
  house();
  const auto products = fixtureProductsOf("washbasin");
  const auto any = products.empty() ? fixtureProductsOf("toilet") : products;
  if (any.empty()) GTEST_SKIP() << "no fixture catalog";
  ok("place_fixture", {{"product", any.front()->id}, {"position", {7 * M, M, fl2}}});
  ASSERT_EQ(fixturesIn(m.document()).size(), 1u);
  const json r = ok("lower_floor", {{"room", wet}, {"drop", 150}, {"method", "beams"}});
  EXPECT_EQ(r.at("fixtures_moved").size(), 1u) << r.dump(1);
  EXPECT_NEAR(fixturesIn(m.document())[0].position.Z(), fl2 - 150, 1e-6);
  ok("lower_floor", {{"room", wet}, {"drop", 100}, {"method", "beams"}});
  EXPECT_NEAR(fixturesIn(m.document())[0].position.Z(), fl2 - 100, 1e-6);
  ok("restore_floor", {{"room", wet}});
  EXPECT_NEAR(fixturesIn(m.document())[0].position.Z(), fl2, 1e-6);
}

// What does not follow is told, among 納まらない所 too: a deep drop comes through the ceiling below.
TEST_F(UpperFloor1, TheCeilingBelowIsTold) {
  house();
  ok("lower_floor", {{"room", wet}, {"drop", 400}, {"method", "beams"}});
  const auto told = upperFloorMisfits(m.document());
  EXPECT_TRUE(std::any_of(told.begin(), told.end(), [](const UpperFloorMisfit& w) { return w.kind == "lowered_floor_ceiling"; }));
  EXPECT_FALSE(row().at("misfits").empty());
  const auto fits = siteFits(m.document());
  EXPECT_TRUE(std::any_of(fits.begin(), fits.end(), [](const SiteFit& f) { return f.kind == "lowered_floor_ceiling" && !f.todo.empty(); }));
}

TEST_F(UpperFloor1, WhatCannotBeMadeIsRefusedWithNothingChanged) {
  house();
  const auto was = shapes();
  const auto steps = m.history().undoCount();
  for (const json& bad : {json{{"room", wet}, {"drop", 150}, {"method", "somehow"}}, json{{"room", wet}, {"drop", 150}, {"method", "beams"}, {"dig", true}},
                          json{{"room", wet}, {"drop", 1200}, {"method", "beams"}}, json{{"room", below}, {"drop", 100}, {"method", "beams"}},
                          json{{"room", hall}, {"drop", 100}, {"method", "hung"}}}) {
    const json r = run("lower_floor", bad);
    EXPECT_FALSE(r.value("ok", true)) << bad.dump() << r.dump().substr(0, 600);
  }
  EXPECT_EQ(m.history().undoCount(), steps);
  EXPECT_EQ(shapes(), was);
}

// A hole in the floor (a stair's) inside the room: refused.
TEST_F(UpperFloor1, AFloorOpeningInTheRoomIsRefused) {
  inputs["floor_openings"] = json::array({{{"storey", 2}, {"x", {6, 8}}, {"y", {0, 1}}}});
  house();
  const json r = run("lower_floor", {{"room", wet}, {"drop", 150}, {"method", "beams"}});
  EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 800);
}
