// Lane ceiling1 (docs/lanes/ceiling1.md): the construction drawings' set (実施図の一式) and its reflected ceiling plans
// (天井伏図), the ceiling hatch (天井点検口).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <set>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ExteriorDevices.h"
#include "sbr/doc/CeilingPlan.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Ceiling : testing::Test {
  doc::Modeler m;
  CommandApi api{m};
  std::shared_ptr<doc::DrawingSetCache> cache = doc::newDrawingSetCache();
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  std::string living, store;
  // One storey, two rooms side by side (x 0..4550 and 4550..7280, y 0..3640): the living room's ceiling 2,400 with its finish,
  // the store with nothing given.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 3640}}}, {"thickness", 100}, {"height", 2700}});
    living = ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}}).at("id");
    store = ok("create_room", {{"at", {5900, 1800}}, {"name", "納戸"}}).at("id");
    doc::RoomFinish f;
    f.ceiling = "ビニルクロス";
    f.ceilingBase = "石こうボード 9.5";
    f.ceilingHeight = 2400;
    ASSERT_TRUE(m.setRoomFinish(living, f));
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.cache = cache;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::vector<std::string> words(const draw::Sheet& sheet) {
    std::vector<std::string> out;
    for (const auto& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text) out.push_back(i.text);
    return out;
  }
  static int count(const draw::Sheet& sheet, const std::string& part) {
    const auto w = words(sheet);
    return static_cast<int>(std::count_if(w.begin(), w.end(), [&](const std::string& t) { return has(t, part); }));
  }
  static const draw::Sheet* sheet(const doc::DrawingSet& s, const std::string& name) {
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (s.names[k] == name) return &s.sheets[k];
    return nullptr;
  }
};
const std::string kPlan = "1FL 天井伏図";
}  // namespace

TEST_F(Ceiling, TheConstructionSetIsItsOwnAndTheOthersStay) {
  ok("generate_frame", {{"preview", false}, {"expected_revision", m.history().revision()},
                        {"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
  const auto all = set("all"), submit = set("submit"), keep = set("keep"), work = set("construction");
  for (const auto* s : {&all, &submit, &keep})
    for (const auto& n : s->names) EXPECT_FALSE(has(n, "天井伏図")) << n;
  const auto in = [&](const std::string& part) {
    return std::any_of(work.names.begin(), work.names.end(), [&](const std::string& n) { return has(n, part); });
  };
  for (const char* n : {"平面図", "天井伏図", "立面図", "断面詳細図", "小屋伏図", "軸組図", "図面リスト（実施図）", "表紙"}) EXPECT_TRUE(in(n)) << n;
  for (const char* n : {"求積図", "確認申請書", "概要書", "面積の表", "その他の申請", "壁量計算表"}) EXPECT_FALSE(in(n)) << n;
  // Every sheet of the whole set is in the construction set or told as left out on its list.
  std::string list;
  for (std::size_t k = 0; k < work.names.size(); ++k)
    if (has(work.names[k], "図面リスト"))
      for (const auto& t : words(work.sheets[k])) list += t;
  for (const auto& table : work.officeTables)  // lane plainset1: what was left out is told on the office's paper beside the set
    for (const auto& row : table.rows)
      for (const auto& cell : row) list += cell;
  const auto base = [](const std::string& n) { return n.substr(0, n.find("（1/")); };
  for (std::string name : all.names) {
    if (has(name, "図面リスト") || has(name, "/")) continue;
    // Lane workdraw1: each 断面図 is that cut's 断面詳細図 here.
    const std::string section = " 断面図";
    if (name.size() > section.size() && name.rfind(section) == name.size() - section.size()) name.replace(name.size() - section.size(), section.size(), " 断面詳細図");
    EXPECT_TRUE(std::find(work.names.begin(), work.names.end(), name) != work.names.end() || has(list, base(name))) << name;
  }
  EXPECT_TRUE(has(list, "面積の表")) << list;
  // Its own numbers: no number twice; the framing plans S-, the plans A- from 02, one after another.
  std::set<std::string> numbers(work.numbers.begin(), work.numbers.end());
  EXPECT_EQ(numbers.size(), work.numbers.size());
  int a = 1, s = 0;
  for (std::size_t k = 0; k < work.names.size(); ++k) {
    const std::string& number = work.numbers[k];
    if (has(work.names[k], "表紙") || has(work.names[k], "図面リスト")) continue;
    EXPECT_FALSE(has(work.names[k], "着工前に確かめる事")) << number;  // lane plainset1: beside the set
    char want[8];
    if (number.rfind("S-", 0) == 0) std::snprintf(want, sizeof want, "S-%02d", ++s);
    else if (number.rfind("A-", 0) == 0) std::snprintf(want, sizeof want, "A-%02d", ++a);
    else continue;
    EXPECT_EQ(number, want) << work.names[k];
    EXPECT_EQ(has(work.names[k], "小屋伏図") || has(work.names[k], "軸組図") ? number[0] : 'S', 'S') << work.names[k];
    if (has(work.names[k], "天井伏図")) EXPECT_EQ(number[0], 'A');
  }
  EXPECT_GT(s, 0);
}

TEST_F(Ceiling, HeightsAndFinishesAreTheRoomsAndWhatIsNotGivenIsSaid) {
  house();
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_GE(count(*plan, "居間"), 2);  // on the plan and in the table
  EXPECT_GE(count(*plan, "CH=2,400"), 1);
  EXPECT_GE(count(*plan, "C1"), 2);
  EXPECT_GE(count(*plan, "石こうボード 9.5"), 1);
  EXPECT_GE(count(*plan, "CH=未入力"), 1);
  EXPECT_GE(count(*plan, "仕上 未入力"), 1);
  EXPECT_GE(count(*plan, "野縁"), 1);  // said not to be in the model
  EXPECT_EQ(count(*plan, "概略検討用"), 0);
}

TEST_F(Ceiling, WhateverIsOnTheCeilingIsDrawnWithItsDistancesAndNamed) {
  house();
  ok("place_device", {{"kind", "smoke_detector"}, {"position", {1500, 1200, 2390}}, {"mount", "ceiling"}});
  ok("place_device", {{"kind", "supply_vent"}, {"position", {3000, 2500, 2400}}, {"airflow", {1, 0}}});       // on the ceiling by where it is
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {200, 3000, 2100}}, {"airflow", {-1, 0}}});       // high on a wall
  ok("place_device", {{"kind", "floor_hatch"}, {"position", {2500, 600, 0}}});                               // in the floor: not here
  ok("place_device", {{"kind", "heat_detector"}, {"position", {5900, 1500, 2300}}});                         // ceiling or wall: not said
  ok("place_device", {{"kind", "ceiling_hatch"}, {"position", {4000, 700, 2400}}, {"note", "450×450"}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  for (const char* n : {"煙式感知器", "給気口", "換気扇", "熱式感知器", "天井点検口"}) EXPECT_GE(count(*plan, n), 2) << n;  // legend and table
  EXPECT_EQ(count(*plan, "床下点検口"), 0);
  EXPECT_GE(count(*plan, "付け方 未入力"), 1);
  EXPECT_GE(count(*plan, "FL+2,100"), 1);
  EXPECT_GE(count(*plan, "1,440"), 1);  // the detector from the west wall's face (1,500 - 60)
  EXPECT_GE(count(*plan, "1,140"), 1);  // and from the south wall's (1,200 - 60)
  EXPECT_GE(count(*plan, "500"), 1);    // the hatch from the partition's face (4,550 - 50 - 4,000)
  // The hatch at its size: a square of 450.
  const bool square = std::any_of(plan->items.begin(), plan->items.end(), [](const draw::Item& i) {
    return i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4 && std::abs(i.points[0].Distance(i.points[1]) - 450) < 1 &&
           std::abs(i.points[1].Distance(i.points[2]) - 450) < 1;
  });
  EXPECT_TRUE(square);
  // The check of the set finds nothing wrong with it.
  for (const auto& f : doc::checkDrawingSetContents(m.document(), work))
    EXPECT_FALSE(f.severity == "error" && f.sheet < work.names.size() && work.names[f.sheet] == kPlan) << f.kind << ": " << f.text;
  // The floor plan and the permit sets do not draw the hatch.
  const auto all = set("all");
  const draw::Sheet* floor = sheet(all, "1FL 平面図");
  ASSERT_TRUE(floor);
  EXPECT_EQ(count(*floor, "天井点検口"), 0);
}

TEST_F(Ceiling, EveryKindOfDeviceCanBeOnIt) {  // no kinds written down in the drawing (docs/428 P3: lighting is added by a lane of its own)
  house();
  double x = 400;
  std::vector<std::string> labels;
  for (const auto& [kind, label] : doc::Modeler::deviceKinds()) {
    if (const auto* light = doc::lightDeviceKind(kind); light && light->place != "ceiling") continue;  // on a wall or the ground
    if (doc::isSiteDeviceKind(kind)) continue;  // lane exterior3: 表札・ポスト・散水栓: outside, never on a ceiling
    json args{{"kind", kind}, {"position", {x, 1800, 2400}}, {"airflow", {1, 0}}};
    if (doc::isLightDeviceKind(kind)) args.erase("airflow");
    if (kind == "cooking_appliance") args["note"] = "電気 5.8kW";
    ok("place_device", args);
    x += 150;
    if (!doc::isMepDeviceKind(kind)) labels.push_back(label);  // the services' points are the services plans'
  }
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  for (const auto& label : labels) EXPECT_GE(count(*plan, label.substr(0, 12)), 1) << label;
}

TEST_F(Ceiling, AHatchWithNoSizeSaysSo) {
  house();
  ok("place_device", {{"kind", "ceiling_hatch"}, {"position", {4000, 700, 2400}}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_GE(count(*plan, "寸法 未入力"), 1);
}

TEST_F(Ceiling, NoCeilingUnderTheStairsHole) {
  house();
  EXPECT_EQ(count(*sheet(set("construction"), kPlan), "この階の天井はありません"), 0);
  ok("create_stair", {{"path", {{500, 3000}, {3500, 3000}}}, {"base", 0}, {"rise", 2900}, {"width", 900}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_GE(count(*plan, "階段"), 1);
  EXPECT_GE(count(*plan, "この階の天井はありません"), 1);
}

// A store under the stair, longer than the hole over it, keeps its ceiling: the cross is only beside it (例題 H's).
TEST_F(Ceiling, TheHoleStopsAtTheStoreUnderTheStair) {
  house();
  ok("create_wall", {{"points", {{0, 2700}, {4550, 2700}}}, {"thickness", 100}, {"height", 2700}});
  ok("create_room", {{"at", {2000, 3200}}, {"name", "物入"}});
  ok("create_stair", {{"path", {{300, 2300}, {3500, 2300}}}, {"base", 0}, {"rise", 2900}, {"width", 2400}});
  const auto made = set("construction");
  const draw::Sheet* plan = sheet(made, kPlan);
  ASSERT_TRUE(plan);
  // The word at the hole's middle: below the store's wall (y 2,650), so nearer the living room's name than the store's.
  double stair = 0, storeAt = 0;
  for (const auto& i : plan->items) {
    if (i.kind != draw::Item::Kind::Text) continue;
    if (i.text == "階段") stair = i.points.front().Y();
    if (i.text.rfind("物入", 0) == 0) storeAt = i.points.front().Y();
  }
  ASSERT_NE(stair, 0);
  ASSERT_NE(storeAt, 0);
  EXPECT_LT(stair, storeAt - 1000.0);  // the uncut hole's middle is at y 2,300, the cut one's at about 1,875
}

TEST_F(Ceiling, ADroppedPartIsDrawnWithItsHeight) {
  house();
  // A dropped part: a ceiling board at 2,200 in a corner of the living room.
  const std::string board = ok("create_box", {{"origin", {60, 60, 2200}}, {"width", 1200}, {"depth", 900}, {"height", 12}}).at("id");
  ASSERT_TRUE(m.setAttribute({board}, "kind", "ceiling"));
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_GE(count(*plan, "CH=2,200"), 1);
  EXPECT_GE(count(*plan, "高さの変わり目"), 1);  // in the legend
}

TEST_F(Ceiling, ASlopedCeilingSaysItsLowestAndHighestAndWhichWayItFalls) {
  house();
  ok("create_roof", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}});
  // With its 2,400 kept, that is the highest it goes and this roof is all over it: flat.
  ok("set_room_finish", {{"id", living}, {"ceiling_shape", "sloped"}});
  EXPECT_EQ(count(*sheet(set("construction"), kPlan), "〜"), 0);
  ok("set_room_finish", {{"id", living}, {"ceiling_shape", "sloped"}, {"ceiling_height", 0}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_GE(count(*plan, "〜"), 1) << [&] { std::string t; for (const auto& w : words(*plan)) t += w + "|"; return t; }();
  EXPECT_GE(count(*plan, "矢印の先が低い"), 1);
}

TEST_F(Ceiling, TheCommandsTakeTheChoice) {
  house();
  const json checked = ok("check_drawing_set", {{"purpose", "construction"}, {"content", true}});
  EXPECT_TRUE(checked.contains("errors"));
  EXPECT_FALSE(call("check_drawing_set", {{"purpose", "work"}}).value("ok", true));
  // Kept as the project's choice (the 図面一式 window's), the permit's intake still held against the application's sheets.
  ok("set_drawing_choices", {{"drawing_set_purpose", "construction"}});
  EXPECT_EQ(doc::drawingChoices(m.document()).drawingSetPurpose, "construction");
  EXPECT_TRUE(call("permit_intake_review").value("ok", false));
  EXPECT_FALSE(call("permit_intake_review", {{"purpose", "construction"}}).value("ok", true));
}

// Together with lane light1: a wall's air conditioner lies along its wall; the outlets and switches are the 電灯・コンセント図's.
TEST_F(Ceiling, AnAirConditionerLiesAlongItsWallAndOutletsAreNotOnIt) {
  house();
  ok("place_device", {{"kind", "ac_indoor"}, {"position", {2000, 100, 0}}});
  ok("place_device", {{"kind", "outlet"}, {"position", {1000, 100, 0}}, {"height", 2150}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_EQ(count(*plan, "コンセント"), 0);
  EXPECT_GE(count(*plan, "エアコン"), 1);
  bool along = false;
  for (const auto& l : doc::lightDevicesIn(m.document()))
    if (l.kind == "ac_indoor") along = l.front && std::abs(l.front->Y()) > 0.99;
  ASSERT_TRUE(along);
  int lying = 0, across = 0;
  for (const draw::Item& i : plan->items)
    if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4) {
      const double w = std::abs(i.points[2].X() - i.points[0].X()), h = std::abs(i.points[2].Y() - i.points[0].Y());
      const double s = plan->scale, lo = std::min(w, h) / s, hi = std::max(w, h) / s;
      if (hi / std::max(lo, 1e-9) > 2.0 && hi > 5.0 && hi < 12.0 && lo > 1.0 && lo < 4.0) ++(w > h ? lying : across);
    }
  EXPECT_GE(lying, 1);
  (void)across;  // the legend's sample
}

TEST_F(Ceiling, NoLightIsProposedUnderTheStairsHole) {
  house();
  const auto lights = [&] {
    int n = 0;
    for (const auto& room : doc::Modeler::roomsIn(m.document()))
      if (const auto p = doc::proposeRoomDevices(m.document(), room.id))
        for (const auto& r : p->rows)
          if (r.kind == "ceiling_light" || r.kind == "downlight")
            if (r.position.X() > 500 && r.position.X() < 3500 && r.position.Y() > 0 && r.position.Y() < 4500) ++n;
    return n;
  };
  ASSERT_GE(lights(), 1);
  ok("create_stair", {{"path", {{500, 2250}, {3500, 2250}}}, {"base", 0}, {"rise", 2900}, {"width", 3600}});
  EXPECT_EQ(lights(), 0);
}

// 例題 H: the unit proposed for a room was put over the room's supply vent.
TEST_F(Ceiling, TheAirConditionerIsProposedClearOfTheVents) {
  house();
  const auto unit = [&]() -> std::optional<gp_Pnt> {
    const auto p = doc::proposeRoomDevices(m.document(), living);
    if (p)
      for (const auto& r : p->rows)
        if (r.kind == "ac_indoor") return r.position;
    return std::nullopt;
  };
  const auto before = unit();
  ASSERT_TRUE(before);
  ok("place_device", {{"kind", "supply_vent"}, {"position", {before->X(), before->Y(), 2100}}, {"airflow", {1, 0}}});
  const auto after = unit();
  ASSERT_TRUE(after);
  EXPECT_GT(gp_Pnt2d(before->X(), before->Y()).Distance(gp_Pnt2d(after->X(), after->Y())), 450.0);
}

// Lane workfix2 (例題N): the light proposed for a room was put on the room's detector, both in the very middle.
TEST_F(Ceiling, TheLightsAreProposedClearOfTheDetectors) {
  house();
  const auto lights = [&] {
    std::vector<gp_Pnt> at;
    if (const auto p = doc::proposeRoomDevices(m.document(), living))
      for (const auto& r : p->rows)
        if (r.kind == "ceiling_light" || r.kind == "downlight") at.push_back(r.position);
    return at;
  };
  const auto before = lights();
  ASSERT_FALSE(before.empty());
  const gp_Pnt middle = before.front();
  // A hatch in the floor under it is not in the way.
  ok("place_device", {{"kind", "floor_hatch"}, {"position", {middle.X(), middle.Y(), 0}}});
  ASSERT_EQ(lights().size(), before.size());
  EXPECT_LT(lights().front().Distance(middle), 1.0);
  ok("place_device", {{"kind", "smoke_detector"}, {"position", {middle.X(), middle.Y(), middle.Z() - 50}}});
  const auto after = lights();
  ASSERT_EQ(after.size(), before.size());
  for (std::size_t i = 0; i < after.size(); ++i) {
    EXPECT_GE(gp_Pnt2d(after[i].X(), after[i].Y()).Distance(gp_Pnt2d(middle.X(), middle.Y())), 699.0);
    // The row is moved as one.
    EXPECT_LT(gp_Vec(before[i], after[i]).Subtracted(gp_Vec(before[0], after[0])).Magnitude(), 1.0);
  }
  // On the sheet neither's words are on the other's.
  ok("apply_room_devices", {{"room", living}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  for (const auto& f : draw::checkSheet(*plan)) EXPECT_FALSE(f.kind == "text_on_text" && f.text.find("煙") != std::string::npos) << f.text;
}

TEST_F(Ceiling, TheLegendsAirConditionerLiesDown) {
  house();
  ok("place_device", {{"kind", "ac_indoor"}, {"position", {2000, 100, 0}}});
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  for (const draw::Item& i : plan->items) {
    if (i.kind != draw::Item::Kind::Text || i.text != "AC") continue;
    EXPECT_NEAR(std::abs(std::sin(i.angle)), 0.0, 1e-6);  // one on the plan, one in the legend: both level
  }
}

// The parts' symbols (BuildUps.h): one ceiling, one symbol through the building, on the plans, the 矩計図 and the table.
TEST_F(Ceiling, TheBuildUpsHaveOneSymbolThroughTheBuilding) {
  house();
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});
  const std::string up = ok("create_room", {{"at", {2000, 1800}}, {"base", 2900}, {"name", "洋室"}}).at("id");
  doc::RoomFinish f;
  f.floor = "フローリング";
  f.ceiling = "木羽目板";
  f.ceilingBase = "石こうボード 9.5";
  f.ceilingHeight = 2400;
  ASSERT_TRUE(m.setRoomFinish(up, f));
  const auto codes = doc::ceilingCodes(m.document());
  ASSERT_TRUE(codes.count(living) && codes.count(up));
  EXPECT_EQ(codes.at(living), "C1");
  EXPECT_EQ(codes.at(up), "C2");  // it was C1 again on the 2FL's plan
  const auto table = doc::buildUpTable(m.document());
  std::set<std::string> seen;
  std::set<std::string> made;
  for (const auto& row : table.rows) {
    EXPECT_TRUE(seen.insert(row[0]).second) << row[0];
    if (row[0][0] == 'W') EXPECT_TRUE(made.insert(row[2] + "|" + row[4]).second) << row[2];  // one build-up, one symbol
  }
  EXPECT_TRUE(seen.count("C1") && seen.count("C2") && seen.count("FF1"));
  const auto work = set("construction");
  // (lane drawpolish3: with the table before it on one sheet when both are small)
  EXPECT_TRUE(std::any_of(work.names.begin(), work.names.end(), [](const std::string& n) { return n.find("部位の構成表") != std::string::npos; }));
  const draw::Sheet* section = sheet(work, "矩計図");
  ASSERT_TRUE(section);
  EXPECT_GE(count(*section, " 天井"), 1);
  EXPECT_EQ(sheet(work, "矩計図　各部の構成・仕上げ"), nullptr);
  // The other sets are as they were.
  const auto all = set("all");
  EXPECT_EQ(sheet(all, "部位の構成表"), nullptr);
}

// Lane ceiling2 (docs/lanes/ceiling2.md): each finish its own pattern, its row in the legend with its name.
namespace {
int patternLines(const draw::Sheet& sheet, const std::string& code) {
  return static_cast<int>(std::count_if(sheet.items.begin(), sheet.items.end(),
                                        [&](const draw::Item& i) { return i.legend == draw::kCeilingPatternLegend + code; }));
}
}  // namespace

TEST_F(Ceiling, EachFinishHasItsPatternAndItsNameInTheLegend) {
  house();
  {
    const auto work = set("construction");
    const draw::Sheet* plan = sheet(work, kPlan);
    ASSERT_TRUE(plan);
    EXPECT_GT(patternLines(*plan, "C1"), 10);
    EXPECT_EQ(count(*plan, "C1　ビニルクロス"), 1);
    EXPECT_EQ(count(*plan, "天井の仕上 未入力（模様なし）"), 1);  // the store's
    // Only in the living room (its faces x 60..4500, y 60..3580) and the legend: none over the store, which has no finish.
    double x0 = 1e300, x1 = -1e300;
    std::vector<double> centre;
    for (const auto& i : plan->items)
      if (i.kind == draw::Item::Kind::Text && i.text == "納戸") centre.push_back(i.points.front().X());
    ASSERT_FALSE(centre.empty());
    double livingAt = 1e300;
    for (const auto& i : plan->items)
      if (i.kind == draw::Item::Kind::Text && i.text == "居間") livingAt = std::min(livingAt, i.points.front().X());
    for (const auto& i : plan->items)
      if (i.legend == draw::kCeilingPatternLegend + std::string("C1") && std::abs(i.points[0].Y() - i.points[1].Y()) < 4000 &&
          i.points[0].Distance(i.points[1]) > 300)  // the plan's, not the legend's sample
        for (const auto& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
    EXPECT_NEAR(x1 - x0, 4440, 30);  // the room's inside, no more
    EXPECT_GT(*std::min_element(centre.begin(), centre.end()), livingAt);
    // Read in black and white: the lines are grey, none coloured; and the words stand on white.
    for (const auto& i : plan->items)
      if (draw::isFloorPattern(i)) EXPECT_TRUE(((i.rgb >> 16) & 255) == ((i.rgb >> 8) & 255) && ((i.rgb >> 8) & 255) == (i.rgb & 255));
  }
  doc::RoomFinish f;
  f.ceiling = "ビニルクロス";  // the same name on another board: another symbol, told apart in the legend
  f.ceilingBase = "耐水石こうボード 9.5";
  f.ceilingHeight = 2200;
  ASSERT_TRUE(m.setRoomFinish(store, f));
  const auto work = set("construction");
  const draw::Sheet* plan = sheet(work, kPlan);
  ASSERT_TRUE(plan);
  EXPECT_GT(patternLines(*plan, "C1"), 10);
  EXPECT_GT(patternLines(*plan, "C2"), 5);
  EXPECT_GE(count(*plan, "（下地 耐水石こうボード 9.5"), 1);  // the row may go on on a second line
  EXPECT_EQ(count(*plan, "（模様なし）"), 0);
  // The application's sets have none of it.
  for (const char* purpose : {"all", "submit", "keep"})
    for (const auto& s : set(purpose).sheets)
      for (const auto& i : s.items) ASSERT_FALSE(i.legend.rfind(draw::kCeilingPatternLegend, 0) == 0) << purpose;
}

// Every symbol's pattern is another, past the last kind too.
TEST(CeilingPattern, NoTwoAreAlike) {
  const std::vector<std::vector<gp_Pnt2d>> room{{{0, 0}, {5000, 0}, {5000, 4000}, {0, 4000}}};
  std::set<std::string> seen;
  for (int k = 0; k < 30; ++k) {
    const auto lines = doc::ceilingPattern(k, room, {}, 50);
    EXPECT_GT(lines.size(), 8u) << k;
    std::string all;
    for (const auto& i : lines)
      for (const auto& p : i.points) all += std::to_string(std::llround(p.X())) + "," + std::to_string(std::llround(p.Y())) + ";";
    EXPECT_TRUE(seen.insert(all).second) << k;
  }
  // None inside a hole, none outside the room (an L).
  const std::vector<std::vector<gp_Pnt2d>> l{{{0, 0}, {5000, 0}, {5000, 2000}, {2000, 2000}, {2000, 4000}, {0, 4000}}};
  const std::vector<std::vector<gp_Pnt2d>> hole{{{500, 500}, {1500, 500}, {1500, 1500}, {500, 1500}}, {{1000, 1000}, {1800, 1000}, {1800, 1800}, {1000, 1800}}};
  for (int k = 0; k < 12; ++k)
    for (const auto& i : doc::ceilingPattern(k, l, hole, 50)) {
      const gp_Pnt2d c((i.points[0].XY() + i.points[1].XY()) / 2);
      EXPECT_TRUE(c.X() > -1 && c.Y() > -1 && c.X() < 5001 && c.Y() < 4001 && !(c.X() > 2001 && c.Y() > 2001)) << k;
      EXPECT_FALSE(c.X() > 501 && c.X() < 1499 && c.Y() > 501 && c.Y() < 1499) << k;
      EXPECT_FALSE(c.X() > 1001 && c.X() < 1799 && c.Y() > 1001 && c.Y() < 1799) << k;
    }
}

// A house of two storeys with a toilet too small for its words: on both plans the same finish has the same pattern, and the
// toilet's words are outside its room, on a leader.
TEST_F(Ceiling, ASmallRoomsWordsGoOutOnALeaderOnBothStoreys) {
  house();
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});
  const std::string up = ok("create_room", {{"at", {2000, 1000}}, {"base", 2900}, {"name", "洋室"}}).at("id");
  doc::RoomFinish f;
  f.ceiling = "ビニルクロス";
  f.ceilingBase = "石こうボード 9.5";
  f.ceilingHeight = 2400;
  ASSERT_TRUE(m.setRoomFinish(up, f));
  for (const double base : {0.0, 2900.0}) {  // 910 x 1,365 in the store's corner, its ceiling another
    ok("create_wall", {{"points", {{6370, 0}, {6370, 1365}, {7280, 1365}}}, {"thickness", 100}, {"height", 2700}, {"base", base}});
    const std::string wc = ok("create_room", {{"at", {6820, 700}}, {"base", base}, {"name", "トイレ"}}).at("id");
    f.ceiling = "化粧石こうボード";
    ASSERT_TRUE(m.setRoomFinish(wc, f));
    ok("place_device", {{"kind", "exhaust_fan"}, {"position", {6820, 700, base + 2400}}, {"airflow", {1, 0}}});
  }
  const auto work = set("construction");
  for (const std::string name : {"1FL 天井伏図", "2FL 天井伏図"}) {
    const draw::Sheet* plan = sheet(work, name);
    ASSERT_TRUE(plan) << name;
    EXPECT_GT(patternLines(*plan, "C1"), 10) << name;
    EXPECT_GT(patternLines(*plan, "C2"), 0) << name;
    const draw::Item* words = nullptr;
    for (const auto& i : plan->items)
      if (i.kind == draw::Item::Kind::Text && i.text == "トイレ C2 CH=2,400") words = &i;
    ASSERT_TRUE(words) << name;
    // A leader of the words' pen ends by them, beside or over them.
    const bool led = std::any_of(plan->items.begin(), plan->items.end(), [&](const draw::Item& i) {
      return i.pen == draw::Pen::Text && i.kind == draw::Item::Kind::Line &&
             std::any_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) {
               return std::abs(p.X() - words->points[0].X()) < 25.0 * plan->scale && std::abs(p.Y() - words->points[0].Y()) < 4.0 * plan->scale;
             });
    });
    EXPECT_TRUE(led) << name;
    // Lane workfix1: out through its own outer walls (its right and its foot), not over the room beside or above it.
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for (const auto& i : plan->items)
      if (i.legend == draw::kCeilingPatternLegend + std::string("C2"))
        for (const auto& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
    const double g = 3.0 * plan->scale;
    for (const auto& i : plan->items)
      if (i.pen == draw::Pen::Text && i.kind == draw::Item::Kind::Line && i.points.size() == 2)
        for (int k = 0; k <= 50; ++k) {
          const gp_Pnt2d p(i.points[0].XY() + (i.points[1].XY() - i.points[0].XY()) * (k / 50.0));
          if (p.X() > x0 - 6370 && p.X() < x1 && p.Y() < y0 + 3640 && p.Y() > y0)
            EXPECT_TRUE(p.X() > x0 - g && p.Y() < y1 + g) << name << " " << p.X() - x0 << " " << p.Y() - y0;
        }
    for (const auto& finding : draw::checkSheet(*plan))
      EXPECT_FALSE(finding.kind == "text_on_text" || finding.kind == "line_through_text") << name << " " << finding.text << " / " << finding.other;
  }
}
