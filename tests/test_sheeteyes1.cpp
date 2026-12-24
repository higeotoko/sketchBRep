// Lane sheeteyes1 (docs/lanes/sheeteyes1.md): what eyes found on the submitted sheets of 例題E・F・G, each on a house of the
// test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionAssist.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct SheetEyes1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json());
  }
  std::string box(double x, double y, double z, double w, double d, double h, const char* kind) {
    const std::string id = ok("create_box", {{"origin", {x, y, z}}, {"width", w}, {"depth", d}, {"height", h}})["id"];
    ok("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", kind}});
    return id;
  }
  // The four walls of 6,000 x 4,000: south, east, north, west.
  std::vector<std::string> walls(double base = 0, double height = 2700) {
    return ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"},
                              {"base", base}, {"height", height}})["ids"].get<std::vector<std::string>>();
  }
  void window(const std::string& host, int face, double x, double y, double sill = 900) {
    ok("place_openings", {{"host", host}, {"face_normal", {0, face, 0}}, {"at", {x, y, sill + 550}}, {"width", 1650}, {"height", 1100},
                          {"sill", sill}, {"fitting", {{"type", "sliding_double"}}}});
  }
};
}  // namespace

// 例題E: 南の窓と北の窓が並ぶ所が見付面積から抜けていた (1.155 m², 必要壁量 57 cm).
TEST(SheetEyes1Cells, OnlyWhatIsShutInIsAHole) {
  // a ring with one cell in it, and a notch open to the top
  const std::vector<std::uint8_t> ring = {0, 0, 0, 0, 0, 0, 0,  //
                                          0, 1, 1, 1, 1, 1, 0,  //
                                          0, 1, 0, 1, 0, 1, 0,  //
                                          0, 1, 1, 1, 0, 1, 0,  //
                                          0, 0, 0, 0, 0, 0, 0};
  EXPECT_EQ(construction::enclosedCells(ring, 7, 5), std::vector<std::size_t>{2 * 7 + 2});
  EXPECT_TRUE(construction::enclosedCells({1, 0, 1, 1}, 2, 2).empty());
}
TEST_F(SheetEyes1, WindowsInLineAreTheWallInTheWindArea) {
  const auto w = walls();
  // the storey's band ends inside the window's height as well (例題E: the upper line runs through the windows)
  const std::vector<double> cuts = {500, 1500};
  const auto before = construction::windStoreyAreas(m.document(), false, cuts);
  window(w[0], -1, 3000, 0);
  window(w[2], 1, 3000, 4000);
  const auto after = construction::windStoreyAreas(m.document(), false, cuts);
  ASSERT_EQ(before.size(), 2u);
  ASSERT_EQ(after.size(), 2u);
  EXPECT_NEAR(after[0], before[0], 1.0);
  EXPECT_NEAR(after[1], before[1], 1.0);
}

// 例題F: 「軒の出 600」 over a cut beside the eave, and a box of insulation round the empty room.
TEST_F(SheetEyes1, TheEaveIsCutWhereTheRoofIsAndTheInsulationStaysOpen) {
  // A two-storey part (x 0..4,000) and a longer lower wall in line with it, its frame 20 mm proud of it to the south.
  ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 5000}, {0, 5000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 3200}});
  ok("create_wall", {{"points", {{4300, -20}, {16000, -20}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2600}});
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {4000, 0}, {4000, 5000}, {0, 5000}}}, {"kind", "gable"}, {"height", 3200},
                                              {"pitch", 4}, {"eave", 600}, {"verge", 450}})["id"];
  for (const Object& o : m.document().objects())
    if (o.attributes.count("kind") && (o.attributes.at("kind") == "wall" || o.id == roof))
      ok("set_insulation", {{"ids", {o.id}}, {"material", "グラスウール"}, {"thickness_mm", 90}, {"placement", "fill"}, {"source", "架空"}});
  const auto detail = eaveDetail(m.document());
  ASSERT_TRUE(detail);
  EXPECT_LT(detail->view.spec.frame.Location().X(), 4450.0) << "under the roof";
  ASSERT_TRUE(detail->view.spec.window);
  const auto w = *detail->view.spec.window;
  int drawn = 0;
  for (const auto& item : detail->view.items) {
    if (item.pen != draw::Pen::Insulation) continue;
    ++drawn;
    ASSERT_GE(item.points.size(), 2u);
    EXPECT_FALSE(item.closed);
    for (std::size_t k = 0; k + 1 < item.points.size(); ++k) {
      const auto &a = item.points[k], &b = item.points[k + 1];
      EXPECT_FALSE(std::abs(a.X() - w[2]) < 0.5 && std::abs(b.X() - w[2]) < 0.5) << "along the window's right edge";
      EXPECT_FALSE(std::abs(a.Y() - w[1]) < 0.5 && std::abs(b.Y() - w[1]) < 0.5) << "along the window's lower edge";
    }
  }
  EXPECT_GT(drawn, 0);
}

// 例題E・F・G: vents and fans on a column's centre, and in a window's head.
TEST_F(SheetEyes1, AVentsHoleInAColumnOrAWindowIsTold) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const auto w = walls();
  window(w[0], -1, 4000, 0);
  box(1767.5, -52.5, 0, 105, 105, 2600, "column");
  const std::string vent = ok("place_device", {{"kind", "supply_vent"}, {"position", {1820, 100, 2100}}, {"airflow", {0, 1}}, {"note", "100φ FL+2100"}})["id"];
  auto issues = deviceHoleIssues(m.document());
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_FALSE(issues[0].window);
  EXPECT_EQ(issues[0].device, vent);
  EXPECT_TRUE(has(issues[0].text, "1FLの給気口")) << issues[0].text;
  EXPECT_TRUE(has(issues[0].text, "柱に 100 mm")) << issues[0].text;
  // told by stage 9's checks and by the drawing set's
  const auto rows = sheetAgreementChecks(m.document());
  EXPECT_TRUE(std::any_of(rows.begin(), rows.end(), [](const PermitCheck& r) { return r.item == "換気の穴と柱・梁・窓" && r.state == "要確認"; }));
  const auto findings = sheetAgreementFindings(m.document());
  EXPECT_TRUE(std::any_of(findings.begin(), findings.end(), [](const auto& f) { return f.kind == "vent_hole_blocked"; }));
  // beside the column: clear; at the window's head (900 + 1,100 = 2,000): told
  ok("change_device", {{"id", vent}, {"position", {2300, 100, 2100}}});
  EXPECT_TRUE(deviceHoleIssues(m.document()).empty());
  ok("change_device", {{"id", vent}, {"position", {4000, 100, 2000}}});
  issues = deviceHoleIssues(m.document());
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_TRUE(issues[0].window) << issues[0].text;
  // in the middle of the room: at no wall
  ok("change_device", {{"id", vent}, {"position", {3000, 2000, 2100}}});
  EXPECT_TRUE(deviceHoleIssues(m.document()).empty());
}

// 例題F・G: the 浸透ます as the ます and again as where they drain to.
TEST_F(SheetEyes1, SoakawaysAreOnePlace) {
  RainRoute r;
  r.basins = r.soaking = 2;
  r.outlet = "敷地内浸透（雨水浸透桝 2 か所）";
  EXPECT_TRUE(r.basinsAreOutlet());
  EXPECT_FALSE(has(r.words(), "雨水ます 2")) << r.words();
  r.outlet = "道路側溝";
  EXPECT_FALSE(r.basinsAreOutlet());
  EXPECT_TRUE(has(r.words(), "雨水ます 2")) << r.words();
  r.outlet = "敷地内浸透";
  r.soaking = 1;  // one ます on the way
  EXPECT_FALSE(r.basinsAreOutlet());
}

// 例題G: 200 % on the 面積の表, 160 % on the others; 「その他の区域」 未入力 on the 計画概要, given on the 申請書.
TEST_F(SheetEyes1, TheAreaTableAndTheOutlineSayWhatTheApplicationSays) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  walls();
  ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 0}, {"thickness", 150}});
  ok("set_site_boundary", {{"points", {{-2000, -2000}, {12000, -2000}, {12000, 10000}, {-2000, 10000}}}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {-2000, -2000, 0}}, {"end", {12000, -2000, 0}}, {"width_m", 4.0}, {"frontage_m", 14.0},
                       {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "yokohama_3"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"designated_far", "200"}, {"fire_zone", "article22"}}}});
  std::string ratio, zones;
  for (const auto& r : scheduleTable(m.document(), 2).rows)
    if (!r.empty() && r[0] == "容積率") ratio = r.back();
  EXPECT_TRUE(has(ratio, "160 %")) << ratio;
  EXPECT_FALSE(has(ratio, "200 %")) << ratio;
  for (const auto& r : scheduleTable(m.document(), 10).rows)
    if (r.size() > 1 && r[0] == "その他の区域、地域、地区又は街区") zones = r[1];
  EXPECT_EQ(zones, permitOtherZones(m.document()));
  EXPECT_TRUE(has(zones, "法第22条区域")) << zones;
  EXPECT_TRUE(has(zones, "高度地区")) << zones;
}
