// Lane refcompare5 (docs/lanes/refcompare5.md): the 分電盤's circuits, the outlets' uses, the intercom and the remote, no
// switch in the air at an alcove. A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Switchboard.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct RefCompare5D : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string living, alcove, lamp, fridge, plain;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 3640}}}, {"type", "interior_board"}, {"height", 2700}});
    ok("place_openings", {{"at", {4550, 1820, 1000}}, {"width", 750}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "in"}}}});
    living = ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}})["id"];
    alcove = ok("create_room", {{"at", {5500, 1800}}, {"name", "床の間"}})["id"];
  }
  void devices() {
    lamp = ok("place_device", {{"kind", "ceiling_light"}, {"position", {2000, 1800, 0}}})["id"];
    fridge = ok("place_device", {{"kind", "outlet"}, {"position", {200, 1000, 0}}, {"use", "冷蔵庫"}})["id"];
    plain = ok("place_device", {{"kind", "outlet"}, {"position", {200, 2600, 0}}})["id"];
  }
  std::string sheet(const std::string& purpose, const std::string& name) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    std::string out;
    for (std::size_t i = 0; made && i < made->names.size(); ++i)
      if (has(made->names[i], name))
        for (const Item& t : made->sheets[i].items)
          if (t.kind == Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};
}  // namespace

TEST_F(RefCompare5D, AnAlcoveHasNothingOfItsOwn) {
  EXPECT_TRUE(ok("room_device_proposal", {{"room", alcove}})["rows"].empty());
  const json rows = ok("room_device_proposal", {{"room", living}})["rows"];
  EXPECT_TRUE(std::any_of(rows.begin(), rows.end(), [](const json& r) { return r["kind"] == "intercom_main"; }));
}

TEST_F(RefCompare5D, CircuitsAreGivenAndTheirBreakersNeverMadeUp) {
  devices();
  EXPECT_FALSE(has(sheet("construction", "電灯・コンセント図"), "①"));
  EXPECT_TRUE(sheet("construction", "分電盤の回路表").empty());  // none: no sheet
  EXPECT_EQ(ok("circuit_proposal")["circuits"].size(), 3u);        // the light, the outlet, the refrigerator's own
  const int undo = m.history().undoCount();
  json board = ok("apply_circuit_proposal");
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  ASSERT_EQ(board["circuits"].size(), 3u);
  EXPECT_TRUE(board["without_circuit"].empty());
  for (const json& c : board["circuits"]) EXPECT_TRUE(c["proposed"].get<bool>() && c["breaker"] == "" && c["voltage"] == "") << c.dump();
  std::string table = sheet("construction", "分電盤の回路表");
  EXPECT_TRUE(has(table, "案") && has(table, "未入力") && has(table, "冷蔵庫")) << table;
  EXPECT_TRUE(has(sheet("construction", "電灯・コンセント図"), "③"));
  EXPECT_TRUE(sheet("submit", "分電盤の回路表").empty());

  // A person's words on one: it alone is no longer 案.
  board = ok("set_circuits", {{"circuits", {{{"name", "3"}, {"voltage", "100V"}, {"breaker", "20A"}}}}, {"main", "50A"}});
  EXPECT_FALSE(board["circuits"][2]["proposed"].get<bool>());
  EXPECT_TRUE(board["circuits"][0]["proposed"].get<bool>());
  EXPECT_EQ(board["circuits"][2]["use"], "居間 冷蔵庫");  // stays
  ok("confirm_circuits", {{"all", true}});
  EXPECT_FALSE(run("confirm_circuits", {{"all", true}}).value("ok", true));
  EXPECT_FALSE(has(sheet("construction", "分電盤の回路表"), "【案】"));

  // One gone: its devices are on none; a switch or an unknown object is on none ever.
  board = ok("set_circuits", {{"circuits", {{{"name", "3"}, {"remove", true}}}}});
  ASSERT_EQ(board["without_circuit"].size(), 1u);
  EXPECT_EQ(board["without_circuit"][0]["id"], fridge);
  EXPECT_FALSE(run("set_circuits", {{"circuits", {{{"name", "1"}, {"add", {living}}}}}}).value("ok", true));
  const std::string sw = ok("place_device", {{"kind", "switch"}, {"position", {200, 1800, 0}}})["id"];
  EXPECT_FALSE(run("change_device", {{"id", sw}, {"circuit", "1"}}).value("ok", true));
}

TEST_F(RefCompare5D, ADevicesOwnCircuitAndUseStayWithTheFile) {
  devices();
  ok("change_device", {{"id", plain}, {"circuit", "A1"}, {"use", "洗濯機"}});
  ok("set_circuits", {{"spare", "2"}});
  const json board = ok("list_circuits");
  ASSERT_EQ(board["circuits"].size(), 1u);
  EXPECT_EQ(board["circuits"][0]["name"], "A1");
  EXPECT_EQ(board["spare"], "2");
  ok("set_electrical_service", {{"supply", "単相3線式"}});  // the service replaced: the circuits stay
  EXPECT_EQ(ok("list_circuits")["spare"], "2");
  EXPECT_TRUE(has(sheet("construction", "器具表"), "洗濯機"));
  const auto table = doc::lightDeviceTable(m.document());  // the other sets' as it was
  EXPECT_EQ(table.headers.size(), 6u);
}
