// Lane codereview5 (docs/lanes/codereview5.md): the fixes of lane codereview4 that had no test of their own, each on a small
// model where the code before it gave another answer. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct CodeReview5 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json step(const std::string& command, json args) { return json{{"command", command}, {"args", args}}; }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void levels(const std::vector<std::pair<std::string, double>>& list) {
    json out = json::array();
    for (const auto& [name, z] : list) out.push_back({{"name", name}, {"elevation", z}});
    ok("set_levels", {{"levels", out}});
  }
  json box(double base, double height, double x = 8000, double y = 6000) {
    return ok("create_wall", {{"points", {{0, 0}, {x, 0}, {x, y}, {0, y}, {0, 0}}}, {"type", "exterior_siding"}, {"base", base}, {"height", height}})["ids"];
  }
  // Every word on a drawing, one after another.
  static std::string words(const draw::View& v) {
    std::string out;
    for (const auto& i : v.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  }
  // The south wall's outer face (the least y of the walls).
  double south() const {
    double least = 1e300;
    for (const auto& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind != o.attributes.end() && kind->second == "wall") least = std::min(least, m.document().worldBounds(o).CornerMin().Y());
    }
    return least;
  }
  void column(double x, double y, double z0, double z1) {
    Modeler::MemberSpec spec;
    spec.start = gp_Pnt(x, y, z0), spec.end = gp_Pnt(x, y, z1);
    spec.section.width = spec.section.depth = 105;
    spec.up = gp::DX();
    spec.role = "column";
    spec.materialClass = "timber";
    ASSERT_TRUE(m.createMember(spec));
  }
};
}  // namespace

// ---- the command layer

// 20. A step that has made something before it is refused: none of it stays, whatever command it is.
TEST_F(CodeReview5, AStepThatStopsHalfWayLeavesNothingInALooseBatch) {
  api.addExtension({"half_done", "makes a box, then is refused", R"({"type": "object", "properties": {}})", [this](const std::string&) -> std::string {
                      EXPECT_TRUE(json::parse(api.execute(R"({"command": "create_box", "args": {"origin": [0, 0, 0], "width": 200, "depth": 200, "height": 200}})")).value("ok", false));
                      throw std::runtime_error("stopped half way");
                    }});
  const json one = {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}};
  const auto undo = m.history().undoCount();
  const json done = ok("batch", {{"atomic", false}, {"commands", {step("create_box", one), step("half_done", json::object()), step("create_box", one)}}});
  EXPECT_FALSE(done["results"][1]["ok"].get<bool>()) << done.dump();
  EXPECT_TRUE(done["results"][2]["ok"].get<bool>()) << done.dump();
  EXPECT_EQ(m.document().objects().size(), 2u);
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
}

// The heights and the leaders' angle in one call: one undo step (it was two); the angle refused, nothing changes.
TEST_F(CodeReview5, TheTextHeightsAreAllOrNone) {
  const json before = ok("text_heights");
  const auto undo = m.history().undoCount();
  EXPECT_FALSE(run("set_text_heights", {{"heights", {{"note", 4.0}}}, {"leader_angle", 20}}).value("ok", true));
  EXPECT_EQ(ok("text_heights"), before);
  EXPECT_EQ(m.history().undoCount(), undo);
  ok("set_text_heights", {{"heights", {{"note", 4.0}}}, {"leader_angle", 30}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
}

// 22. A light takes none of a fan's arguments: refused, not passed over without a word ('outside_guard' was).
TEST_F(CodeReview5, ALightRefusesAFansArguments) {
  levels({{"GL", -500}, {"1FL", 0}});
  box(0, 2600);
  ok("create_room", {{"at", {3000, 3000}}, {"name", "居間"}});
  const std::string light = ok("place_device", {{"kind", "ceiling_light"}, {"position", {3000, 3000, 2400}}})["id"];
  for (const auto& [key, value] : std::vector<std::pair<std::string, json>>{{"outside_guard", "防虫網"}, {"mount", "wall"}, {"flow_m3h", 60}, {"fuel", "gas"}}) {
    const json r = run("change_device", {{"id", light}, {key, value}});
    EXPECT_FALSE(r.value("ok", true)) << key;
    EXPECT_TRUE(has(r.dump(), "'" + key + "'")) << r.dump();
  }
  ok("change_device", {{"id", light}, {"position", {3500, 3000, 2400}}});
}

// ---- the drawings

// 8. A window cut from the room's side is drawn as seen from inside, and says so; one cut from outside does not.
TEST_F(CodeReview5, AWindowCutFromTheRoomSaysItIsSeenFromInside) {
  levels({{"GL", -500}, {"1FL", 0}});
  box(0, 2600);
  ok("create_room", {{"at", {3000, 3000}}, {"name", "居間"}});
  json window = {{"at", {4000, 0, 1500}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}};
  const auto drawn = [&](double normal) {
    json args = window;
    args["face_normal"] = {0, normal, 0};
    ok("place_openings", args);
    const auto rows = openingSchedule(m.document()).rows;
    EXPECT_EQ(rows.size(), 1u);
    if (!rows.empty()) {
      EXPECT_FALSE(rows[0].inner);
      EXPECT_NEAR(rows[0].normal.Y(), normal, 1e-6);
    }
    std::string all;
    for (const auto& s : joineryElevationSheets(m.document())) all += words(s.view);
    return all;
  };
  const std::string outside = drawn(-1);
  EXPECT_TRUE(has(outside, "居間")) << outside;
  EXPECT_FALSE(has(outside, "屋内から")) << outside;
  ok("undo");
  const std::string inside = drawn(1);
  EXPECT_TRUE(has(inside, "居間")) << inside;
  // Lane plainplan1: one with no hand in its words is turned over and seen from outside like the rest; one with a hand is not
  // (its words are from the face it was cut from), and says so.
  EXPECT_FALSE(has(inside, "屋内から")) << inside;
  window["fitting"] = {{"type", "sliding_single"}, {"slide", "left"}};
  ok("undo");
  EXPECT_TRUE(has(drawn(1), "（姿図は屋内から）"));
  ok("undo");
  EXPECT_FALSE(has(drawn(-1), "屋内から"));
}

// 17. A fan on the wall's outer face is on the room's 展開図, as one on its inner face is.
TEST_F(CodeReview5, AFanOnTheOuterFaceIsOnTheRoomsElevation) {
  levels({{"GL", 0}, {"1FL", 500}});
  box(500, 2800, 7280, 3640);
  const std::string room = ok("create_room", {{"at", {3000, 1800}}, {"base", 500}, {"name", "居間"}})["id"];
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  const auto fans = [&] {
    std::string all;
    for (const auto& s : interiorDetailSheets(m.document())) all += words(s.view);
    return has(all, "換気扇 H");
  };
  EXPECT_FALSE(fans());
  const double face = south();
  ASSERT_LT(face, -50.0);  // the wall's own thickness outside its centre line
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {3000, face, 2300}}, {"airflow", {0, -1}}});
  EXPECT_TRUE(fans()) << "the outer face at y " << face;
}

// ---- the storeys

// 13. A recessed porch's floor is the storey's it stands at, not the basement's under it.
TEST_F(CodeReview5, APorchIsNotTheBasementsFloor) {
  levels({{"B1FL", -2200}, {"GL", 0}, {"1FL", 600}});
  box(-2200, 2800);
  box(600, 2700);
  const std::string wall = ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {4000, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}})["host"];
  const auto floorOf = [&](const std::string& level) {
    for (const AreaRow& r : areaTable(m.document()).rows)
      if (r.level == level) return r.legalFloor;
    return -1.0;
  };
  const double basement = floorOf("B1FL"), first = floorOf("1FL");
  EXPECT_GT(basement, 0);
  EXPECT_GT(first, 0);
  ok("make_porch", {{"host", wall}, {"opening", 1}, {"type", "recessed"}, {"width", 1000}, {"depth", 1300}, {"recess", {{"width", 1000}, {"depth", 1500}}}});
  EXPECT_NEAR(floorOf("B1FL"), basement, 1.0);
  EXPECT_NEAR(floorOf("1FL") - first, 500.0 * 1000, 1.0);
}

// 18. 「2 階」 is the second over the ground: a corner of the 1st storey alone is a 下屋's, with a basement under it too.
TEST_F(CodeReview5, TheSecondStoreyIsNotCountedFromTheBasement) {
  levels({{"B1FL", -2500}, {"GL", 0}, {"1FL", 500}, {"2FL", 3400}});
  for (const auto& [x, y] : {std::pair{0.0, 0.0}, std::pair{3640.0, 0.0}, std::pair{3640.0, 3640.0}, std::pair{0.0, 3640.0}}) {
    column(x, y, 500, 3300);
    if (x > 0) column(x, y, 3400, 6000);
  }
  const CornerColumns corners = cornerColumns(m.document());
  ASSERT_TRUE(corners.applies);
  EXPECT_EQ(corners.corners, 2);  // lane review10: the second storey's own; the 下屋's are counted apart
  EXPECT_EQ(corners.through, 0);
  EXPECT_EQ(corners.oneStorey, 2);
}

// 18. The storeys under the ground as confirmed for the form are held against the model too.
TEST_F(CodeReview5, TheConfirmedBasementsAreHeldAgainstTheModel) {
  levels({{"B1FL", -2200}, {"GL", 0}, {"1FL", 600}});
  box(-2200, 2800);
  box(600, 2700);
  ok("set_project_outline", {{"items", {{"form_building_below", "1"}}}});
  EXPECT_FALSE(has(confirmedBuildingDiffers(m.document()), "地下階数")) << confirmedBuildingDiffers(m.document());
  ok("set_project_outline", {{"items", {{"form_building_below", "0"}}}});
  EXPECT_TRUE(has(confirmedBuildingDiffers(m.document()), "地下階数")) << confirmedBuildingDiffers(m.document());
}
