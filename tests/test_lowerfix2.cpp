// Lane lowerfix2 (docs/lanes/lowerfix2.md): what codereview13 found of the parts changed by hand where a floor is let down and put back, and
// of the figures that changed with what is shown. On the example houses G and K, as they are given out.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct LowerFix2 : testing::Test {
  struct Part {
    ObjectId id;
    std::string key, kind;
    std::array<double, 6> at{};
  };
  Modeler m;
  api::CommandApi api{m};
  std::string room;
  json run(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void house(const char* name, const char* of) {
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}});
    room.clear();
    const json rooms = ok("list_rooms");  // (named: the loop reads into it)
    for (const auto& r : rooms.at("rooms"))
      if (r.value("name", std::string()) == of) room = r.at("id");
    ASSERT_FALSE(room.empty());
  }
  std::string attribute(const Object& o, const std::string& key) const {
    if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
    const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
    const auto* def = instance ? m.document().findDefinition(instance->definitionId) : nullptr;
    if (!def || def->objects.size() != 1) return {};
    const auto it = def->objects[0].attributes.find(key);
    return it == def->objects[0].attributes.end() ? std::string() : it->second;
  }
  std::vector<Part> parts() const {
    std::vector<Part> out;
    for (const Object& o : m.document().objects()) {
      if (o.isContainer() || o.shape.IsNull()) continue;
      Part p{o.id, attribute(o, "frame_key"), attribute(o, "kind")};
      if (p.key.empty()) continue;
      m.document().worldBounds(o).Get(p.at[0], p.at[1], p.at[2], p.at[3], p.at[4], p.at[5]);
      out.push_back(p);
    }
    return out;
  }
  Part part(const std::string& key) const {
    for (const Part& p : parts())
      if (p.key == key) return p;
    ADD_FAILURE() << "no " << key;
    return {};
  }
  bool stands(const ObjectId& id) const { return m.document().find(id) != nullptr; }
  // The floor's beams whose middle line runs over the point, their tops within that range.
  int beamsAt(double x, double y, double low, double high) const {
    int n = 0;
    for (const Part& p : parts())
      n += (p.kind == "floor_beam" || p.kind == "rim_beam") && p.at[0] < x && x < p.at[3] && p.at[1] < y && y < p.at[4] && p.at[5] > low && p.at[5] < high;
    return n;
  }
  json lower(double drop) { return ok("lower_floor", {{"room", room}, {"drop", drop}, {"method", "beams"}, {"on_modified", "preserve"}}); }
  json restore() { return ok("restore_floor", {{"room", room}, {"on_modified", "preserve"}}); }
  void again() {
    for (const Object& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) {
        ok("generate_frame", {{"replace", o.id}, {"on_modified", "preserve"}, {"preview", false}, {"expected_revision", m.history().revision()}});
        return;
      }
    FAIL() << "no frame";
  }
  std::string told() const {
    std::string out;
    for (const auto& t : loweredFloorIssues(m.document())) out += t + "\n";
    return out;
  }
};
const char* kCut = "floor/2/beam/6/4-11/opening/0";  // K, 子供室: what the stair's hole leaves of a merged beam, wholly in the room
}  // namespace

// The piece an opening leaves, changed by hand: its key goes to the lowered floor's with it, and comes back.
TEST_F(LowerFix2, ACutBeamChangedByHandIsOneAfterTheFloorIsPutBack) {
  house("k", "子供室");
  again();  // (the file is of before the record of the places: its first making writes it)
  const Part was = part(kCut);
  const double x = (was.at[0] + was.at[3]) / 2, y = (was.at[1] + was.at[4]) / 2, top = was.at[5];
  ASSERT_EQ(beamsAt(x, y, top - 400, top + 50), 1);
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, -5}}});
  lower(150);
  EXPECT_TRUE(stands(was.id));
  again();  // (its place is kept however often the frame is made again)
  const json back = restore();
  EXPECT_TRUE(stands(was.id));
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 1);
  EXPECT_EQ(part(kCut).id, was.id);
  EXPECT_FALSE(has(back.at("notes").dump(), "手で直した")) << back.at("notes").dump();  // 5 mm is the person's own
  EXPECT_EQ(told(), "");
  again();
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 1);
}

TEST_F(LowerFix2, ACutBeamDeletedByHandStaysAway) {
  house("k", "子供室");
  again();  // (the file is of before the record of the places: its first making writes it)
  const Part was = part(kCut);
  const double x = (was.at[0] + was.at[3]) / 2, y = (was.at[1] + was.at[4]) / 2, top = was.at[5];
  ok("delete", {{"ids", {was.id}}});
  lower(150);
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 0);
  restore();
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 0);
  again();
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 0);
}

// Brought down with the floor (as the check says to) and the floor put back: no beam at the storey's height there, and told until it is up again.
TEST_F(LowerFix2, ACutBeamBroughtDownWithTheFloorIsToldWhenItIsPutBack) {
  house("k", "子供室");
  again();  // (the file is of before the record of the places: its first making writes it)
  const Part was = part(kCut);
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, -5}}});
  EXPECT_TRUE(has(lower(150).at("problems").dump(), "階の高さの床組が 1 本残っています"));
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, -145}}});
  EXPECT_FALSE(has(told(), "残っています")) << told();
  const std::string notes = restore().at("notes").dump();
  EXPECT_TRUE(has(notes, "今の計画の高さと違います") && has(notes, "150 mm 低い")) << notes;
  EXPECT_TRUE(has(told(), "150 mm 低い")) << told();
  again();
  EXPECT_TRUE(has(told(), "150 mm 低い")) << told();
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, 150}}});
  EXPECT_EQ(told(), "");
}

// The same of a beam no opening cuts.
TEST_F(LowerFix2, AWholeBeamBroughtDownWithTheFloorIsToldWhenItIsPutBack) {
  house("g", "主寝室");
  const Part was = part("floor2/cross/1/7");
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, -5}}});
  lower(150);
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, -145}}});
  const std::string notes = restore().at("notes").dump();
  EXPECT_TRUE(has(notes, "150 mm 低い")) << notes;
  EXPECT_TRUE(has(told(), "150 mm 低い")) << told();
  ok("move", {{"ids", {was.id}}, {"vector", {0, 0, 150}}});
  EXPECT_EQ(told(), "");
}

// A beam of the lowered floor changed by hand: it stays when the floor is put back, beside the storey's own, and that is told.
TEST_F(LowerFix2, ALoweredBeamChangedByHandIsToldWhenTheFloorIsPutBack) {
  house("g", "主寝室");
  const double top = part("floor2/cross/1/7").at[5];
  lower(150);
  const Part low = part("floor2/cross/1/7/low/0");
  const double x = (low.at[0] + low.at[3]) / 2, y = (low.at[1] + low.at[4]) / 2;
  ok("move", {{"ids", {low.id}}, {"vector", {0, 0, -5}}});
  const json back = restore();
  EXPECT_TRUE(stands(low.id));
  EXPECT_EQ(beamsAt(x, y, top - 1, top + 1), 1);  // the floor itself is whole
  EXPECT_TRUE(has(back.at("notes").dump(), "手で直した 1 本が、下げた高さに残っています") && has(back.at("notes").dump(), "選んで消すか")) << back.at("notes").dump();
  bool row = false;
  const json now = ok("lowered_floors");
  for (const auto& e : now.at("not_shaped")) row |= e.contains("by_hand") && e.at("by_hand") == json::array({low.id}) && e.at("room") == room;
  EXPECT_TRUE(row);
  EXPECT_TRUE(has(ok("check_drawing_set", {{"purpose", "construction"}}).dump(), "下げた高さに残っています"));
  again();
  EXPECT_TRUE(has(told(), "下げた高さに残っています")) << told();
  // Let down again: it is that floor's beam once more, not a second one.
  lower(150);
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 1);
  EXPECT_FALSE(has(told(), "手で直した床組")) << told();
  restore();
  ok("delete", {{"ids", {low.id}}});
  EXPECT_EQ(told(), "");
  again();
  EXPECT_EQ(beamsAt(x, y, top - 400, top + 50), 1);
}

// Let down by another figure: the one by hand stays where it was, and how far off it is told till it is put right.
TEST_F(LowerFix2, ALoweredBeamChangedByHandIsToldWhenTheDropChanges) {
  house("g", "主寝室");
  lower(150);
  const Part low = part("floor2/cross/1/7/low/0");
  ok("move", {{"ids", {low.id}}, {"vector", {0, 0, -5}}});
  EXPECT_FALSE(has(told(), "手で直した床組")) << told();
  const std::string problems = lower(200).at("problems").dump();
  EXPECT_TRUE(has(problems, "手で直した床組 1 本が、今の計画の高さと違います") && has(problems, "45 mm 高い")) << problems;
  EXPECT_NEAR(part("floor2/cross/1/7/low/0").at[5], low.at[5] - 5, 0.5);
  EXPECT_TRUE(has(ok("check_drawing_set", {{"purpose", "construction"}}).dump(), "45 mm 高い"));
  ok("move", {{"ids", {low.id}}, {"vector", {0, 0, -45}}});
  EXPECT_FALSE(has(told(), "手で直した床組")) << told();
}

// The 野地板's figures are the members' whether the roof's frame is shown or not.
TEST_F(LowerFix2, TheRoofsBoardsAreTheSameWithTheFrameHidden) {
  house("k", "子供室");
  const json members = ok("roof_members");
  for (const auto& r : members.at("roofs")) ok("set_roof_members", {{"roof", r.at("id")}, {"sheathing", {{"thickness", 24}, {"material", "すぎ（架空）"}}}});
  const auto lines = [&] {
    std::map<std::string, std::string> out;
    for (const char* command : {"specification_table", "layer_quantities", "take_off", "permit_checks"}) { json r = ok(command); if (r.is_object()) r.erase("revision"); out[command] = r.dump(); }
    return out;
  };
  const auto shown = lines();
  EXPECT_TRUE(has(shown.at("specification_table"), "すぎ（架空）"));
  EXPECT_TRUE(has(shown.at("layer_quantities"), "野地板（すぎ（架空））"));
  EXPECT_TRUE(has(shown.at("permit_checks"), "野地板"));
  ok("set_tag_visible", {{"tag", "小屋組"}, {"visible", false}});
  const auto hidden = lines();
  for (const char* command : {"specification_table", "layer_quantities", "take_off", "permit_checks"}) EXPECT_EQ(hidden.at(command), shown.at(command)) << command;
}

// Nor do the wind's faces, the heights, the spans or the places to look at on the site change with the frame and the foundation hidden.
// What is hidden besides them (the roofs) is out of the figures, as before.
TEST_F(LowerFix2, TheFiguresAreTheSameWithTheFrameAndTheFoundationHidden) {
  house("k", "子供室");
  const auto lines = [&] {
    std::map<std::string, std::string> out;
    for (const char* command : {"wind_load", "shadow_regulation", "structure_assist", "home_fire_alarms", "opening_schedule"}) {
      json r = ok(command);
      if (r.is_object()) r.erase("revision"), r.erase("sequence");
      out[command] = r.dump();
    }
    std::string& fits = out["site fits"];
    for (const SiteFit& f : siteFits(m.document())) fits += f.kind + " " + f.text + " " + f.todo + "\n";
    out["studs"] = innerStudsNote(m.document());
    return out;
  };
  const auto shown = lines();
  EXPECT_FALSE(shown.at("site fits").empty());
  const json tags = ok("list_tags");
  int put = 0;
  for (const auto& t : tags.at("tags")) {
    const std::string tag = t.at("tag");
    if (!has(tag, "床組") && !has(tag, "軸組") && !has(tag, "小屋組") && !has(tag, "基礎")) continue;
    ok("set_tag_visible", {{"tag", tag}, {"visible", false}});
    ++put;
  }
  EXPECT_GE(put, 4);
  const auto hidden = lines();
  for (const auto& [what, text] : shown) EXPECT_EQ(hidden.at(what), text) << what;
  for (const Object& o : m.document().objects())
    if (attribute(o, "kind") == "roof") {
      ok("hide", {{"ids", {o.id}}});
      break;
    }
  EXPECT_NE(lines().at("wind_load"), shown.at("wind_load"));
}
