// Lane refbuild2 (docs/lanes/refbuild2.md): what one whole house could not be built with: 面材 bearing walls under a 登り梁
// roof and against another wall's まぐさ. Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, PLATE = 3500;

struct RefBuild2 : testing::Test {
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
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  static std::string of(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  json make(json args) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  // One storey of 8 x 4 bays under a 登り梁 roof (ridge along X over Y3, a 母屋 on Y2: the columns under both rise to them), an inner wall along the
  // fall on X4 and one across it on Y3, with a door against X4 on the X5 side.
  std::string frame;
  void house() {
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {8 * M, 4 * M}, {8 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL1}, {"height", PLATE - FL1}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", PLATE - FL1}});
    const std::string across = ok("create_wall", {{"points", json::array({{3 * M, 2 * M}, {8 * M, 2 * M}})}, {"type", "interior_board"},
                                                  {"base", FL1}, {"height", PLATE - FL1}}).at("ids")[0];
    ok("place_openings", {{"host", across}, {"face_normal", {0, -1, 0}}, {"at", {3 * M + 480, 2 * M, FL1 + 1000}},
                          {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    json args = {{"from_walls", true}, {"inputs", {{"roof_framing", "noboribari"}, {"noboribari", {{"purlins", {"Y2"}}}}}}};
    json made = make(args);
    for (const auto& z : made.value("noboribari", json::array()))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) ok("change_roof", z.at("roof_adjust").at("change_roof"));
    args["replace"] = made.at("frame");
    args["on_modified"] = "preserve";
    frame = make(args).at("frame");
    ok("set_wall_calculation",
       {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"}, {"frame", frame},
                    {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 26.5}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                                             {"walls_complete", true}, {"plan", {{"x", {0, 8 * M}}, {"y", {0, 4 * M}}}}}})},
                    {"walls", json::array()}}}});
  }
  json add(json args) {
    const json preview = ok("add_bearing_wall", args);
    if (preview.value("status", std::string()) != "ok") return preview;
    args["preview"] = false;
    args["expected_revision"] = preview.at("revision");
    return ok("add_bearing_wall", args);
  }
  static json board(json from, json to, const char* kind, const char* side) {
    return {{"from", from}, {"to", to}, {"storey", 1}, {"kind", kind}, {"verified", true}, {"panel", {{"side", side}}}};
  }
  json quantityWall(const std::string& id) {
    const json all = ok("check_wall_quantity");
    for (const auto& w : all.at("walls"))
      if (w.at("id") == id) return w;
    return json();
  }
  int notched(const std::string& wall, const std::string& how) {
    int n = 0;
    for (const Object& o : m.document().objects()) n += of(o, "kind") == "wall_panel" && of(o, "bearing_wall") == wall && of(o, "panel_notch") == how;
    return n;
  }
};
}  // namespace

// Along the roof's fall there is nothing over an inner wall but the 登り梁: the 面材's head is nailed to a 頭つなぎ at the
// 桁's height, made with the wall and gone with it.
TEST_F(RefBuild2, AnInnerWallAlongTheFallGetsAHeadTie) {
  house();
  const auto tieOver = [&] {
    for (const Object& o : m.document().objects()) {
      if (of(o, "head_tie").empty() || of(o, "display_only") == "true") continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      if (std::abs((x0 + x1) / 2 - 3 * M) < 1 && y0 < 1.2 * M && y1 > 1.8 * M) return true;
    }
    return false;
  };
  EXPECT_FALSE(tieOver());
  const json r = add(board({3 * M, M}, {3 * M, 2 * M}, "plywood_n50_150", "negative"));
  ASSERT_EQ(r.value("preview", true), false) << r.at("refused").dump().substr(0, 2000);
  EXPECT_TRUE(tieOver());
  const json structure = ok("check_structure");  // kept: a temporary's .at() is gone in the loop
  for (const auto& row : structure.at("checks"))
    if (row.at("rule") == "PNL-02") EXPECT_EQ(row.at("status"), "pass") << row.dump().substr(0, 600);
  ok("remove_bearing_wall", {{"id", r.at("id")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_FALSE(tieOver());
}

// The まぐさ of the wall across ends at this wall's column on the sheets' side: the sheet is cut around it. Nails at 150
// go on past the cut (105 + 15 + 15): counted. At 75 they cannot: not evaluated, and why. The other side has no cut.
TEST_F(RefBuild2, ASheetCutAroundAnotherWallsLintel) {
  house();
  const json wide = add(board({3 * M, M}, {3 * M, 2 * M}, "plywood_n50_150", "positive"));
  ASSERT_EQ(wide.value("preview", true), false) << wide.at("refused").dump().substr(0, 2000);
  EXPECT_EQ(notched(wide.at("id"), "135"), 1) << wide.value("panel_frame", json()).dump();
  json w = quantityWall(wide.at("id"));
  EXPECT_TRUE(w.at("reasons").empty()) << w.at("reasons").dump();
  EXPECT_TRUE(w.contains("panel_notches"));
  ASSERT_TRUE(m.undo());

  const json close = add(board({3 * M, M}, {3 * M, 2 * M}, "plywood_cn50_75_9", "positive"));
  ASSERT_EQ(close.value("preview", true), false) << close.at("refused").dump().substr(0, 2000);
  w = quantityWall(close.at("id"));
  EXPECT_TRUE(has(w.at("reasons").dump(), "75 mm 以下を守れません")) << w.dump().substr(0, 1500);
  ASSERT_TRUE(m.undo());

  const json other = add(board({3 * M, M}, {3 * M, 2 * M}, "plywood_cn50_75_9", "negative"));
  ASSERT_EQ(other.value("preview", true), false) << other.at("refused").dump().substr(0, 2000);
  EXPECT_FALSE(has(quantityWall(other.at("id")).at("reasons").dump(), "まぐさ"));
}

// Over a cut in the middle of a sheet the notice says nothing: a hole is not evaluated at any spacing.
TEST_F(RefBuild2, AHoleInsideASheetIsNotEvaluated) {
  house();
  json args = board({3 * M, M}, {3 * M, 3 * M}, "plywood_n50_150", "positive");
  args["panel"]["sheet_width_mm"] = 1820;
  const json r = add(args);
  ASSERT_EQ(r.value("preview", true), false) << r.at("refused").dump().substr(0, 2000);
  if (notched(r.at("id"), "hole") == 0) GTEST_FAIL() << r.value("panel_frame", json()).dump();
  EXPECT_TRUE(has(quantityWall(r.at("id")).at("reasons").dump(), "穴"));
}

// A 土台 across the wall runs through and the wall's own stops at its sides: the 受け材 at the foot goes on over it, and
// every sheet is counted (the crossing 土台 was read as no 横架材 there).
TEST_F(RefBuild2, TheFloorReceiverGoesOnOverACrossingSill) {
  frame = make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"module", M},
                            {"interior_sills", json::array({{{"from", {0, 2}}, {"to", {6, 2}}}})}}}}).at("frame");
  ok("set_wall_calculation",
     {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"}, {"frame", frame},
                  {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.9}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                                           {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}})},
                  {"walls", json::array()}}}});
  const json r = add(board({2 * M, 0}, {2 * M, 4 * M}, "plywood_n50_150", "positive"));
  ASSERT_EQ(r.value("preview", true), false) << r.at("refused").dump().substr(0, 2000);
  int sheets = 0, received = 0;
  for (const Object& o : m.document().objects()) {
    if (of(o, "kind") != "wall_panel" || of(o, "bearing_wall") != r.at("id")) continue;
    ++sheets;
    received += of(o, "panel_floor_receiver") == "true";
  }
  EXPECT_GT(sheets, 2);
  EXPECT_EQ(received, sheets) << r.value("panel_frame", json()).dump();
}

// Two 面材 walls meeting in an inside corner, both sheets on that corner's sides (refused before lane refbuild4): each stops
// at the other on a 受け材 against the column, told once and counted in neither; with one turned to its other side they
// do not meet. (More in test_refbuild4.cpp.)
TEST_F(RefBuild2, SheetsMeetingInACornerAreToldOnce) {
  frame = make({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"module", M}}}}).at("frame");
  ok("set_wall_calculation",
     {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"}, {"frame", frame},
                  {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.9}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                                           {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}})},
                  {"walls", json::array()}}}});
  // the corner X1/Y1 of the outline, both sheets on the room's side
  const json south = board({0, 0}, {2 * M, 0}, "plywood_n50_150", "inside");
  const json first = add(south);
  ASSERT_EQ(first.value("preview", true), false) << first.at("refused").dump();
  EXPECT_TRUE(quantityWall(first.at("id")).at("reasons").empty());
  const json r = add(board({0, 0}, {0, 2 * M}, "plywood_n50_150", "inside"));
  ASSERT_EQ(r.value("preview", true), false) << r.at("refused").dump();
  EXPECT_EQ(r.at("panel_corners").size(), 2u) << r.at("panel_corners").dump();
  int told = 0;
  for (const auto& w : r.at("warnings")) told += has(w, "入隅") && has(w, "反対の面");
  EXPECT_EQ(told, 1) << r.at("warnings").dump();
  for (const json& id : {first.at("id"), r.at("id")})
    EXPECT_TRUE(has(quantityWall(id).at("reasons").dump(), "入隅の受け材")) << quantityWall(id).dump().substr(0, 1500);
  ASSERT_TRUE(m.undo());
  const json turned = add(board({0, 0}, {0, 2 * M}, "plywood_n50_150", "outside"));
  ASSERT_EQ(turned.value("preview", true), false) << turned.at("refused").dump();
  EXPECT_FALSE(turned.contains("panel_corners"));
  EXPECT_TRUE(quantityWall(first.at("id")).at("reasons").empty());
}

// 登り梁 let into the 桁 (大入れ) stop there: the 軒 past it is told as the 軒, with the choice that carries it, and not as a
// けらば nothing was made for; the けらば have their 出し桁 and けらばの登り梁.
TEST_F(RefBuild2, AnEaveIsNotToldAsAVerge) {
  house();
  const json made = ok("generate_frame", {{"from_walls", true}, {"preview", true},
                                          {"inputs", {{"roof_framing", "noboribari"}, {"noboribari", {{"eave_joint", "ookire"}}}}}});
  int verges = 0;
  for (const auto& v : made.at("verges")) {
    EXPECT_NE(v.at("status"), "not_made") << v.dump();
    ++verges;
  }
  EXPECT_EQ(verges, 4);  // both gable ends, both slopes
  const std::string told = made.at("warnings").dump();
  EXPECT_FALSE(has(told, "けらばの出")) << told;
  EXPECT_TRUE(has(told, "今は大入れなので")) << told;
}

// An end off every grid line: how to get one there.
TEST_F(RefBuild2, ARefusalSaysWhereTheEndMayBe) {
  house();
  const json r = ok("add_bearing_wall", board({3 * M, M + 300}, {3 * M, 2 * M}, "plywood_n50_150", "positive"));
  EXPECT_EQ(r.value("status", std::string()), "refused");
  EXPECT_TRUE(has(r.at("refused").dump(), "補助の通り芯")) << r.at("refused").dump();
}

// One open room of 8 x 5 m (walls 120 on their lines), with a wing wall 1.5 m long at x = 5000 from the south.
struct RoomLine : RefBuild2 {
  std::string living, window, front;
  void SetUp() override {
    const auto wall = [&](json a, json b) {
      return ok("create_wall", {{"points", json::array({a, b})}, {"height", 2500}, {"thickness", 120}}).at("ids")[0].get<std::string>();
    };
    front = wall({0, 0}, {8000, 0});
    wall({8000, 0}, {8000, 5000});
    wall({8000, 5000}, {0, 5000});
    wall({0, 5000}, {0, 0});
    wall({5000, 0}, {5000, 1500});
    living = ok("create_room", {{"at", {2000, 2500}}, {"name", "LD"}}).at("id");
  }
  json room(const std::string& name) {
    const json rooms = ok("list_rooms").at("rooms");  // (kept: a range over a temporary's part is gone at once)
    for (const json& r : rooms)
      if (r.at("name") == name) return r;
    return json::object();
  }
};

TEST_F(RoomLine, PartsTheAreaAndStaysOneSpace) {
  const std::size_t steps = m.document().objects().size();
  // Pointed at the corner of the wing wall's end, 60 off its line.
  const json made = ok("divide_room", {{"points", {{5060, 1500}, {5060, 5000}}}, {"name", "K"}});
  ASSERT_TRUE(made.contains("room")) << made.dump();
  EXPECT_TRUE(made.at("without_room").empty());
  const json ld = room("LD"), k = room("K");
  EXPECT_NEAR(ld.at("area_centre").get<double>(), 25.0, 1e-6) << ld.dump();
  EXPECT_NEAR(k.at("area_centre").get<double>(), 15.0, 1e-6) << k.dump();
  // Within the faces: the line has no thickness (its side of the room is the line itself).
  EXPECT_NEAR(ld.at("area_inner").get<double>() + k.at("area_inner").get<double>(), 7.88 * 4.88 - 0.12 * 1.5, 0.02);
  ASSERT_EQ(ld.at("one_space_with").size(), 1u);
  EXPECT_EQ(ld.at("one_space_with")[0].at("name"), "K");
  EXPECT_FALSE(ld.contains("space_not_named"));
  for (const json& id : ld.at("walls")) EXPECT_NE(id, made.at("id"));
  // One step back, both the line and the room.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().objects().size(), steps);
  EXPECT_NEAR(room("LD").at("area_centre").get<double>(), 40.0, 1e-6);
}

TEST_F(RoomLine, TheLawReadsThePartsAsOneRoom) {
  // A window in LD only: 1/7 of LD alone it has, of the whole room it has not.
  ok("place_openings", {{"host", front}, {"at", {2500, 0, 700}}, {"width", 2600}, {"height", 1500}, {"sill", 700}});
  ok("set_opening_daylight", {{"host", front}, {"factor", 1.0}, {"ventilation_m2", 1.95}, {"basis", "テストの仮定"}});
  ok("divide_room", {{"points", {{5000, 1500}, {5000, 5000}}}});
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}});
  const auto inputs = [&] {
    RoomOpeningInput out;
    for (const RoomOpeningInput& r : roomOpeningInputs(m.document()).rooms)
      if (r.room.id == living) out = r;
    return out;
  };
  // The other part has no room yet: not evaluated, not judged on LD alone.
  EXPECT_TRUE(room("LD").value("space_not_named", false));
  EXPECT_FALSE(inputs().pairedCounted);
  EXPECT_EQ(roomDaylightCheck(inputs()).daylightState, "未評価");
  ok("create_room", {{"at", {6500, 2500}}, {"name", "K"}});
  const RoomOpeningInput both = inputs();
  EXPECT_TRUE(both.pairedCounted);
  EXPECT_EQ(both.pairedName, "K");
  EXPECT_NEAR(both.pairedFloor, 15e6, 1.0);
  // 3.9 m2 of window: 1/7 of LD's 25 m2 is 3.57, of the whole 40 m2 it is 5.71.
  const RoomDaylightCheck check = roomDaylightCheck(both);
  EXPECT_EQ(check.daylightState, "参考値を外れる") << check.daylightText;
  EXPECT_TRUE(has(check.daylightText, "K と一室として")) << check.daylightText;
  EXPECT_EQ(check.ventilationState, "参考値を外れる") << check.ventilationText;
  // The finishes and the schedule are each room's own.
  ok("set_room_finish", {{"id", living}, {"floor", "フローリング"}});
  int rows = 0;
  for (const RoomRow& r : roomSchedule(m.document()).rows) {
    EXPECT_TRUE(r.counted) << r.name;
    if (r.name == "K") EXPECT_TRUE(r.floor.empty());
    ++rows;
  }
  EXPECT_EQ(rows, 2);
}

TEST_F(RoomLine, ALineThatPartsNothingIsRefusedOrFallsOut) {
  const std::size_t before = m.document().objects().size();
  EXPECT_FALSE(run("divide_room", {{"points", {{2000, 0}, {2000, 3000}}}, {"name", "K"}}).value("ok", true));
  EXPECT_EQ(m.document().objects().size(), before);
  // Both parts without a room: which one the name is for has to be said.
  ok("delete", {{"ids", {living}}});
  EXPECT_FALSE(run("divide_room", {{"points", {{3000, 0}, {3000, 5000}}}, {"name", "K"}}).value("ok", true));
  const json made = ok("divide_room", {{"points", {{3000, 0}, {3000, 5000}}}, {"name", "K"}, {"at", {1000, 1000}}});
  EXPECT_EQ(made.at("without_room").size(), 1u);
  EXPECT_NEAR(room("K").at("area_centre").get<double>(), 15.0, 1e-6);
  // The line away: one room again.
  ok("delete", {{"ids", {made.at("id")}}});
  EXPECT_NEAR(room("K").at("area_centre").get<double>(), 40.0, 1e-6);
}

TEST_F(RoomLine, ThePlanDrawsItDotted) {
  ok("divide_room", {{"points", {{5000, 1500}, {5000, 5000}}}, {"name", "K"}});
  draw::ViewSpec plan;
  plan.kind = draw::ViewKind::Plan;
  plan.frame = gp_Ax3(gp_Pnt(0, 0, 1200), gp::DZ(), gp::DX());
  plan.depth = 1600;
  const auto view = draw::makeView(m.document(), plan);
  ASSERT_TRUE(view);
  int dotted = 0;
  for (const draw::Item& i : view.value().items) dotted += i.dash == 2 && has(i.legend, "室の境");
  EXPECT_EQ(dotted, 1);
}
