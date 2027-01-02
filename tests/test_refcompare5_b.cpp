// Lane refcompare5, part b (docs/lanes/refcompare5.md): the construction set's 換気・空調図 and its 機器表, the ducts and the
// refrigerant lines. A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/AirPlan.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct RefCompare5Air : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {4550, 1820}}, {"y_spacings", {3640}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 3640}}}, {"type", "interior_board"}, {"height", 2700}});
    ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}});
    ok("create_room", {{"at", {5500, 1800}}, {"name", "浴室"}});
  }
  std::string device(const std::string& kind, json position, json more = json::object()) {
    more["kind"] = kind, more["position"] = position;
    return ok("place_device", more).value("id", std::string());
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

// The sheet and its table are of the construction set only, and only when there is something of it; not given: 未入力.
TEST_F(RefCompare5Air, TheAirPlanIsTheConstructionSetsOnly) {
  house();
  EXPECT_TRUE(words(set("construction"), "換気・空調").empty());
  device("supply_vent", {0, 1800, 2000}, {{"airflow", {1, 0}}});
  device("exhaust_fan", {6370, 1800, 2100}, {{"airflow", {1, 0}}, {"flow_m3h", 90}, {"product", "試験の品番"}, {"duct", "100φ"}});
  const auto work = set("construction");
  const std::string plan = words(work, "換気・空調図");
  EXPECT_TRUE(has(plan, "SV-1")) << plan;
  EXPECT_TRUE(has(plan, "風量 未入力")) << plan;
  EXPECT_TRUE(has(plan, "90 m³/h")) << plan;
  EXPECT_TRUE(has(plan, "ダクト芯 1FL+2,100")) << plan;  // lane drawsmall3: with its duct given, the duct's height
  EXPECT_TRUE(has(plan, "H=2000")) << plan;
  const std::string table = words(work, doc::kAirTableTitle);
  EXPECT_TRUE(has(table, "試験の品番")) << table;
  EXPECT_TRUE(has(table, "100φ")) << table;
  for (const char* purpose : {"submit", "all"})
    for (const std::string& n : set(purpose).names) EXPECT_FALSE(has(n, "換気・空調")) << purpose << " " << n;
}

// The same make and airflow: one mark and a count; another airflow: another mark.
TEST_F(RefCompare5Air, OneMarkForWhatIsTheSame) {
  house();
  device("supply_vent", {0, 1000, 2000}, {{"airflow", {1, 0}}, {"flow_m3h", 30}});
  device("supply_vent", {0, 2600, 2000}, {{"airflow", {1, 0}}, {"flow_m3h", 30}});
  const std::string other = device("supply_vent", {2000, 3640, 2000}, {{"airflow", {0, -1}}});
  draw::Table t = doc::airDeviceTable(m.document());
  ASSERT_EQ(t.rows.size(), 2u);
  const int undo = m.history().undoCount();
  ok("change_device", {{"id", other}, {"flow_m3h", 30}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  t = doc::airDeviceTable(m.document());
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_EQ(t.rows[0][7], "3");
  EXPECT_FALSE(run("change_device", {{"id", other}, {"hood", "i"}}).value("ok", true));  // a vent has no hood
}

// An airflow written in the note only is read, never one made up.
TEST_F(RefCompare5Air, AnAirflowInTheNoteIsRead) {
  house();
  device("exhaust_fan", {6370, 1800, 2100}, {{"airflow", {1, 0}}, {"note", "24h 100φ 75 m3/h"}});
  device("supply_vent", {0, 1800, 2000}, {{"airflow", {1, 0}}, {"note", "寝室用"}});
  const auto devices = doc::airDevices(m.document());
  ASSERT_EQ(devices.size(), 2u);
  for (const doc::AirDevice& d : devices) {
    EXPECT_EQ(d.flowM3h.has_value(), d.kind == "exhaust_fan") << d.kind;
    if (d.flowM3h) EXPECT_DOUBLE_EQ(*d.flowM3h, 75);
  }
}

// Which outdoor unit an indoor unit goes with: said only once a refrigerant line joins them.
TEST_F(RefCompare5Air, ARefrigerantLineSaysWhichUnitsGoTogether) {
  house();
  const std::string indoor = device("ac_indoor", {100, 1800, 500}), outdoor = device("ac_outdoor", {-400, 1800, -600});
  const auto find = [&](const std::string& id) {
    for (const doc::AirDevice& d : doc::airDevices(m.document()))
      if (d.id == id) return d;
    return doc::AirDevice{};
  };
  EXPECT_TRUE(find(indoor).partners.empty());
  EXPECT_TRUE(has(words(set("construction"), "換気・空調図"), "室内機と室外機の組"));
  const gp_Pnt a = find(indoor).position, b = find(outdoor).position;
  ok("set_pipe_run", {{"system", "refrigerant"}, {"points", {{a.X(), a.Y(), a.Z()}, {b.X(), a.Y(), a.Z()}, {b.X(), b.Y(), b.Z()}}}});
  EXPECT_EQ(find(indoor).partners, std::vector<std::string>{"OU-1"});
  EXPECT_EQ(find(outdoor).partners, std::vector<std::string>{"AC-1"});
  EXPECT_FALSE(has(words(set("construction"), "換気・空調図"), "室内機と室外機の組"));
  for (const auto& row : doc::airDeviceTable(m.document()).rows) EXPECT_EQ(row[5], "器具表による");
}

// The new runs are on no services plan and in no pipe table: the systems of the 使用材料表 are as they were.
TEST_F(RefCompare5Air, DuctsAreNotOnTheServicesPlans) {
  house();
  const auto before = set("submit");
  ok("set_pipe_run", {{"system", "duct"}, {"size", "150φ"}, {"points", {{1000, 1000, 2400}, {4000, 1000, 2400}}}});
  EXPECT_EQ(doc::pipeRunsIn(m.document()).size(), 1u);
  EXPECT_TRUE(doc::serviceRunsIn(m.document()).empty());
  for (const auto& [key, label] : doc::pipeSystems()) EXPECT_FALSE(doc::isAirRun(key)) << label;
  const auto after = set("submit");
  ASSERT_EQ(after.names, before.names);
  for (std::size_t i = 0; i < after.sheets.size(); ++i) EXPECT_EQ(after.sheets[i].items.size(), before.sheets[i].items.size()) << after.names[i];
  const auto work = set("construction");
  EXPECT_TRUE(has(words(work, "換気・空調図"), "150φ"));
  EXPECT_FALSE(has(words(work, "給排水衛生"), "150φ"));
}
