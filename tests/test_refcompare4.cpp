// Lane refcompare4 (docs/lanes/refcompare4.md): the 展開 and section marks of the 平面詳細図, the 軸組図 without the grid outside
// the building, a whole house's lights and outlets put as 案 and confirmed by a person, the 建具の姿図, a unit bath without a
// 下地 to give. A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "../src/core/src/GroundWork.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecSheet.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct RefCompare4 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string living, bath;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // Two rooms, 4550 and 1820 wide, a window, a front door and a door between them.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {4550, 1820}}, {"y_spacings", {3640}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 3640}}}, {"type", "interior_board"}, {"height", 2700}});
    ok("place_openings", {{"at", {1800, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    ok("place_openings", {{"at", {3600, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 900}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
    ok("place_openings", {{"at", {4550, 1820, 1000}}, {"width", 750}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "in"}}}});
    living = ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}})["id"];
    bath = ok("create_room", {{"at", {5500, 1800}}, {"name", "浴室"}})["id"];
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
    ok("set_room_finish", {{"id", bath}, {"floor", "ユニットバス"}, {"wall", "ユニットバス"}, {"ceiling", "ユニットバス"}, {"ceiling_height", 2200}});
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::string words(const doc::DrawingSet& of, const std::string& name) {
    std::string out;
    for (std::size_t i = 0; i < of.names.size(); ++i)
      if (has(of.names[i], name))
        for (const Item& t : of.sheets[i].items)
          if (t.kind == Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};
}  // namespace

// 4) The house without a light: its rooms' proposals, nothing placed by asking; put at once, all 案, one undo.
TEST_F(RefCompare4, AHousesProposalIsPutAsAProposal) {
  house();
  const auto before = m.history().revision();
  const json asked = ok("house_device_proposal");
  ASSERT_EQ(asked["rooms"].size(), 2u);
  EXPECT_EQ(m.history().revision(), before);
  EXPECT_FALSE(run("apply_room_devices", {{"all", true}, {"confirmed", true}}).value("ok", true));  // not for the person
  EXPECT_FALSE(run("apply_room_devices", {{"all", true}, {"room", living}}).value("ok", true));
  const int undo = m.history().undoCount();
  const json put = ok("apply_room_devices", {{"all", true}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  const auto devices = doc::lightDevicesIn(m.document());
  ASSERT_GT(devices.size(), 4u);
  EXPECT_EQ(put["count"].get<std::size_t>(), devices.size());
  EXPECT_TRUE(std::all_of(devices.begin(), devices.end(), [](const auto& d) { return d.proposed; }));
  EXPECT_FALSE(run("apply_room_devices", {{"all", true}}).value("ok", true));  // nothing left to offer
  m.undo();
  EXPECT_TRUE(doc::lightDevicesIn(m.document()).empty());
}

// The sheets say what is still 案; a person's look at a room, at one device, at the rest takes the mark off.
TEST_F(RefCompare4, WhatIsStillAProposalIsSaidUntilConfirmed) {
  house();
  ok("apply_room_devices", {{"all", true}});
  auto work = set("construction");
  std::string plan = words(work, "電灯・コンセント図");
  EXPECT_TRUE(has(plan, "【案】")) << plan;
  EXPECT_TRUE(has(plan, "居間（案）")) << plan;
  EXPECT_TRUE(has(words(work, "展開図"), "【案】"));
  const draw::Table table = doc::lightDeviceTable(m.document());
  EXPECT_TRUE(std::any_of(table.rows.begin(), table.rows.end(), [](const auto& r) { return std::any_of(r.begin(), r.end(), [](const auto& c) { return has(c, "（案）"); }); }));

  const int all = doc::proposedLightDevices(m.document());
  const int undo = m.history().undoCount();
  const json one = ok("confirm_devices", {{"rooms", {living}}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  EXPECT_EQ(one["confirmed"].get<int>() + one["still_proposed"].get<int>(), all);
  EXPECT_GT(one["still_proposed"].get<int>(), 0);
  work = set("construction");
  plan = words(work, "電灯・コンセント図");
  EXPECT_FALSE(has(plan, "居間（案）"));
  EXPECT_TRUE(has(plan, "浴室（案）"));
  ok("confirm_devices", {{"all", true}});
  EXPECT_EQ(doc::proposedLightDevices(m.document()), 0);
  EXPECT_FALSE(has(words(set("construction"), "電灯・コンセント図"), "【案】"));
  EXPECT_FALSE(run("confirm_devices", {{"all", true}}).value("ok", true));
  EXPECT_FALSE(run("confirm_devices").value("ok", true));
}

// Rows the person has seen: not 案. A device placed by hand never is.
TEST_F(RefCompare4, OnlyWhatNobodyLookedAtIsAProposal) {
  house();
  ok("apply_room_devices", {{"room", living}, {"confirmed", true}});
  EXPECT_EQ(doc::proposedLightDevices(m.document()), 0);
  ok("place_device", {{"kind", "ceiling_light"}, {"position", {5500, 1800, 500}}});
  EXPECT_EQ(doc::proposedLightDevices(m.document()), 0);
}

// 1) The 平面詳細図: the ring of a room that has its 展開図, with the sheet's number.
TEST_F(RefCompare4, ThePlanDetailLeadsToTheElevations) {
  house();
  const std::string plan = words(set("construction"), "平面詳細図");
  EXPECT_TRUE(has(plan, "展開")) << plan;
}

// 3) The grid outside a frame does not stretch its dimensions.
TEST_F(RefCompare4, AFrameElevationKeepsItsOwnGrid) {
  draw::View v;
  v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
  for (const double u : {-1820.0, 0.0, 3640.0}) {
    draw::GridMark g;
    g.point = gp_Pnt2d(u, 0);
    v.grids.push_back(g);
  }
  for (const double u : {0.0, 3640.0}) {
    draw::View::MemberMark post;
    post.body = {gp_Pnt2d(u, 0), gp_Pnt2d(u, 2700)};
    v.members.push_back(post);
  }
  doc::keepFrameGrids(v);
  EXPECT_EQ(v.grids.size(), 2u);
}

// 5) The 建具の姿図: every mark with a fitting once, its sizes, its rooms; the 建具表 with the room and the glass; neither in
// the permit set.
TEST_F(RefCompare4, EveryFittingIsDrawnFromTheFront) {
  house();
  const auto sheets = doc::joineryElevationSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  std::set<std::string> marks(sheets[0].marks.begin(), sheets[0].marks.end());
  EXPECT_EQ(marks.size(), 3u);
  const auto dimension = [&](const std::string& t) { return std::any_of(sheets[0].view.dimensions.begin(), sheets[0].view.dimensions.end(), [&](const auto& d) { return d.text == t; }); };
  for (const char* t : {"1,650", "1,100", "900", "2,000", "750"}) EXPECT_TRUE(dimension(t)) << t;
  const auto work = set("construction");
  const std::string drawn = words(work, "建具の姿図");
  for (const char* t : {"居間", "浴室", "左吊元・外開き", "未入力"}) EXPECT_TRUE(has(drawn, t)) << t << "\n" << drawn;
  const std::string table = words(work, "建具表");
  for (const char* t : {"ガラス", "室"}) EXPECT_TRUE(has(table, t)) << t;
  EXPECT_TRUE(words(set("submit"), "建具の姿図").empty());
}

// A unit bath has no 下地 or 巾木 to give, on any of the sheets.
TEST_F(RefCompare4, AUnitBathLeavesNothingOpen) {
  house();
  const draw::Table spec = doc::specSheetTable(m.document(), {"仕上げ表"});
  for (const auto& row : spec.rows) {
    if (row[1] == "壁" && has(row[2], "ユニットバス")) EXPECT_FALSE(has(row[2], "未入力")) << row[2];
    if (row[1] == "巾木") EXPECT_FALSE(has(row[2], "浴室")) << row[2];
  }
  for (const doc::BuildUp& b : doc::buildUps(m.document()).list)
    if (has(b.layers, "ユニットバス")) EXPECT_FALSE(has(b.layers, "未入力")) << b.layers;
}
