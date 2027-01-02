// Lane blankwalk2 (docs/lanes/blankwalk2.md): what was left of the walk from an empty page (the parts without a screen).
#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>

#include <gp_Pnt.hxx>

#include "ExampleHouse.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

// A two-storey house of 6 x 7 m (the walls' centre lines) on a site of 10 x 12 m, a road of 5.2 m in front.
struct BlankWalk2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  void outline(const json& items) { ok("set_project_outline", {{"items", items}}); }  // the AI's way in: the same as the window's
  doc::SiteRoad road(double width, double frontage) {
    doc::SiteRoad r;
    r.kind = "検討用道路";
    r.widthMm = width;
    r.frontageMm = frontage;
    r.source = "架空の道路台帳";
    return r;
  }
  void house() {
    const auto site = m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0), gp_Pnt(0, 12000, 0), gp_Pnt(0, 0, 0)});
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
    ASSERT_TRUE(m.setSiteRoad({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0)}, road(5200, 9400)));
    ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    for (const double base : {0.0, 3000.0})
      ok("create_wall", {{"points", {{2000, 2000}, {8000, 2000}, {8000, 9000}, {2000, 9000}, {2000, 2000}}}, {"base", base}, {"height", 2800}, {"thickness", 160}});
    outline({{"main_use", "一戸建ての住宅"}, {"use_code", "08010"}, {"work_kind", "new"}, {"city_planning", "urbanization"}, {"fire_zone", "none"},
             {"structure", "木造"}, {"designated_coverage", "60"}, {"designated_far", "200"},
             {"form_building_height", "7.500"}, {"form_building_eaves", "6.000"}});
  }
  std::vector<doc::PermitFormFace> faces() { return doc::permitApplicationFaces(m.document()); }
  doc::PermitFormFace face(const std::string& title) {
    for (auto& f : faces())
      if (has(f.title, title)) return f;
    ADD_FAILURE() << "no face " << title;
    return {};
  }
  // The nth row whose label has `label`: its words (「(no item)」 without one).
  static std::string item(const doc::PermitFormFace& f, const std::string& label, int nth = 0) {
    for (const auto& r : f.table.rows)
      if (has(r[0], label) && nth-- == 0) return r[1];
    return "(no item)";
  }
  std::string item(const std::string& title, const std::string& label, int nth = 0) { return item(face(title), label, nth); }
  static bool listed(const std::vector<std::string>& list, const std::string& what) {
    return std::any_of(list.begin(), list.end(), [&](const std::string& s) { return has(s, what); });
  }
  bool missing(const std::string& title, const std::string& what) { return listed(face(title).missing, what); }
};
}  // namespace

// S38: the storeys nobody typed are the model's, as 案; the floor areas per storey (第四面 12, 第五面) do not wait for the count.
TEST_F(BlankWalk2, TheStoreysAndTheirAreasComeFromTheModel) {
  house();
  EXPECT_EQ(item("申請書（第四面）", "【イ．地階を除く階数】"), "2（案）");
  EXPECT_EQ(item("申請書（第四面）", "【ロ．地階の階数】"), "0（案）");
  EXPECT_EQ(item("申請書（第三面）", "【ロ．階数】地上"), "2（案）");
  EXPECT_FALSE(missing("申請書（第四面）", "階数"));
  EXPECT_TRUE(has(item("申請書（第四面）", "（1階）"), "42.00")) << item("申請書（第四面）", "（1階）");
  EXPECT_TRUE(has(item("申請書（第四面）", "（2階）"), "42.00"));
  int fifth = 0;
  for (const auto& f : faces()) fifth += has(f.title, "申請書（第五面・") ? 1 : 0;
  EXPECT_EQ(fifth, 2);
  // Accepted by the person (the window's 「案を確定」 writes this field): no longer a 案.
  const auto fourth = face("申請書（第四面）");
  const auto p = std::find_if(fourth.proposed.begin(), fourth.proposed.end(), [](const auto& x) { return x.key == "form_building_above"; });
  ASSERT_NE(p, fourth.proposed.end());
  EXPECT_EQ(p->keyValue, "2");
  outline({{"form_building_above", "2"}, {"form_building_below", "0"}});
  EXPECT_EQ(item("申請書（第四面）", "【イ．地階を除く階数】"), "2");
  // Another number typed stays the person's.
  outline({{"form_building_above", "3"}});
  EXPECT_EQ(item("申請書（第四面）", "【イ．地階を除く階数】"), "3");
}

// S8: a wall drawn over a wall: that there is one already, not that it is too short.
TEST_F(BlankWalk2, AWallDrawnOverAWallIsToldAsSuch) {
  ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"height", 2800}, {"thickness", 160}});
  const auto error = [&](json points) {
    return json::parse(api.execute(json{{"command", "create_wall"}, {"args", {{"points", points}, {"height", 2800}, {"thickness", 120}}}}.dump())).value("error", std::string());
  };
  EXPECT_TRUE(has(error({{0, 0}, {5460, 0}}), "A wall already stands on this line")) << error({{0, 0}, {5460, 0}});
  EXPECT_TRUE(has(error({{5460, 0}, {0, 0}}), "A wall already stands on this line"));
  EXPECT_TRUE(has(error({{0, 0}, {60, 0}}), "shorter than the wall is thick")) << error({{0, 0}, {60, 0}});
}

// S22: what reads no device is not worked out again when a device is put, moved or taken away; any other change does.
TEST_F(BlankWalk2, WhatReadsNoDeviceStaysWhenOnlyDevicesChange) {
  house();
  int made = 0;
  const auto ask = [&](const doc::Document& d) { return d.keptButDevices<int>("blankwalk2", [&] { return ++made; }); };
  EXPECT_EQ(ask(m.document()), 1);
  const auto id = m.placeDevice("smoke_detector", gp_Pnt(5000, 5000, 2400), std::nullopt, "");
  ASSERT_TRUE(id);
  EXPECT_EQ(ask(m.document()), 1);
  ASSERT_TRUE(m.setDevice(*id, gp_Pnt(4000, 5000, 2400), std::nullopt, ""));
  EXPECT_EQ(ask(m.document()), 1);
  // A copy to be read elsewhere takes it over.
  const doc::Document copy(m.document());
  copy.takeKept(m.document());
  EXPECT_EQ(ask(copy), 1);
  m.undo();
  m.undo();
  EXPECT_EQ(ask(m.document()), 1);
  EXPECT_EQ(ask(doc::Document(m.document())), 2);
  ok("create_wall", {{"points", {{2000, 5000}, {8000, 5000}}}, {"height", 2800}, {"thickness", 120}});
  EXPECT_EQ(ask(m.document()), 3);
  // A copy of another model than the one asked last: nothing taken.
  const doc::Document before(m.document());
  m.undo();
  EXPECT_EQ(ask(m.document()), 4);
  before.takeKept(m.document());
  EXPECT_EQ(ask(before), 5);
}

// base518: what reads the devices after all, itself or through a result kept by kept(), is worked out anew when one is put.
TEST_F(BlankWalk2, WhatReadsTheDevicesIsNotKeptOverOne) {
  house();
  int made = 0, inner = 0;
  const auto through = [&](const doc::Document& d) {
    return d.kept<std::size_t>("blankwalk2_inner", [&] { return ++inner, doc::Modeler::devicesIn(d).size(); });
  };
  const auto ask = [&](const doc::Document& d) { return d.keptButDevices<std::size_t>("blankwalk2_outer", [&] { return ++made, through(d); }); };
  (void)through(m.document());  // found there, not made, when the outer one asks
  EXPECT_EQ(ask(m.document()), 0u);
  EXPECT_EQ(ask(m.document()), 0u);
  EXPECT_EQ(made, 1);
  ASSERT_TRUE(m.placeDevice("smoke_detector", gp_Pnt(5000, 5000, 2400), std::nullopt, ""));
  EXPECT_EQ(ask(m.document()), 1u);
  EXPECT_EQ(ask(m.document()), 1u);
  EXPECT_EQ(made, 2);
  EXPECT_EQ(inner, 2);
}

// S22: and the answers are the ones worked out anew: every stage and the checks under them, on a whole house, after devices of the
// kinds that belong to a storey, one moved and one taken away.
TEST(BlankWalk2House, TheAnswersAfterADeviceAreTheOnesWorkedOutAnew) {
  doc::Modeler m;
  test::exampleHouse(m, "h");
  const auto all = [](const doc::Document& d) {
    std::vector<std::string> out;
    for (int stage = 1; stage <= 12; ++stage)
      for (const doc::PermitCheck& c : doc::permitChecks(d, stage)) {
        std::string row = std::to_string(stage) + "|" + c.item + "|" + c.state + "|" + c.details + "|" + (c.attention ? "!" : "");
        for (const auto& t : c.targets) row += "|" + t;
        out.push_back(row);
      }
    for (const auto& r : {construction::checkFrame(d, "{}"), construction::checkWallQuantity(d), construction::columnNValues(d), construction::foundationSupports(d, "{}")}) {
      json said = json::parse(r ? *r : r.error(), nullptr, false);
      const std::function<void(json&)> timeless = [&](json& j) {  // how long it took is no answer
        if (j.is_object()) j.erase("elapsed_ms");
        if (j.is_structured())
          for (auto& part : j) timeless(part);
      };
      timeless(said);
      out.push_back(said.is_discarded() ? (r ? *r : r.error()) : said.dump());
    }
    return out;
  };
  (void)all(m.document());  // kept from here on
  const auto same = [&](const char* when) {
    const doc::Document fresh(m.document());
    const auto kept = all(m.document()), anew = all(fresh);
    ASSERT_EQ(kept.size(), anew.size()) << when;
    // The first place they part, not the whole of a long answer.
    for (std::size_t i = 0; i < kept.size(); ++i) {
      const auto part = std::mismatch(kept[i].begin(), kept[i].end(), anew[i].begin(), anew[i].end());
      const std::size_t from = static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, part.first - kept[i].begin() - 150));
      EXPECT_TRUE(kept[i] == anew[i]) << when << " " << i << "\nkept: " << kept[i].substr(from, 300) << "\nanew: " << anew[i].substr(std::min(from, anew[i].size()), 300);
    }
  };
  const auto rooms = doc::Modeler::roomsIn(m.document());
  std::vector<doc::ObjectId> put;
  std::size_t at = 0;
  for (const char* kind : {"smoke_detector", "heat_detector", "exhaust_fan", "range_hood", "supply_vent", "water_heater", "floor_hatch", "ceiling_hatch", "ceiling_light", "outlet", "ac_outdoor"}) {
    while (at + 1 < rooms.size() && !rooms[at].closed) ++at;
    const gp_Pnt p = rooms[at].at;
    const bool flows = std::string(kind) == "exhaust_fan" || std::string(kind) == "range_hood" || std::string(kind) == "supply_vent";
    const auto id = m.placeDevice(kind, gp_Pnt(p.X() + 300, p.Y(), p.Z() + 2000), flows ? std::optional<gp_Dir>(gp_Dir(1, 0, 0)) : std::nullopt, "");
    ASSERT_TRUE(id) << kind << id.error();
    put.push_back(*id);
    at = (at + 1) % rooms.size();
  }
  same("put");
  ASSERT_TRUE(m.setDevice(put[0], gp_Pnt(3500, 3500, 2900), std::nullopt, ""));
  ASSERT_TRUE(m.remove({put[1]}));
  same("moved and removed");
}
