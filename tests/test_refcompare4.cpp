// Lane refcompare4 (docs/lanes/refcompare4.md): the 展開 and section marks of the 平面詳細図, the 軸組図 without the grid outside
// the building, a whole house's lights and outlets put as 案 and confirmed by a person, the 建具の姿図, a unit bath without a
// 下地 to give. A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "../src/core/src/GroundWork.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/doc/WorkSetWords.h"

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

// 5) The 建具表 (lane plainplan1: one grid with the fronts in it, in the permit set too; before, a table of words and a sheet of
// fronts): every mark with a fitting once, its sizes, its rooms, its glass; what is not decided is not printed, and not lost.
TEST_F(RefCompare4, EveryFittingIsDrawnFromTheFront) {
  house();
  const auto sheets = doc::joineryElevationSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  std::set<std::string> marks(sheets[0].marks.begin(), sheets[0].marks.end());
  EXPECT_EQ(marks.size(), 3u);
  const auto dimension = [&](const std::string& t) { return std::any_of(sheets[0].view.dimensions.begin(), sheets[0].view.dimensions.end(), [&](const auto& d) { return d.text == t; }); };
  for (const char* t : {"1,650", "1,100", "900", "2,000", "750"}) EXPECT_TRUE(dimension(t)) << t;
  const auto work = set("construction");
  const std::string drawn = words(work, "建具表");
  for (const char* t : {"居間", "浴室", "左吊元・外開き", "ガラス", "場所", "寸法"}) EXPECT_TRUE(has(drawn, t)) << t << "\n" << drawn;
  const auto submit = set("submit");
  const std::string asked = words(submit, "建具表");
  for (const char* t : {"居間", "浴室", "ガラス", "場所"}) EXPECT_TRUE(has(asked, t)) << t << "\n" << asked;
  for (const std::string& text : {drawn, asked})
    for (const char* t : {"未入力", "要確認", "未評価"}) EXPECT_FALSE(has(text, t)) << t << "\n" << text;
  std::string left;
  for (std::size_t i = 0; i < work.names.size(); ++i)
    if (has(work.names[i], "建具表"))
      for (const auto& w : work.sheets[i].leftOutWords) left += w + "\n";
  EXPECT_TRUE(has(left, "品番")) << left;
  EXPECT_TRUE(words(work, "建具の姿図").empty());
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

// Lane drawreview5: the unit bath's ceiling leaves nothing open in the 天井仕上表, and a fan a little under its low ceiling, by the
// wall its air goes through, is on the wall; one away from the walls stays on the ceiling.
TEST_F(RefCompare4, ABathsFanIsOnItsWallAndItsCeilingIsTheMakers) {
  house();
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {5500, 3490, 2100}}, {"airflow", {0, 1}}, {"note", "100φ"}});
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {5500, 1800, 2150}}, {"airflow", {0, 1}}, {"note", "150φ"}});
  const auto spec = doc::ceilingPlanSpec(m.document(), draw::planView(1000), "1FL");
  std::map<std::string, std::string> places;
  for (const auto& f : doc::ceilingFittings(m.document(), spec)) places[f.note] = f.place;
  EXPECT_EQ(places["100φ"], "wall");
  EXPECT_EQ(places["150φ"], "ceiling");
  bool unit = false;
  for (const auto& t : doc::ceilingPlanTables(m.document(), spec))
    for (const auto& r : t.rows)
      if (r[1] == "ユニットバス") {
        unit = true;
        EXPECT_EQ(r[2], "―（製品で納める）");
        EXPECT_EQ(r[3], "―（製品で納める）");
      }
  EXPECT_TRUE(unit);
}

// Lane drawreview5: the devices at their usual heights are one number on the 展開図 and the 電灯・コンセント図, and one row of
// 「着工前に確かめる事」; a light with its own sensor wants no switch; the 機器表's one 照明 stands for the lights placed.
TEST_F(RefCompare4, TheDevicesAreCountedAlikeOnEverySheet) {
  house();
  for (const double x : {1000.0, 3000.0}) ok("place_device", {{"kind", "outlet"}, {"position", {x, 3500, 0}}});
  ok("place_device", {{"kind", "ceiling_light"}, {"position", {2000, 1800, 0}}, {"note", "人感センサー付き"}});
  ok("place_device", {{"kind", "downlight"}, {"position", {5500, 1800, 0}}, {"note", "人感センサー付き"}});
  ok("set_equipment", {{"items", {{{"kind", "lighting"}, {"name", "LED 照明"}, {"count", 1}}}}});
  const auto model = doc::lightModel(m.document());
  const int guides = doc::guideDevicesOn(m.document(), model, 0);
  ASSERT_GT(guides, 0);
  const auto work = set("construction");
  const std::string said = "目安のままの物 " + std::to_string(guides) + " 個", plan = words(work, "電灯・コンセント図"), left = words(work, "着工前に確かめる事");
  // Lane plainplan1: how a place was taken is off the plan and the 展開図, and kept (the list of what to settle has it, once).
  EXPECT_FALSE(has(plan, said)) << plan;
  for (const char* sheet : {"電灯・コンセント図", "展開図"}) {
    bool kept = false;
    for (std::size_t i = 0; i < work.names.size(); ++i)
      if (has(work.names[i], sheet))
        for (const std::string& w : work.sheets[i].leftOutWords) kept = kept || has(w, said);
    EXPECT_TRUE(kept) << sheet;
  }
  EXPECT_FALSE(has(plan, "スイッチを決めていない")) << plan;
  EXPECT_FALSE(has(words(work, "展開図"), said));
  ASSERT_TRUE(has(left, "目安のまま")) << left;
  EXPECT_EQ(left.find("目安のまま"), left.rfind("目安のまま")) << left;
  bool table = false, sheet = false;
  for (const auto& r : doc::equipmentTable(m.document()).rows) table = table || (has(r[1], "LED 照明") && r[5] == "一式（2 台）");
  for (const auto& r : doc::specSheetTable(m.document(), {"機器表"}).rows) sheet = sheet || (has(r[2], "LED 照明") && has(r[2], "一式（2 台）"));
  EXPECT_TRUE(table);
  EXPECT_TRUE(sheet);
}

// Lane drawreview5: the 軒天 and the porch in the same words on every sheet; a porch left at the program's own finish is not one given.
TEST_F(RefCompare4, TheEavesAndThePorchsFinishAreSaidAlike) {
  house();
  ok("create_roof", {{"outline", json::array({{-600, -600}, {6970, -600}, {6970, 4240}, {-600, 4240}})}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}});
  ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_gb_metal"}, {"roof", "r_noncomb"}, {"source", "仕様書（架空）"}});
  const auto finish = [&](const std::string& part) {
    for (const auto& r : doc::exteriorFinishTable(m.document()).rows)
      if (r[0] == part) return r[1];
    return std::string();
  };
  ASSERT_TRUE(has(finish("軒天"), "せっこうボード12以上＋金属板"));
  EXPECT_TRUE(has(doc::absentEavesNote(m.document()), "軒天（" + finish("軒天") + "）")) << doc::absentEavesNote(m.document());
  EXPECT_FALSE(has(doc::absentEavesNote(m.document()), "軒天（材料は未入力"));
  const auto porch = [&](json more) {
    json args = {{"at", {3600, 0}}, {"type", "canopy"}, {"depth", 910}, {"steps", 1}};
    args.update(more);
    ok("make_porch", args);
  };
  porch(json::object());
  EXPECT_EQ(finish("ポーチ"), "未入力");
  ASSERT_TRUE(m.undo());
  porch({{"finish", "300角タイル（架空）"}});
  EXPECT_EQ(finish("ポーチ"), "300角タイル（架空）");
  ok("set_project_outline", {{"items", {{"ext_porch", "磁器質タイル貼り"}}}});
  EXPECT_EQ(finish("ポーチ"), "磁器質タイル貼り");
}

// Lane drawreview5: a mark given to a door with a catalog product leaves its 品番; without one of its own, the 建具表 and the
// drawings both say the catalog's.
TEST_F(RefCompare4, AMarkAloneLeavesTheProductNumber) {
  house();
  const auto door = [&] {
    for (const auto& r : doc::openingSchedule(m.document()).rows)
      if (r.inner) return r;
    return doc::OpeningRow{};
  };
  const std::string host = door().host;
  ASSERT_FALSE(host.empty());
  ok("set_opening_sash", {{"host", host}, {"index", door().index}, {"product", "lixil-interior-rashissa-door-toilet-hata-07720"}});
  const std::string product = door().product;
  ASSERT_FALSE(product.empty());
  ok("set_opening_mark", {{"host", host}, {"openings", {door().index}}, {"mark", "WT1"}});
  EXPECT_EQ(door().mark, "WT1");
  EXPECT_EQ(door().product, product);
  ok("set_opening_mark", {{"host", host}, {"openings", {door().index}}, {"mark", "WT1"}, {"product", ""}});  // taken away by hand
  EXPECT_TRUE(door().product.empty());
  EXPECT_EQ(doc::joineryProduct(m.document(), door()), product);
  draw::Table table{"建具表", {"符号", "建具"}, {{"WT1", "片開き"}}, {}};
  doc::joineryForWork(m.document(), table);
  ASSERT_EQ(table.headers[2], "品番");
  EXPECT_EQ(table.rows[0][2], product);
  EXPECT_FALSE(has(words(set("construction"), "建具表"), product + " " + product));
}
