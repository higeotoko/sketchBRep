// Lane housefix2 (docs/lanes/housefix2.md): what two papers of one house said differently, or no paper said at all
// (docs/lanes/houses2.md §6: 4, 6, 7, 8, 9, 10, 13 and 「足りない・食い違う」).
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/AtticVent.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/HouseWords.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/OpeningSwing.h"
#include "sbr/doc/OtherColumns.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct Housefix2 : testing::Test {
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
  static json rect(const char* name, double x0, double y0, double x1, double y1, json openings = json::array()) {
    return {{"name", name}, {"rect", {x0 * M, y0 * M, x1 * M, y1 * M}}, {"openings", openings}};
  }
  // The example houses as saved (two storeys with a void: k, one storey: j).
  void open(const std::string& name) {
    const Status s = loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr");
    ASSERT_TRUE(s) << s.message();
  }
};
std::string words(const draw::Table& t) {
  std::string out;
  for (const auto& r : t.rows) {
    for (const auto& c : r) out += c + "｜";
    out += "\n";
  }
  for (const auto& n : t.notes) out += n + "\n";
  return out;
}
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
const std::vector<std::string>* rowOf(const draw::Table& t, const std::string& what) {
  for (const auto& r : t.rows)
    for (const auto& c : r)
      if (has(c, what)) return &r;
  return nullptr;
}
}  // namespace

// 6: 内開き・外開き are said from the room the door is for, whichever face of the wall it was cut from.
TEST_F(Housefix2, ADoorsWayIsSaidFromTheRoomItIsFor) {
  const auto fitting = [&](const char* hostSide, const char* swing) {
    Modeler model;
    api::CommandApi on{model};
    const auto call = [&](const std::string& command, const json& args) {
      const json r = json::parse(on.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << command << r.dump().substr(0, 800);
      return r.value("result", json::object());
    };
    json door = {{"name", "戸"}, {"kind", "door"}, {"width", 780}, {"height", 2000}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", swing}}}};
    json hall = rect("廊下", 0, 0, 4, 2), toilet = rect("トイレ", 0, 2, 4, 4);
    if (std::string(hostSide) == "hall") door["to"] = "トイレ", hall["openings"].push_back(door);
    else door["to"] = "廊下", toilet["openings"].push_back(door);
    call("layout_storey", {{"base", 0}, {"height", 2700}, {"rooms", {hall, toilet}}});
    const OpeningSchedule s = openingSchedule(model.document());
    EXPECT_EQ(s.rows.size(), 1u);
    if (s.rows.empty()) return std::string();
    const OpeningRow& r = s.rows.front();
    // the leaf's side: north (the toilet's) or south
    const bool north = (r.normal.Y() > 0) == r.swingToFace.value_or(false);
    EXPECT_EQ(has(r.fitting, "内開き"), north) << r.fitting;
    EXPECT_NE(has(r.fitting, "内開き"), has(r.fitting, "外開き"));
    return r.fitting;
  };
  for (const char* host : {"hall", "toilet"}) {
    const std::string in = fitting(host, "in"), out = fitting(host, "out");
    EXPECT_NE(has(in, "内開き"), has(out, "内開き"));
  }
  // names not on the screen's list were written in English
  const std::string folding = json{{"type", "folding"}, {"fold", "right"}, {"swing", "in"}}.dump();
  const std::string unequal = json{{"type", "swing_unequal"}, {"hinge", "right"}, {"swing", "out"}, {"child", 400}}.dump();
  EXPECT_EQ(swingFittingName(folding, false), "折れ戸 内開き");
  EXPECT_EQ(swingFittingName(unequal, true), "親子開き 内開き（子扉 400）");
  EXPECT_EQ(swingWords("左吊元・外開き", true), "左吊元・内開き");
  EXPECT_EQ(swingWords("左吊元・外開き", false), "左吊元・外開き");
}

// 4 and 13: the columns outside the N value and the hold-downs' bolts are on the 接合金物の一覧; 未入力 until given.
TEST_F(Housefix2, EveryColumnsJointsAreOnTheHardwareList) {
  open("j");
  const OtherColumnJoints joints = otherColumnJoints(m.document());
  EXPECT_GT(joints.columns.size(), 5u);
  std::string list = words(jointHardwareTable(m.document()));
  EXPECT_TRUE(has(list, "耐力壁の付かない柱")) << list.substr(0, 3000);
  if (joints.known()) return;
  EXPECT_TRUE(has(otherColumnNote(m.document()), "未入力"));
  ASSERT_TRUE(m.setStructuralSpecs([&] {
    StructuralSpecs s = structuralSpecsOf(m.document());
    s.otherColumnJoint = "短ほぞ差し・かすがい打ち";
    return s;
  }()));
  EXPECT_FALSE(has(otherColumnNote(m.document()), "未入力")) << otherColumnNote(m.document());
  EXPECT_TRUE(has(words(jointHardwareTable(m.document())), "短ほぞ差し・かすがい打ち"));
}

// 13: a house with hold-downs has their bolts there, as many as its feet need (a house without them, none).
TEST_F(Housefix2, AHoldDownsBoltIsOnTheHardwareList) {
  open("j");
  EXPECT_TRUE(holdDownBoltRows(m.document()).empty());
  open("k");
  const auto rows = holdDownBoltRows(m.document());
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_GE(std::stoi(rows[0][2]), 1);
  const std::string list = words(jointHardwareTable(m.document()));
  EXPECT_TRUE(has(list, rows[0][1])) << list.substr(0, 3000);
}

// 7: the air of a 吹抜け is the room's under it.
TEST_F(Housefix2, TheAirOfAVoidIsOfTheRoomUnderIt) {
  open("k");
  const RoomSchedule rooms = roomSchedule(m.document());
  const RoomRow *ldk = nullptr, *hole = nullptr;
  for (const RoomRow& r : rooms.rows) {
    if (has(r.name, "LDK")) ldk = &r;
    if (namedAsVoid(r.name)) hole = &r;
  }
  ASSERT_TRUE(ldk && hole);
  ASSERT_EQ(ldk->voids.size(), 1u);
  EXPECT_NEAR(ldk->voids[0].areaM2, hole->centreArea / 1e6, 0.01);
  EXPECT_GT(ldk->voids[0].heightM, hole->ceilingHeight / 1000.0);  // and the floor's own depth
  EXPECT_NEAR(roomAirVolume(*ldk), ldk->centreArea / 1e6 * ldk->ceilingHeight / 1000.0 + ldk->voids[0].volume(), 1e-6);
  EXPECT_FALSE(hole->voidOver.empty());
  // a room with nothing over it: as before
  for (const RoomRow& r : rooms.rows)
    if (r.voids.empty() && r.closed && r.ceilingHeight > 0 && &r != hole)
      EXPECT_NEAR(roomAirVolume(r), r.centreArea / 1e6 * r.ceilingHeight / 1000.0, 1e-6) << r.name;
}

// 8: the earth floor of a part of a room has its row in the finish schedule.
TEST_F(Housefix2, APartsEarthFloorHasItsFinish) {
  open("k");
  const auto row = [&] {
    const draw::Table t = scheduleTable(m.document(), 3);
    const auto* r = rowOf(t, "（土間）");
    std::string out;
    if (r)
      for (const auto& c : *r) out += c + "｜";
    return out;
  };
  EXPECT_TRUE(has(row(), "未入力")) << row();
  const json floors = ok("earth_floors");
  std::string room;
  for (const auto& f : floors.at("earth_floors"))
    if (!f.value("whole", true)) room = f.at("room");
  ASSERT_FALSE(room.empty());
  ok("set_earth_floor_finish", {{"room", room}, {"finish", "磁器質タイル 300角"}, {"skirting", "タイル H60"}});
  EXPECT_TRUE(has(row(), "磁器質タイル 300角")) << row();
  EXPECT_TRUE(has(row(), "タイル H60")) << row();
  EXPECT_TRUE(ok("earth_floors").dump().find("磁器質タイル") != std::string::npos);
  ok("undo");
  EXPECT_FALSE(has(row(), "磁器質タイル"));
}

// base501 (例題F): the drains through the strip foundation's stems are told, with what is not given.
TEST_F(Housefix2, ThePipesThroughTheFoundationAreTold) {
  open("f");
  auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
  spec.paperScale = 50;
  spec.workInFull = true;
  const auto v = draw::makeView(m.document(), spec);
  ASSERT_TRUE(v) << (v ? "" : v.error());
  // Lane elevparts1: numbered on the plan, each with its place in the table beside it.
  std::string note;
  for (const std::string& n : v->calculationNotes)
    if (n.rfind("S1〜：配管が基礎を貫く所", 0) == 0) note = n;
  EXPECT_NE(note, "");
  for (const std::string& n : v->leftOutWords) note += n;  // lane plainframe1 (10): what is open is in the check's list
  EXPECT_NE(note.find("径 未入力"), std::string::npos) << note;
  EXPECT_NE(note.find("補強筋 未入力"), std::string::npos) << note;
  const std::string table = words(pipeSleeveTable(m.document()));
  EXPECT_NE(table.find("X1・Y8"), std::string::npos) << table;
  EXPECT_NE(table.find("排水"), std::string::npos) << table;
}

// base501: the foam round the foundation is not drawn, nor told in the legend, as the fibre's.
TEST_F(Housefix2, TheFoundationsFoamIsNotTheFibresZigzag) {
  open("h");
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(1400, 2000, 0), gp_Dir(-1, 0, 0));
  spec.paperScale = 30;
  spec.hatchScale = 30;
  const auto v = draw::makeView(m.document(), spec);
  ASSERT_TRUE(v) << (v ? "" : v.error());
  EXPECT_FALSE(v->stemInsulationAt.empty());
  EXPECT_TRUE(v->hatchPatterns.count(6));
}

// 9: a pipe that only comes up to a fixture is on that storey's sheet, and the basins the drains go to are on the lowest one's.
TEST_F(Housefix2, ThePipeOfAnUpperToiletIsOnItsStorey) {
  open("k");
  std::map<std::string, double> floors;
  for (const auto& l : m.document().settings().levels)
    if (isFloorLevelName(l.name)) floors[l.name.substr(l.name.size() - 3)] = l.elevation;
  ASSERT_EQ(floors.size(), 2u);
  const auto view = [&](double z) {
    draw::ViewSpec spec;
    spec.kind = draw::ViewKind::Plan;
    spec.mep = true;
    spec.paperScale = 100;
    spec.frame = gp_Ax3(gp_Pnt(0, 0, z + 1100), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
    spec.depth = 1500;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    return v ? *v : draw::View();
  };
  const auto count = [](const draw::View& v, const char* word) {
    return std::count_if(v.bracingMarks.begin(), v.bracingMarks.end(), [&](const auto& k) { return has(k.text, word); });
  };
  const draw::View upper = view(floors.at("2FL")), lower = view(floors.at("1FL"));
  EXPECT_GE(count(upper, "下の階から立上り"), 1);
  // base500: the sheet under it says where that pipe goes on to, and the stack's own run down there is that storey's.
  EXPECT_GE(count(lower, "上の階へ"), 1);
  EXPECT_EQ(count(lower, "下の階"), 0);
  int fromStack = 0;
  for (const auto& r : drainCalculation(m.document())) {
    const bool stack = r.section.find("排水立て管") == 0, toStack = r.section.find("→ 排水立て管") != std::string::npos;
    fromStack += stack;
    if (stack) EXPECT_TRUE(has(r.level, "1FL")) << r.section << r.level;
    if (toStack) EXPECT_TRUE(has(r.level, "2FL")) << r.section << r.level;
  }
  EXPECT_GE(fromStack, 1);
  EXPECT_TRUE(std::any_of(upper.items.begin(), upper.items.end(), [](const draw::Item& i) { return has(i.legend, "給水"); }));
  std::size_t basins = 0;
  for (const DrainBasin& b : drainBasins(m.document()))
    basins += std::any_of(lower.bracingMarks.begin(), lower.bracingMarks.end(), [&](const auto& k) { return k.text == b.name; });
  EXPECT_GE(basins, 1u);
}

// 10: the roof space over an insulated ceiling: its ventilation given, or 未入力; nothing for a house without such a ceiling.
TEST_F(Housefix2, TheAtticsVentilationIsSaidOrNotGiven) {
  EXPECT_FALSE(atticVentOf(m.document()));
  open("j");
  const auto before = atticVentOf(m.document());
  ASSERT_TRUE(before);
  EXPECT_FALSE(before->given);
  EXPECT_TRUE(has(before->words, "未入力")) << before->words;
  ASSERT_TRUE(m.setStructuralSpecs([&] {
    StructuralSpecs s = structuralSpecsOf(m.document());
    s.atticVent = "軒裏給気・棟排気";
    return s;
  }()));
  const auto after = atticVentOf(m.document());
  ASSERT_TRUE(after);
  EXPECT_TRUE(after->given);
  EXPECT_TRUE(has(after->words, "軒裏給気・棟排気"));
}

// A house of one storey has no 5 m line; one of two has both.
TEST_F(Housefix2, OneStoreyHasNoFiveMetreLine) {
  open("j");
  const FireSpreadStudy one = fireSpreadStudy(m.document(), true);
  EXPECT_FALSE(one.limits3.IsNull());
  EXPECT_TRUE(one.limits5.IsNull());
  open("k");
  const FireSpreadStudy two = fireSpreadStudy(m.document(), true);
  EXPECT_FALSE(two.limits5.IsNull());
}

// The works outside given are on the application's site plan, and the building there is its outer walls alone.
TEST_F(Housefix2, TheSitePlanHasTheWorksOutside) {
  open("k");
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::SitePlan;
  spec.paperScale = 100;
  spec.frame = gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
  const auto v = draw::makeView(m.document(), spec);
  ASSERT_TRUE(v) << v.error();
  const auto marked = [&](const char* word) {
    return std::any_of(v->bracingMarks.begin(), v->bracingMarks.end(), [&](const auto& k) { return has(k.text, word); }) ||
           std::any_of(v->items.begin(), v->items.end(), [&](const draw::Item& i) { return has(i.text, word); });
  };
  EXPECT_TRUE(marked("駐車"));
  // Lane siteplan1: the approach is thin lines; its word only where it fits inside, and no legend row (the 外構図 has both).
  EXPECT_FALSE(std::any_of(v->items.begin(), v->items.end(), [](const draw::Item& i) { return has(i.legend, "外構"); }));
}

// Words: a 寄棟 has no けらば; the end strips of the 四分割 by the compass; the 機器表 with what the plans have; an IH alone is no fire.
TEST_F(Housefix2, TheSmallWordsAgree) {
  open("j");
  bool hip = false;
  for (const Object& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "roof" && !roofHasVerge(o)) hip = true;
  EXPECT_TRUE(hip);
  EXPECT_TRUE(has(words(scheduleTable(m.document(), 4)), "けらば無し"));
  const draw::Table machines = equipmentTable(m.document());
  EXPECT_TRUE(rowOf(machines, "レンジフード")) << words(machines);
  EXPECT_TRUE(rowOf(machines, "一式（")) << words(machines);
  Modeler bare;
  EXPECT_EQ(stripSideWord(bare.document(), "X", "low"), "図の下側");
  EXPECT_EQ(stripSideWord(bare.document(), "Y", "high"), "図の右側");
  open("k");
  const PermitCheck fire = interiorFireCheck(m.document());
  EXPECT_EQ(fire.state, "要確認") << fire.details;  // lane housemerge1: the authorities differ on an IH alone
  EXPECT_TRUE(fire.attention);
  EXPECT_TRUE(fire.targets.empty());  // (no 準不燃 asked of its finishes)
  EXPECT_TRUE(has(fire.details, "申請先に確かめる"));
}

// A kitchen with electric appliances only: the finish schedule says why it has no 内装制限. And the application set has none
// of the program's places.
TEST_F(Housefix2, WhatIsLeftOutSaysWhy) {
  open("k");
  const draw::Table t = scheduleTable(m.document(), 3);
  EXPECT_TRUE(std::any_of(t.notes.begin(), t.notes.end(), [](const std::string& n) { return has(n, "電気のこんろ等だけの室") && has(n, "申請先に確かめる"); }));
  EXPECT_EQ(asSubmittedCalculation("配管・配線の経路は未入力（設備 ▸ 配管を引く／経路の案を出す）。"), "配管・配線の経路は未入力。");
  EXPECT_EQ(asSubmittedCalculation("留め方：未入力（構造の仕様「柱」、又は接合金物で入れる）。"), "留め方：未入力。");
  EXPECT_EQ(asSubmittedCalculation("出典（構造の仕様の表）。"), "出典（構造の仕様の表）。");
}

// The range hood of the plan is on the elevation of the wall it is on, and on that one only.
TEST_F(Housefix2, TheRangeHoodIsOnItsWall) {
  open("k");
  int hoods = 0;
  for (const auto& d : Modeler::devicesIn(m.document())) hoods += d.kind == "range_hood";
  ASSERT_EQ(hoods, 1);
  int marks = 0, notes = 0;
  for (const InteriorDetailSheet& s : interiorDetailSheets(m.document(), "A3")) {
    const int before = marks;
    for (const draw::Item& i : s.view.items) marks += i.kind == draw::Item::Kind::Text && has(i.text, "レンジフード H");
    if (marks == before) continue;  // (the ring's note is of the vents too: on their sheets as well)
    for (const std::string& n : s.view.calculationNotes) notes += has(n, "レンジフードの＋") || (has(n, "○に×は") && has(n, "レンジフード"));
  }
  EXPECT_EQ(marks, 1);
  EXPECT_EQ(notes, 1);
}

// docs/lanes/codereview17.md: the joints' figures and the 接合金物の一覧 are of one house: a product given is not 「未選定」 on the figures,
// and a mark that the columns outside the N value calculation have too counts theirs.
TEST_F(Housefix2, TheJointFiguresSayTheProductAndEveryColumn) {
  open("k");
  const auto text = [&] {
    std::string out;
    for (const auto& v : jointDetailViews(m.document())) {
      for (const auto& i : v.items)
        if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
      for (const auto& n : v.calculationNotes) out += n + "\n";
    }
    return out;
  };
  const OtherColumnJoints none = otherColumnJoints(m.document());
  ASSERT_FALSE(none.columns.empty());
  std::string mark;  // the one most heads have: its line says how many, not where
  const json n = ok("column_n_values");
  std::map<std::string, int> heads;
  for (const auto& c : n.at("columns"))
    if (const std::string head = c.value("head", std::string()); head.rfind("(", 0) == 0) ++heads[head];
  for (const auto& [name, count] : heads)
    if (mark.empty() || count > heads[mark]) mark = name;
  ASSERT_FALSE(mark.empty());
  EXPECT_TRUE(has(text(), "製品は未選定"));
  ok("set_joint_products", {{"items", {{{"mark", mark}, {"product", "架空の金物 Z1"}, {"source", "架空のカタログ"}}}}});
  EXPECT_TRUE(has(text(), "架空の金物 Z1")) << text();
  EXPECT_FALSE(has(text(), "製品は未選定")) << text();
  // The columns with no bearing wall: their marks are in the count.
  const auto places = [&] {  // 「…か所」 of the figures of that mark
    int all = 0;
    const std::string drawn = text(), what = " か所";
    for (std::size_t at = drawn.find(what); at != std::string::npos; at = drawn.find(what, at + 1)) {
      std::size_t from = at;
      while (from > 0 && std::isdigit(static_cast<unsigned char>(drawn[from - 1]))) --from;
      const std::size_t line = drawn.rfind('\n', at) + 1;
      if (has(drawn.substr(line, at - line), "柱頭：")) all += std::stoi(drawn.substr(from, at - from));
    }
    return all;
  };
  const int before = places();
  json items = json::array();
  for (std::size_t k = 0; k < 2 && k < none.columns.size(); ++k)
    items.push_back({{"at", {none.columns[k].x, none.columns[k].y}}, {"floor", none.columns[k].floorId}, {"end", "head"}, {"mark", mark}});
  ok("set_column_joints", {{"items", items}});
  ASSERT_EQ(otherColumnJoints(m.document()).heads[mark], static_cast<int>(items.size()));
  EXPECT_EQ(places(), before + static_cast<int>(items.size())) << text();
}
