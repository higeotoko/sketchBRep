// Lane light1 (docs/lanes/light1.md): the lights, switches, outlets and air conditioners: where each kind goes, a row of
// them, a room's proposal, the switches' letters, the 電灯・コンセント図 with a legend of only what is on it, and the permit
// sets just as they were.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
// A small house of one storey and an empty upper level: a living room (left), a hall and a toilet (right).
class Lighting : public ::testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 2900}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 4550}, {0, 4550}, {0, 0}}}, {"thickness", 120}, {"height", 2600}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 4550}}}, {"thickness", 120}, {"height", 2600}});
    ok("create_wall", {{"points", {{4550, 2730}, {7280, 2730}}}, {"thickness", 120}, {"height", 2600}});
    ok("place_openings", {{"at", {4550, 1390, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"at", {6000, 2730, 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"at", {1845, 0, 1000}}, {"width", 1690}, {"height", 2000}, {"sill", 0}});
    living = room({2000, 2000}, "居間");
    hall = room({6000, 1300}, "ホール");
    toilet = room({6000, 3600}, "便所");
  }
  std::string room(std::vector<double> at, const char* name) { return ok("create_room", {{"at", at}, {"name", name}})["id"]; }
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, const json& args) {
    const json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
  json device(const std::string& id) {
    const json list = ok("list_devices");
    for (const json& d : list["devices"])
      if (d["id"] == id) return d;
    ADD_FAILURE() << "no device " << id;
    return {};
  }
  // Every item of a set, as text.
  std::string setText(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.title.date = "2026-01-01";
    const auto set = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << (set ? "" : set.error());
    std::string out;
    if (!set) return out;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      out += set->numbers[i] + " " + set->names[i] + "\n";
      for (const draw::Item& it : set->sheets[i].items) {
        out += std::to_string(static_cast<int>(it.kind)) + "," + std::to_string(static_cast<int>(it.pen)) + "," + std::to_string(it.rgb) + "," + it.text;
        for (const gp_Pnt2d& p : it.points) out += "," + std::to_string(std::llround(p.X())) + ":" + std::to_string(std::llround(p.Y()));
        out += "\n";
      }
    }
    return out;
  }
  doc::Modeler m;
  api::CommandApi api{m};
  std::string living, hall, toilet;
};

const draw::Sheet* sheet(const doc::DrawingSet& set, const std::string& name) {
  for (std::size_t i = 0; i < set.sheets.size(); ++i)
    if (set.names[i] == name) return &set.sheets[i];
  return nullptr;
}
std::multiset<std::string> words(const draw::Sheet& s) {
  std::multiset<std::string> out;
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text) out.insert(i.text);
  return out;
}
bool says(const draw::Sheet& s, const std::string& part) {
  std::string all;
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text) all += i.text;
  return all.find(part) != std::string::npos;
}

TEST_F(Lighting, KindsAreDevicesOfTheirOwnAndNotServicesOfThePermitDrawings) {
  std::set<std::string> all;
  for (const auto& [key, label] : doc::Modeler::deviceKinds()) EXPECT_TRUE(all.insert(key).second) << key;
  EXPECT_EQ(doc::lightDeviceKinds().size(), 22u);  // 13, lane fitout1's six, lane exterior3's three
  for (const doc::LightDeviceKind& k : doc::lightDeviceKinds()) {
    EXPECT_TRUE(all.count(k.key)) << k.key;
    EXPECT_FALSE(doc::isMepDeviceKind(k.key)) << k.key;
    if (k.place == "wall") EXPECT_NE(k.basis.find("目安"), std::string::npos) << k.key;  // a habit said as one
  }
}

TEST_F(Lighting, EachKindGoesToTheWallOrTheCeilingThatSuitsIt) {
  // An outlet pointed at 300 mm off the west wall: on its face, facing the room, at the usual height, still 目安.
  const json outlet = ok("place_device", {{"kind", "outlet"}, {"position", {360, 3000, 0}}, {"count", 2}, {"earth", true}});
  const json o = device(outlet["id"]);
  EXPECT_NEAR(o["position"][0].get<double>(), 60, 1);
  EXPECT_NEAR(o["position"][1].get<double>(), 3000, 1);
  EXPECT_NEAR(o["height"].get<double>(), 250, 0.1);
  EXPECT_NEAR(o["front"][0].get<double>(), 1, 1e-6);
  EXPECT_EQ(o["count"], 2);
  EXPECT_TRUE(o["earth"].get<bool>());
  EXPECT_TRUE(o["guide"].get<bool>());
  // A height given is the person's.
  const json sw = device(ok("place_device", {{"kind", "switch"}, {"position", {200, 1500, 0}}, {"height", 1000}})["id"]);
  EXPECT_NEAR(sw["height"].get<double>(), 1000, 0.1);
  EXPECT_FALSE(sw["guide"].get<bool>());
  // In front of the big window an outlet goes beside it, not on the glass.
  const json beside = device(ok("place_device", {{"kind", "outlet"}, {"position", {1700, 200, 0}}})["id"]);
  const double x = beside["position"][0];
  EXPECT_TRUE(x < 1000 || x > 2690) << x;
  // A light on the ceiling; the outdoor unit outside on the ground, its back to the wall.
  const json light = device(ok("place_device", {{"kind", "ceiling_light"}, {"position", {2000, 2000, 0}}})["id"]);
  EXPECT_NEAR(light["position"][2].get<double>(), 2400, 0.1);
  const json out = device(ok("place_device", {{"kind", "ac_outdoor"}, {"position", {-600, 3000, 0}}})["id"]);
  EXPECT_LT(out["position"][0].get<double>(), -60);
  EXPECT_NEAR(out["position"][2].get<double>(), -500, 0.1);
  EXPECT_NEAR(out["front"][0].get<double>(), -1, 1e-6);
  // What does not belong is refused in words, nothing placed.
  const std::size_t n = doc::lightDevicesIn(m.document()).size();
  EXPECT_NE(refused("place_device", {{"kind", "switch"}, {"position", {200, 1500, 0}}, {"earth", true}}).find("アース"), std::string::npos);
  EXPECT_FALSE(refused("place_device", {{"kind", "outlet"}, {"position", {200, 1500, 0}}, {"airflow", {1, 0}}}).empty());
  EXPECT_FALSE(refused("place_device", {{"kind", "outlet"}, {"position", {200, 1500, 0}}, {"count", 0}}).empty());
  EXPECT_EQ(doc::lightDevicesIn(m.document()).size(), n);
}

TEST_F(Lighting, ARowAListAndChangesAreOneStepEach) {
  int steps = m.history().undoCount();
  const json row = ok("place_device_row", {{"kind", "downlight"}, {"from", {1000, 2000, 0}}, {"to", {3400, 2000, 0}}, {"count", 4}});
  ASSERT_EQ(row["count"], 4);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  std::vector<double> xs;
  for (const json& id : row["ids"]) xs.push_back(device(id)["position"][0]);
  std::sort(xs.begin(), xs.end());
  for (int i = 0; i < 4; ++i) EXPECT_NEAR(xs[static_cast<std::size_t>(i)], 1000 + 800 * i, 1);

  steps = m.history().undoCount();
  const json list = ok("place_device", {{"devices", json::array({{{"kind", "outlet"}, {"position", {200, 1000, 0}}},
                                                                 {{"kind", "tv_outlet"}, {"position", {200, 1300, 0}}},
                                                                 {{"kind", "smoke_detector"}, {"position", {2000, 2000, 2400}}}})}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const std::string outlet = list["ids"][0];
  ok("change_device", {{"id", outlet}, {"height", 1100}, {"count", 3}, {"weatherproof", true}, {"product", "ABC-1"}});
  const json o = device(outlet);
  EXPECT_NEAR(o["height"].get<double>(), 1100, 0.1);
  EXPECT_EQ(o["count"], 3);
  EXPECT_EQ(o["product"], "ABC-1");
  EXPECT_FALSE(o["guide"].get<bool>());
  // Moved to another wall it keeps its height.
  ok("change_device", {{"id", outlet}, {"position", {3000, 4300, 0}}});
  EXPECT_NEAR(device(outlet)["position"][1].get<double>(), 4490, 1);
  EXPECT_NEAR(device(outlet)["height"].get<double>(), 1100, 0.1);
  EXPECT_TRUE(m.undo());
  EXPECT_NEAR(device(outlet)["position"][0].get<double>(), 60, 1);
}

TEST_F(Lighting, SwitchesGiveTheirLightsALetter) {
  const std::string a = ok("place_device", {{"kind", "ceiling_light"}, {"position", {1500, 3500, 0}}})["id"];
  const std::string b = ok("place_device", {{"kind", "ceiling_light"}, {"position", {6000, 1300, 0}}})["id"];
  const std::string s = ok("place_device", {{"kind", "switch"}, {"position", {200, 1000, 0}}, {"count", 2}})["id"];
  const std::string t = ok("place_device", {{"kind", "switch_3way"}, {"position", {200, 1500, 0}}})["id"];
  ok("set_light_switches", {{"items", json::array({{{"lights", {a}}, {"switches", {s}}}, {{"lights", {b}}, {"switches", {s, t}}}})}});
  EXPECT_EQ(device(a)["letters"], "イ");
  EXPECT_EQ(device(b)["letters"], "ロ");
  EXPECT_EQ(device(s)["letters"], "イ・ロ");
  EXPECT_EQ(device(t)["letters"], "ロ");
  EXPECT_FALSE(refused("set_light_switches", {{"lights", {s}}, {"switches", {t}}}).empty());
  // The switch deleted: the light no longer has it.
  ok("delete", {{"ids", {s}}});
  EXPECT_EQ(device(a)["letters"], "");
  EXPECT_EQ(device(b)["switches"], json::array({t}));
}

TEST_F(Lighting, ARoomsProposalPlacesNothingUntilItIsAcceptedAndSaysItsHabits) {
  const int steps = m.history().undoCount();
  const json p = ok("room_device_proposal", {{"room", "居間"}});
  EXPECT_EQ(m.history().undoCount(), steps);
  EXPECT_TRUE(doc::lightDevicesIn(m.document()).empty());
  std::map<std::string, int> kinds;
  std::string outletRow;
  for (const json& r : p["rows"]) {
    ++kinds[r["kind"]];
    EXPECT_NE(r["basis"].get<std::string>().find("目安"), std::string::npos) << r.dump();
    if (r["kind"] == "outlet" && outletRow.empty()) outletRow = r["key"];
  }
  EXPECT_GE(kinds["ceiling_light"], 1);
  EXPECT_EQ(kinds["switch"], 1);
  EXPECT_GE(kinds["outlet"], 3);
  EXPECT_EQ(kinds["ac_indoor"], 1);
  EXPECT_EQ(kinds["ac_outdoor"], 1);
  // Accepted with one outlet left out... and another's height changed.
  ASSERT_FALSE(outletRow.empty());
  const json made = ok("apply_room_devices", {{"room", living}, {"rows", json::array({{{"key", outletRow}, {"height", 400}, {"count", 4}}})}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const auto placed = doc::lightDevicesIn(m.document());
  EXPECT_EQ(placed.size(), made["count"].get<std::size_t>());
  const doc::LightModel rooms = doc::lightModel(m.document());
  int changed = 0;
  for (const doc::LightDevice& d : placed) {
    if (d.kind == "ceiling_light") EXPECT_EQ(d.switches.size(), 1u);
    if (doc::lightDeviceKind(d.kind)->place != "ground") {
      ASSERT_TRUE(rooms.roomOf(d)) << d.kind;
      EXPECT_EQ(rooms.roomOf(d)->id, living) << d.kind;
    }
    if (d.kind == "outlet" && d.count == 4 && std::abs(rooms.heightOf(d) - 400) < 0.1 && !d.guide) ++changed;
  }
  EXPECT_EQ(changed, 1);
  // The switch is by the door in the middle wall (its middle about y 1390, 780 wide), not on it.
  for (const doc::LightDevice& d : placed)
    if (d.kind == "switch") {
      EXPECT_NEAR(d.position.X(), 4490, 2);
      EXPECT_GT(std::abs(d.position.Y() - 1390), 400);
      EXPECT_LT(std::abs(d.position.Y() - 1390), 1100);
    }
  // Asked again: what is there is said, and not ticked.
  const json again = ok("room_device_proposal", {{"room", living}});
  for (const json& r : again["rows"])
    if (r["kind"] == "ceiling_light") {
      EXPECT_FALSE(r["on"].get<bool>());
      EXPECT_NE(r["basis"].get<std::string>().find("すでに"), std::string::npos);
    }
  // A toilet's switch is outside it; two rooms at once in one step.
  const int before = m.history().undoCount();
  ok("apply_room_devices", {{"rooms", json::array({{{"room", "便所"}}, {{"room", "ホール"}}})}});
  EXPECT_EQ(m.history().undoCount(), before + 1);
  // The toilet's switch in the hall is not the hall's: the hall has its own, and every light there its switch.
  const auto after = doc::lightDevicesIn(m.document());
  int inHall = 0;
  for (const doc::LightDevice& d : after) {
    if (doc::lightDeviceKind(d.kind)->group == "light") EXPECT_FALSE(d.switches.empty()) << d.kind;
    if (doc::lightDeviceKind(d.kind)->group == "switch" && rooms.roomOf(d) && rooms.roomOf(d)->id == hall) ++inHall;
  }
  EXPECT_GE(inHall, 2);
  EXPECT_FALSE(refused("room_device_proposal", {{"room", "無い室"}}).empty());
}

TEST_F(Lighting, ThePermitSetsStayAsTheyWereAndTheWholeSetToo) {
  const std::string submit = setText("submit"), keep = setText("keep"), all = setText("all");
  for (const std::string& r : {living, hall, toilet}) ok("apply_room_devices", {{"room", r}});
  ASSERT_GT(doc::lightDevicesIn(m.document()).size(), 10u);
  EXPECT_TRUE(setText("submit") == submit);
  EXPECT_TRUE(setText("keep") == keep);
  EXPECT_TRUE(setText("all") == all);  // off until chosen
  ok("set_drawing_choices", {{"electrical_plans", "on"}});
  EXPECT_TRUE(setText("submit") == submit);
  EXPECT_TRUE(setText("keep") == keep);
  const std::string more = setText("all");
  EXPECT_NE(more.find("1FL 電灯・コンセント図"), std::string::npos);
  // After every other sheet, whose numbers stay.
  doc::DrawingSetSpec spec;
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set);
  bool electrical = false;
  for (const std::string& name : set->names) {
    if (doc::isElectricalSheet(name)) electrical = true;
    else EXPECT_FALSE(electrical) << name << " after the electrical ones";
  }
}

// With lane ceiling1: the construction set has them among its 設備 (M-) when the house has any, without the choice of the
// whole set, no empty sheet otherwise, and no 天井伏図 of an 電灯・コンセント図.
TEST_F(Lighting, TheConstructionSetHasThemWhenThereAreAny) {
  EXPECT_EQ(setText("construction").find("電灯・コンセント図\n"), std::string::npos);
  for (const std::string& r : {living, hall, toilet}) ok("apply_room_devices", {{"room", r}});
  doc::DrawingSetSpec spec;
  spec.purpose = "construction";
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  int plans = 0, tables = 0, ceilings = 0;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    if (set->names[i].find("天井伏図") != std::string::npos) ++ceilings;
    if (!doc::isElectricalSheet(set->names[i])) continue;
    EXPECT_EQ(set->numbers[i].substr(0, 2), "M-") << set->names[i];
    (set->names[i].find("器具表") != std::string::npos ? tables : plans) += 1;
  }
  EXPECT_EQ(plans, 1);
  EXPECT_GE(tables, 1);
  EXPECT_EQ(ceilings, 1);
}

TEST_F(Lighting, TheSheetHasTheDevicesOverALightPlanWithALegendOfOnlyThem) {
  const std::string a = ok("place_device", {{"kind", "ceiling_light"}, {"position", {2000, 2200, 0}}})["id"];
  const std::string s = ok("place_device", {{"kind", "switch"}, {"position", {4400, 2600, 0}}})["id"];
  ok("set_light_switches", {{"lights", {a}}, {"switches", {s}}});
  ok("place_device", {{"devices", json::array({{{"kind", "outlet"}, {"position", {200, 1000, 0}}, {"count", 2}},
                                               {{"kind", "outlet"}, {"position", {200, 3000, 0}}, {"count", 2}},
                                               {{"kind", "outlet"}, {"position", {2000, 4400, 0}}, {"count", 2}, {"height", 1100}}})}});
  ok("set_drawing_choices", {{"electrical_plans", "on"}});
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set);
  const draw::Sheet* e = sheet(set.value(), "1FL 電灯・コンセント図");
  ASSERT_TRUE(e);
  const auto w = words(*e);
  EXPECT_TRUE(w.count("居間") && w.count("ホール") && w.count("便所"));
  EXPECT_EQ(w.count("イ"), 2u);        // by the light and by its switch
  EXPECT_EQ(w.count("H=1100"), 1u);    // only the outlet unlike the legend's
  EXPECT_TRUE(says(*e, "コンセント　2 口　H=250"));
  EXPECT_TRUE(says(*e, "公共建築設備工事標準図（電気設備工事編）令和7年版の図示記号"));
  EXPECT_FALSE(says(*e, "ダウンライト"));  // not used, not in the legend
  EXPECT_FALSE(says(*e, "室外機"));
  EXPECT_FALSE(says(*e, "24 時間換気"));
  // The building light, the devices black.
  int grey = 0, black = 0;
  for (const draw::Item& i : e->items) {
    if (i.pen == draw::Pen::Cut && i.kind != draw::Item::Kind::Text && i.rgb >= 0) ++grey;
    if (i.rgb == 0) ++black;
  }
  EXPECT_GT(grey, 4);
  EXPECT_GT(black, 10);
  // The other plans have none of them.
  const draw::Sheet* p = sheet(set.value(), "1FL 平面図");
  ASSERT_TRUE(p);
  EXPECT_FALSE(words(*p).count("CL"));
  // The table counts them by kind and height.
  const draw::Table t = doc::lightDeviceTable(m.document());
  int outlets = 0;
  for (const auto& row : t.rows)
    if (row[0].find("コンセント") == 0) outlets += std::stoi(row[2]);
  EXPECT_EQ(outlets, 3);
}

// Two devices on one spot of the wall are both readable, and the drawing says one was shifted.
TEST_F(Lighting, SymbolsOnOneSpotAreDrawnSideBySide) {
  ok("place_device", {{"devices", json::array({{{"kind", "switch"}, {"position", {200, 3000, 0}}}, {{"kind", "outlet"}, {"position", {200, 3000, 0}}}})}});
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::Plan;
  spec.frame = gp_Ax2(gp_Pnt(0, 0, 1200), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
  spec.electrical = true;
  spec.paperScale = 100;
  const doc::ElectricalPlan plan = doc::electricalPlan(m.document(), spec);
  ASSERT_EQ(plan.points.size(), 2u);
  EXPECT_GT(std::abs(plan.points[0].Y() - plan.points[1].Y()), 150);
  bool said = false;
  for (const std::string& n : plan.notes) said = said || n.find("ずらして") != std::string::npos;
  EXPECT_TRUE(said);
  // An air conditioner put after an outlet there keeps to the wall all the same: the outlet's symbol steps aside.
  ok("place_device", {{"kind", "outlet"}, {"position", {60, 1000, 0}}});
  ok("place_device", {{"kind", "ac_indoor"}, {"position", {60, 1000, 0}}});
  double nearest = 1e9;
  for (const draw::Item& i : doc::electricalPlan(m.document(), spec).items)
    if (i.kind == draw::Item::Kind::Polyline && i.points.size() == 4)
      for (const gp_Pnt2d& p : i.points) nearest = std::min(nearest, std::abs(p.X() - 60));
  EXPECT_LT(nearest, 1.0);
}

TEST_F(Lighting, AMirroredDeviceStillFacesItsRoom) {
  const std::string id = ok("place_device", {{"kind", "outlet"}, {"position", {200, 3000, 0}}})["id"];
  const auto before = doc::lightDevicesIn(m.document()).front();
  ASSERT_TRUE(m.mirror({id}, gp_Pnt(0, 0, 0), gp_Dir(1, 0, 0), false));
  const auto after = doc::lightDevicesIn(m.document()).front();
  EXPECT_NEAR(after.position.X(), -before.position.X(), 1e-6);
  ASSERT_TRUE(after.front);
  EXPECT_NEAR(after.front->X(), -before.front->X(), 1e-6);
}
// Lane ceiling2 (docs/lanes/ceiling2.md): the construction set's: the legend's numbers and products, the lights' distances,
// the lines from the switches; the same sheet of the whole set (全部) as it was.
TEST_F(Lighting, TheConstructionSetsSheetCountsMeasuresAndJoins) {
  const std::string a = ok("place_device", {{"kind", "ceiling_light"}, {"position", {1500, 2200, 0}}, {"product", "AB-100"}})["id"];
  const std::string b = ok("place_device", {{"kind", "ceiling_light"}, {"position", {3100, 2200, 0}}})["id"];
  const std::string s = ok("place_device", {{"kind", "switch"}, {"position", {4400, 2600, 0}}})["id"];
  ok("place_device", {{"kind", "outlet"}, {"position", {200, 1000, 0}}, {"count", 2}});
  ok("place_device", {{"kind", "downlight"}, {"position", {6000, 1300, 0}}});  // no switch given
  ok("set_light_switches", {{"lights", {a, b}}, {"switches", {s}}});
  ok("set_drawing_choices", {{"electrical_plans", "on"}});
  const auto made = [&](const char* purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    auto set = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(set);
    return std::move(set.value());
  };
  const auto links = [](const draw::Sheet& of) {
    return std::count_if(of.items.begin(), of.items.end(), [](const draw::Item& i) { return i.kind == draw::Item::Kind::Polyline && i.legend.rfind("スイッチと照明", 0) == 0; });
  };
  const auto work = made("construction");
  const draw::Sheet* e = sheet(work, "1FL 電灯・コンセント図");
  ASSERT_TRUE(e);
  EXPECT_TRUE(says(*e, "シーリングライト　天井付け　2 台"));
  EXPECT_TRUE(says(*e, "品番 AB-100")) << [&] { std::string t; for (const auto& w : words(*e)) t += w + "|"; return t; }();
  EXPECT_TRUE(says(*e, "未定（1 台）"));
  EXPECT_TRUE(says(*e, "天井付け　1 台　品番 未定"));  // lane plainplan1: was 未入力
  EXPECT_TRUE(says(*e, "コンセント　2 口　H=250　1 個"));
  EXPECT_FALSE(says(*e, "コンセント　2 口　H=250　1 個　品番"));  // none asked of an outlet
  const auto w = words(*e);
  EXPECT_EQ(w.count("1,390"), 1u);  // from the nearer wall's face (4,550 - 60 - 3,100)
  EXPECT_EQ(w.count("1,600"), 1u);  // from light to light
  EXPECT_GE(links(*e), 2);          // light to light, and the switch to the nearer
  EXPECT_TRUE(says(*e, "スイッチと照明のつながり（配線の経路ではない）"));
  // Lane plainplan1: what is not filled in yet is off the sheet and kept for the lists.
  EXPECT_FALSE(says(*e, "スイッチを決めていない"));
  EXPECT_TRUE(std::any_of(e->leftOutWords.begin(), e->leftOutWords.end(), [](const std::string& w) { return w.find("未入力：スイッチを決めていない照明 1 台") != std::string::npos; }));
  for (const auto& f : draw::checkSheet(*e)) EXPECT_FALSE(f.kind == "text_on_text" || f.kind == "line_through_text") << f.text << " / " << f.other;

  const auto all = made("all");
  const draw::Sheet* before = sheet(all, "1FL 電灯・コンセント図");
  ASSERT_TRUE(before);
  EXPECT_FALSE(says(*before, "品番 AB-100"));
  EXPECT_EQ(words(*before).count("1,600"), 0u);
  EXPECT_EQ(links(*before), 0);
}

// Small rooms side by side: each distance's value by its own line, on no other word, symbol or distance.
// Lane workfix1 (例題N): a 防火設備's 「防」 is the plans': on the construction set's sheet no empty box of it either.
TEST_F(Lighting, AFireDoorsBoxIsNotLeftEmpty) {
  ok("place_device", {{"kind", "ceiling_light"}, {"position", {1500, 2200, 0}}});
  for (const auto& r : doc::openingSchedule(m.document()).rows)
    ok("set_opening_fire_equipment", {{"host", r.host}, {"openings", {r.openingId}}, {"spec", "防火設備"}, {"source", "架空の資料"}});
  doc::DrawingSetSpec spec;
  spec.purpose = "construction";
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  const auto boxes = [](const draw::Sheet& s) {
    int n = 0;
    for (const auto& i : s.items) {
      if (i.kind != draw::Item::Kind::Polyline || i.points.size() < 4 || i.points.size() > 5) continue;
      const double side = 3.2 * s.scale;
      n += std::abs(std::abs(i.points[2].X() - i.points[0].X()) - side) < 1 && std::abs(std::abs(i.points[2].Y() - i.points[0].Y()) - side) < 1;
    }
    return n;
  };
  const draw::Sheet *light = sheet(*set, "1FL 電灯・コンセント図"), *plan = sheet(*set, "1FL 平面図");
  ASSERT_TRUE(light && plan);
  EXPECT_EQ(boxes(*light), 0);
  EXPECT_EQ(words(*plan).count("防"), doc::openingSchedule(m.document()).rows.size() + 1);  // each opening's and the legend's
}

TEST_F(Lighting, SmallRoomsValuesStayByTheirLines) {
  ok("create_wall", {{"points", {{910, 0}, {910, 4550}}}, {"thickness", 120}, {"height", 2600}});
  ok("create_wall", {{"points", {{0, 1365}, {910, 1365}}}, {"thickness", 120}, {"height", 2600}});
  for (const auto& [x, y] : std::vector<std::pair<double, double>>{{455, 682}, {455, 2900}, {2100, 1500}, {3300, 2100}})
    ok("place_device", {{"kind", "downlight"}, {"position", {x, y, 0}}});
  doc::DrawingSetSpec spec;
  spec.purpose = "construction";
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set);
  const draw::Sheet* e = sheet(set.value(), "1FL 電灯・コンセント図");
  ASSERT_TRUE(e);
  for (const auto& f : draw::checkSheet(*e)) EXPECT_FALSE(f.kind == "text_on_text" || f.kind == "line_through_text") << f.text << " / " << f.other;
}

// Two storeys: each sheet counts its own; a light worked from the other storey too says so, with no line across storeys.
TEST_F(Lighting, OnTwoStoreysEachSheetIsItsOwn) {
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 4550}, {0, 4550}, {0, 0}}}, {"thickness", 120}, {"height", 2600}, {"base", 2900}});
  ok("create_room", {{"at", {2000, 2000}}, {"base", 2900}, {"name", "洋室"}});
  const std::string light = ok("place_device", {{"kind", "downlight"}, {"position", {6000, 1300, 0}}})["id"];
  const std::string low = ok("place_device", {{"kind", "switch_3way"}, {"position", {7200, 1300, 0}}})["id"];
  const std::string high = ok("place_device", {{"kind", "switch_3way"}, {"position", {7200, 1300, 2900}}})["id"];
  ok("place_device", {{"kind", "ceiling_light"}, {"position", {2000, 2000, 2900}}});
  ok("place_device", {{"kind", "ceiling_light"}, {"position", {5000, 2000, 2900}}});
  ok("set_light_switches", {{"lights", {light}}, {"switches", {low, high}}});
  doc::DrawingSetSpec spec;
  spec.purpose = "construction";
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set);
  const draw::Sheet *first = sheet(set.value(), "1FL 電灯・コンセント図"), *second = sheet(set.value(), "2FL 電灯・コンセント図");
  ASSERT_TRUE(first && second);
  EXPECT_TRUE(says(*first, "天井付け　1 台　品番 未定"));  // lane plainplan1: was 未入力
  EXPECT_TRUE(says(*first, "ほかの階にもスイッチがある照明：イ"));
  EXPECT_TRUE(says(*first, "スイッチと照明のつながり"));
  EXPECT_TRUE(says(*second, "天井付け　2 台　品番 未定"));  // lane plainplan1: was 未入力
  EXPECT_EQ(words(*second).count("3,000"), 1u);  // between the two
  EXPECT_FALSE(says(*second, "スイッチと照明のつながり"));
}

// The plan's faint lines under a distance do not send its value over the next span: they stop at it.
TEST(LightingSheet, AValueStaysInItsSpanOverTheFaintPlan) {
  const auto laid = [](const char* legend) {
    draw::View view;
    draw::Item joint;
    joint.kind = draw::Item::Kind::Line;
    joint.pen = draw::Pen::Visible;
    joint.points = {gp_Pnt2d(1500, -500), gp_Pnt2d(1500, 1000)};
    joint.legend = legend;
    view.items = {joint};
    view.dimensions = {{gp_Pnt2d(0, 0), gp_Pnt2d(1000, 0), gp_Vec2d(0, 200), "1,000"}, {gp_Pnt2d(1000, 0), gp_Pnt2d(2000, 0), gp_Vec2d(0, 200), "1,001"}};
    draw::SheetSpec spec;
    spec.scale = 50.0;
    auto made = draw::layoutSheet(view, spec);
    EXPECT_TRUE(made);
    return std::move(made.value());
  };
  const auto apart = [](const draw::Sheet& of) {  // from one value to the other: a span when each is over its own
    std::map<std::string, gp_Pnt2d> at;
    for (const draw::Item& i : of.items)
      if (i.kind == draw::Item::Kind::Text && !i.points.empty()) at[i.text] = i.points.front();
    return at["1,001"].XY() - at["1,000"].XY();
  };
  const draw::Sheet faint = laid(draw::kUnderlayLegend), other = laid("");
  EXPECT_NEAR(apart(faint).X(), 1000.0, 1e-6);
  EXPECT_NEAR(apart(faint).Y(), 0.0, 1e-6);
  EXPECT_GT(std::abs(apart(other).X() - 1000.0) + std::abs(apart(other).Y()), 1.0);  // any other line: it steps off, as before
  for (const auto& f : draw::checkSheet(faint)) EXPECT_NE(f.kind, "line_through_text") << f.text;
}
}  // namespace
