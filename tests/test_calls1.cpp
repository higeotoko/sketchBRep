// Lane calls1 (docs/lanes/calls1.md): the commands that took one thing per call now take a list in ONE call and ONE undo
// step (place_device 'devices', place_fixture 'fixtures', set_opening_daylight 'items', permit_checks 'stages'), and
// place_device sets change_device's keys on what it places. Before the lane each of these was refused.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Calls1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  std::size_t devices() { return ok("list_devices")["devices"].size(); }
};
}  // namespace

TEST_F(Calls1, ManyDevicesAreOneCallAndOneUndoStep) {
  const json r = ok("place_device",
                    {{"devices",
                      {{{"kind", "smoke_detector"}, {"position", {1000, 1000, 2350}}, {"mount", "ceiling"}},
                       {{"kind", "heat_detector"}, {"position", {2000, 1000, 2350}}, {"mount", "ceiling"}},
                       {{"kind", "exhaust_fan"}, {"position", {3000, 150, 2100}}, {"airflow", {0, -1}}, {"note", "24h"}}}}});
  ASSERT_EQ(r.at("ids").size(), 3u);
  EXPECT_EQ(devices(), 3u);
  ok("undo");
  EXPECT_EQ(devices(), 0u) << "the three are one undo step";
}

TEST_F(Calls1, ARefusedDeviceTakesBackTheOthersAndIsNamedByItsNumber) {
  const json r = run("place_device", {{"devices",
                                       {{{"kind", "smoke_detector"}, {"position", {1000, 1000, 2350}}},
                                        {{"kind", "not_a_device"}, {"position", {2000, 1000, 2350}}}}}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.value("error", std::string()).find("devices 2"), std::string::npos) << r.dump();
  EXPECT_EQ(devices(), 0u);
}

TEST_F(Calls1, ADeviceTakesChangeDevicesKeysWhenPlaced) {
  const json r = ok("place_device",
                    {{"devices",
                      {{{"kind", "cooking_appliance"}, {"position", {6680, 4900, 850}}, {"note", "ガスこんろ"},
                        {"fuel", "city_gas"}, {"heat", 8.6}},
                       {{"kind", "range_hood"}, {"position", {6680, 4800, 2100}}, {"airflow", {1, 0}}, {"hood", "i"},
                        {"flow_m3h", 611.0}, {"flow_source", "メーカーの資料"}}}}});
  ASSERT_EQ(r.at("ids").size(), 2u);
  const json list = ok("list_devices")["devices"];
  ASSERT_EQ(list.size(), 2u);
  for (const json& d : list) {
    if (d["kind"] == "cooking_appliance") {
      EXPECT_EQ(d["fuel"], "city_gas");
      EXPECT_DOUBLE_EQ(d["heat"].get<double>(), 8.6);
    } else {
      EXPECT_EQ(d["hood"], "i");
      EXPECT_DOUBLE_EQ(d["flow_m3h"].get<double>(), 611.0);
    }
  }
  // One device alone, with the keys: placed and set in one call.
  ok("place_device", {{"kind", "cooking_appliance"}, {"position", {1000, 1000, 850}}, {"note", "こんろ"}, {"fuel", "lpg"}, {"heat", 5.0}});
  EXPECT_EQ(devices(), 3u);
}

TEST_F(Calls1, ManyFixturesAreOneCall) {
  ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  const json r = ok("place_fixture", {{"fixtures", {{{"product", "satis-s"}, {"position", {1800, 1800, 0}}},
                                                    {{"product", "piara-750"}, {"position", {800, 800, 0}}}}}});
  EXPECT_EQ(r.at("fixtures").size(), 2u);
  EXPECT_EQ(ok("list_fixtures")["fixtures"].size(), 2u);
  const json bad = run("place_fixture", {{"fixtures", {{{"product", "satis-s"}, {"position", {1000, 1000, 0}}},
                                                       {{"product", "nothing"}, {"position", {0, 0, 0}}}}}});
  EXPECT_FALSE(bad.value("ok", true));
  EXPECT_NE(bad.value("error", std::string()).find("fixtures 2"), std::string::npos) << bad.dump();
  EXPECT_EQ(ok("list_fixtures")["fixtures"].size(), 2u) << "the refused list placed nothing";
}

TEST_F(Calls1, OpeningDaylightForManyWallsIsOneCall) {
  const json wall = ok("create_wall", {{"points", {{0, 0}, {7280, 0}}}, {"thickness", 120}, {"height", 2800}});
  const std::string host = wall.at("ids").at(0);
  ok("place_openings", {{"at", {1820, 0, 1000}}, {"sill", 0}, {"width", 1600}, {"height", 1800}, {"fitting", {{"type", "sliding_double"}}}});
  ok("place_openings", {{"at", {5460, 0, 1000}}, {"sill", 0}, {"width", 1600}, {"height", 1800}, {"fitting", {{"type", "sliding_double"}}}});
  const json r = ok("set_opening_daylight",
                    {{"items", {{{"host", host}, {"openings", {1}}, {"factor", 0.97}, {"basis", "0-8"}},
                                {{"host", host}, {"openings", {2}}, {"factor", 1.03}, {"basis", "0-8"}}}}});
  EXPECT_EQ(r.at("items").size(), 2u);
  const json bad = run("set_opening_daylight", {{"items", {{{"host", host}, {"openings", {1}}, {"factor", 0.5}},
                                                           {{"host", "nothing"}, {"factor", 1.0}}}}});
  EXPECT_FALSE(bad.value("ok", true));
  EXPECT_NE(bad.value("error", std::string()).find("items 2"), std::string::npos) << bad.dump();
}

TEST_F(Calls1, SeveralPermitStagesAreOneCall) {
  const json r = ok("permit_checks", {{"stages", {1, 2, 3}}});
  ASSERT_EQ(r.at("stages").size(), 3u);
  EXPECT_EQ(r.at("stages").at(0).at("stage"), 1);
  EXPECT_EQ(r.at("stages").at(2).at("stage"), 3);
  EXPECT_EQ(ok("permit_checks", {{"stage", 2}}).at("stage"), 2) << "one stage as before";
  EXPECT_FALSE(run("permit_checks", {{"stages", {1, 13}}}).value("ok", true));
}

TEST_F(Calls1, AListInsideABatchIsTakenBackWithTheBatch) {
  const json one = {{"devices", {{{"kind", "smoke_detector"}, {"position", {1000, 1000, 2350}}}}}};
  const json bad = {{"devices", {{{"kind", "heat_detector"}, {"position", {2000, 1000, 2350}}},
                                 {{"kind", "not_a_device"}, {"position", {3000, 1000, 2350}}}}}};
  const json refused = run("batch", {{"commands", {{{"command", "place_device"}, {"args", one}},
                                                   {{"command", "place_device"}, {"args", bad}}}}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_EQ(devices(), 0u) << "the whole batch is taken back, the first list too";
  const json good = run("batch", {{"commands", {{{"command", "place_device"}, {"args", one}}}}});
  EXPECT_TRUE(good.value("ok", false)) << good.dump();
  EXPECT_EQ(devices(), 1u);
}
