// Lane houses3 (docs/lanes/houses3.md): faults found by an AI drawing four houses unlike the examples through the commands
// alone (a one-storey 片流れ with 真北 turned 25 degrees; a two-bay-wide house on a flag lot; an L of two storeys with a 下屋 on a
// corner; a site 1.2 m out of level).
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Houses3 : testing::Test {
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
  json frame(json inputs) {
    return ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  struct Part {
    std::string id, key;
    std::array<double, 6> b;
  };
  std::vector<Part> parts(const std::string& kind) const {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind || o.shape.IsNull()) continue;
      Part p{o.id, o.attributes.count("frame_key") ? o.attributes.at("frame_key") : std::string(), {}};
      m.document().worldBounds(o).Get(p.b[0], p.b[1], p.b[2], p.b[3], p.b[4], p.b[5]);
      out.push_back(p);
    }
    return out;
  }
  std::string roofId;
  // A 片流れ over 6 x 6 m, low on the north: its walls run up to it. A site whose road side is not parallel to the house.
  void shedHouse(double height = 3000) {
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"base", 0}, {"height", height}, {"type", "exterior_siding"}});
    roofId = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}}}, {"kind", "shed"}, {"height", height}, {"pitch", 2},
                                {"eave", 600}, {"gable_eave", 450}, {"fall", {0, 1}}})["id"];
    ok("fit_walls_to_roof", {{"roof", roofId}});
  }
  void skewSite() {
    const std::string site = ok("create_polygon", {{"points", {{-3000, -3500, 0}, {11000, -2500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {11000, -2500, 0}}, {"source", "架空の道路台帳"}, {"width_m", 4}});
  }
};
}  // namespace

// 家 A-3・A-2: under a 片流れ the 妻's 間柱 go up by the slope to the high end (the last one stopped half way: its far end was
// taken to be on the 桁), and the 間柱 of the high wall cut at its 小屋貫 are told as cut, not as a clash.
TEST_F(Houses3, AShedsGableStudsReachTheHighEnd) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 561}}, {{"name", "桁天端"}, {"elevation", 3361}}}}});
  ok("create_roof", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}}}, {"kind", "shed"}, {"height", 3361}, {"pitch", 3},
                     {"eave", 600}, {"gable_eave", 450}, {"fall", {0, 1}}});
  frame({{"x_bays", 6}, {"y_bays", 6}, {"storeys", 1}, {"roof", "shed"}, {"ridge_axis", "x"}, {"roof_pitch", 3},
         {"roof_sway", {{"members", "nuki"}, {"when", "over600"}}}});
  std::vector<std::pair<double, double>> heads;  // y, top
  for (const auto& s : parts("stud"))
    if (s.key.find("/gable/") != std::string::npos && std::abs((s.b[0] + s.b[3]) / 2) < 1) heads.emplace_back((s.b[1] + s.b[4]) / 2, s.b[5]);
  std::sort(heads.begin(), heads.end());
  ASSERT_GE(heads.size(), 5u);
  EXPECT_NEAR(heads.front().first, M / 2, 1);
  for (std::size_t i = 1; i < heads.size(); ++i)
    EXPECT_NEAR(heads[i - 1].second - heads[i].second, 0.3 * M, 60) << "y " << heads[i - 1].first << " " << heads[i - 1].second;

  std::vector<std::string> nuki;
  for (const auto& p : parts("roof_nuki")) nuki.push_back(p.id);
  ASSERT_FALSE(nuki.empty());
  for (const auto& r : ok("check_frame", {{"rules", {"COM-01"}}}).at("results")) {
    if (r.value("status", "") != "fail" || !r.contains("targets")) continue;
    for (const auto& t : r.at("targets")) EXPECT_EQ(std::count(nuki.begin(), nuki.end(), t.get<std::string>()), 0) << r.dump();
  }
}

// 家 A-1: a long beam's added column never stands on the 土間's open edge (the 上がり框's line, in the middle of the entrance);
// on a wall's line it still does.
TEST_F(Houses3, NoColumnIsAddedInTheMiddleOfTheEntrance) {
  json inputs = {{"x_bays", 12}, {"y_bays", 8}, {"storeys", 1}, {"roof", "shed"}, {"ridge_axis", "x"},
                 {"earth_floors", json::array({{{"x", {7, 9}}, {"y", {0, 2}}}})}};
  const json open = frame(inputs);
  for (const auto& s : open.at("added_supports")) EXPECT_NE(s.value("at", ""), "X9Y3") << s.dump();
  for (const auto& c : parts("column")) EXPECT_FALSE(std::abs((c.b[0] + c.b[3]) / 2 - 8 * M) < 1 && std::abs((c.b[1] + c.b[4]) / 2 - 2 * M) < 1) << c.key;

  Modeler other;
  api::CommandApi second{other};
  inputs["interior_sills"] = json::array({{{"from", {7, 2}}, {"to", {9, 2}}}});
  const json r = json::parse(second.execute(json{{"command", "generate_frame"},
                                                 {"args", {{"inputs", inputs}, {"preview", false}, {"expected_revision", other.history().revision()}}}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 1000);
  bool onWall = false;
  for (const auto& s : r.at("result").at("added_supports")) onWall = onWall || s.value("at", "") == "X9Y3";
  EXPECT_TRUE(onWall) << r.at("result").at("added_supports").dump();
}

// 家 A-8: the 延焼のおそれのある部分 on a 妻 wall under a 片流れ follows the wall's top, not its box.
TEST_F(Houses3, TheFireRangeStaysOnASlopedWall) {
  ok("set_levels", {{"levels", json::array({{{"name", "1FL"}, {"elevation", 0}}})}});
  shedHouse();
  std::vector<std::size_t> sides;  // the east neighbour's side, 0.9 m off the wall
  const std::string lot = ok("create_polygon", {{"points", {{-1000, -3500, 0}, {7000, -2500, 0}, {7000, 9000, 0}, {-1000, 9000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", lot}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {-1000, -3500, 0}}, {"end", {7000, -2500, 0}}, {"source", "架空の道路台帳"}, {"width_m", 4}});
  const auto geometry = m.document().siteBoundaryGeometry(lot);
  ASSERT_TRUE(geometry);
  for (std::size_t i = 0; i < geometry->vertices.size(); ++i)
    if (geometry->vertices[i].X() == 7000 && geometry->vertices[(i + 1) % geometry->vertices.size()].X() == 7000) sides.push_back(i);
  ASSERT_EQ(sides.size(), 1u);
  ASSERT_TRUE(m.setFireSpreadConditions({sides, true, "架空の調査票"}));
  const auto areas = fireSpreadAreas(m.document(), gp_Dir(1, 0, 0));
  ASSERT_FALSE(areas.empty());
  double low = 1e300, high = -1e300;
  for (const auto& a : areas)
    for (std::size_t i = 2; i < a.corners.size(); ++i) {
      const gp_Pnt& p = a.corners[i];
      // the roof's underside: 3000 at the low wall's line (y = 6000), 2/10 up to the south
      EXPECT_LE(p.Z(), 3000 + 0.2 * (6000 - p.Y()) + 60) << p.Y();
      low = std::min(low, p.Z()), high = std::max(high, p.Z());
    }
  EXPECT_GT(high - low, 900);
}

// 家 A-6: on a site out of square the road's boundary is one upright on an elevation, not two half a metre apart.
TEST_F(Houses3, ARoadSideOutOfSquareIsOneBoundaryOnAnElevation) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  shedHouse();
  skewSite();
  auto spec = draw::elevationView(m.document(), 1);
  spec.title = "東立面図";
  spec.heightDims = true;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  std::vector<double> road, site;
  for (const auto& i : view->items) {
    if (i.kind != draw::Item::Kind::Text || i.points.empty()) continue;
    if (i.text == "道路境界線") road.push_back(i.points.front().X());
    if (i.text == "敷地境界線") site.push_back(i.points.front().X());
  }
  ASSERT_EQ(road.size(), 1u);
  ASSERT_EQ(site.size(), 1u);  // the far side's only
  EXPECT_GT(std::abs(road.front() - site.front()), 10000);
}

// 家 A-7: an elevation's name is the drawing's; where 真北 turns the face to another of the 8 directions the sheet says which.
TEST_F(Houses3, AnElevationTellsTheDirectionItsFaceLooksTo) {
  const gp_Dir south(0, -1, 0);
  EXPECT_EQ(elevationBearingNote(m.document(), south), "");
  ok("set_site_north", {{"angle", 20}, {"source", "架空"}});
  EXPECT_EQ(elevationBearingNote(m.document(), south), "");
  ok("set_site_north", {{"angle", 25}, {"source", "架空"}});
  const std::string note = elevationBearingNote(m.document(), south);
  EXPECT_NE(note.find("「南」"), std::string::npos) << note;
  EXPECT_NE(note.find("南東を向いて"), std::string::npos) << note;
  EXPECT_NE(elevationBearingNote(m.document(), gp_Dir(0, 1, 0)).find("北西を向いて"), std::string::npos);
}

// 家 A-4: the high side of a 片流れ is told beside the 軒桁's height, and never makes 対象外 of what it may bring in.
TEST_F(Houses3, TheHighSideOfAShedIsToldBesideTheEave) {
  shedHouse();
  const auto high = highWallTopZ(m.document(), 3000);
  ASSERT_TRUE(high);
  EXPECT_NEAR(*high, 3000 + 0.2 * 6000, 80);
  EXPECT_FALSE(highWallTopZ(m.document(), 4000));  // no more than 300 over it

  Modeler flat;  // a 切妻's walls: the 妻's peak is not a high side
  api::CommandApi second{flat};
  const auto call = [&](const char* c, json a) { return json::parse(second.execute(json{{"command", c}, {"args", a}}.dump())); };
  call("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"base", 0}, {"height", 3000}, {"type", "exterior_siding"}});
  const json roof = call("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  ASSERT_TRUE(roof.value("ok", false)) << roof.dump();
  ASSERT_TRUE(call("fit_walls_to_roof", {{"roof", roof["result"]["id"]}}).value("ok", false));
  EXPECT_FALSE(highWallTopZ(flat.document(), 3000));
}
