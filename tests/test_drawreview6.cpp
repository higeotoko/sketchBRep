// Lane drawreview6 (docs/lanes/drawreview6.md): what was put right after looking at the examples' sheets again, each on a house
// of the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct DrawReview6 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::vector<ObjectId> sills;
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
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  }
  void sill(gp_Pnt a, gp_Pnt b) {
    Modeler::MemberSpec spec;
    spec.start = a, spec.end = b;
    spec.section.width = spec.section.depth = 120;
    spec.up = gp::DZ();
    spec.anchor.up = 1;
    spec.role = "sill";
    spec.materialClass = "timber";
    const auto id = m.createMember(spec);
    ASSERT_TRUE(id);
    sills.push_back(*id);
  }
  json mat(double edgeDepth) {
    const auto r = m.generateFoundation(json{{"inputs", {{"type", "mat"}, {"sources", sills}, {"edge_depth", edgeDepth}}}}.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json::object();
  }
  double edge(const json& r) { return r["quantities"]["foundation_edge_footing"]["volume_m3"].get<double>(); }
};
}  // namespace

// 例題H (S-09・S-10): the outside wall's 土台 ran on into the house as one piece: no 根入れ部 under any of it.
TEST_F(DrawReview6, AnOutsideRunThatGoesOnIntoTheHouseKeepsItsEdgeFooting) {
  // an L, 6000 × 4000 less the corner x > 3000, y > 2000; the notch's lower side runs on to x = 0 as one 土台
  sill({0, 0, 540}, {6000, 0, 540});
  sill({6000, 0, 540}, {6000, 2000, 540});
  sill({6000, 2000, 540}, {0, 2000, 540});
  sill({3000, 2000, 540}, {3000, 4000, 540});
  sill({3000, 4000, 540}, {0, 4000, 540});
  sill({0, 4000, 540}, {0, 0, 540});
  // the outline's own length, 20 m, × 0.3 × 0.15
  EXPECT_NEAR(edge(mat(150)), 20 * .3 * .15, 0.002);
}

TEST_F(DrawReview6, TheSameHouseWithItsRunCutAtTheCornerHasTheSameEdgeFooting) {
  sill({0, 0, 540}, {6000, 0, 540});
  sill({6000, 0, 540}, {6000, 2000, 540});
  sill({6000, 2000, 540}, {3000, 2000, 540});
  sill({3000, 2000, 540}, {0, 2000, 540});
  sill({3000, 2000, 540}, {3000, 4000, 540});
  sill({3000, 4000, 540}, {0, 4000, 540});
  sill({0, 4000, 540}, {0, 0, 540});
  EXPECT_NEAR(edge(mat(150)), 20 * .3 * .15, 0.002);
}

// 例題N (A-19): a vent on one wall was told to run into the 筋かい of the wall round the corner.
TEST_F(DrawReview6, AVentIsNotToldToMeetTheBraceOfTheWallRoundTheCorner) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  // a brace in the wall X = 6000 rising away from the corner, its foot by the corner
  const std::string brace = ok("create_polygon", {{"points", {{5985, 0, 0}, {5985, 105, 0}, {5985, 1000, 2700}, {5985, 895, 2700}}}})["id"];
  ok("extrude", {{"id", brace}, {"distance", 30}});
  ok("set_attribute", {{"ids", {brace}}, {"key", "kind"}, {"value", "brace"}});
  const std::string vent = ok("place_device", {{"kind", "supply_vent"}, {"position", {5800, 100, 300}}, {"airflow", {0, 1}}, {"note", "100φ FL+300"}})["id"];
  const auto told = [&] {
    const auto fits = siteFits(m.document());
    return std::any_of(fits.begin(), fits.end(), [](const SiteFit& f) { return f.kind == "vent_hole"; });
  };
  EXPECT_FALSE(told());
  // on the brace's own wall it is told
  ok("change_device", {{"id", vent}, {"position", {5900, 600, 1480}}, {"airflow", {-1, 0}}});
  EXPECT_TRUE(told());
}

// 例題N (A-31): a partition under a 切妻's ridge is no high side of a 片流れ.
TEST_F(DrawReview6, APartitionUnderTheRidgeIsNoHighSide) {
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"base", 0}, {"height", 3000}, {"type", "exterior_siding"}});
  ok("create_wall", {{"points", {{200, 3000}, {5800, 3000}}}, {"base", 0}, {"height", 3000}, {"type", "interior_board"}});
  const json roof = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  ok("fit_walls_to_roof", {{"roof", roof["id"]}});
  EXPECT_FALSE(highWallTopZ(m.document(), 3000));
}

// 例題G・N (A-62): a one-storey part's wall, up to its own roof over 2FL, was counted in 2FL's 5 m.
TEST_F(DrawReview6, AOneStoreyPartsWallIsNotCountedOnTheUpperFloor) {
  levels();
  const std::string site = ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
  ok("set_fire_spread_conditions", {{"boundaries", json::array()}, {"parallel_road_confirmed", true}, {"source", "調査票"}});
  const auto wall = [&](double height) {
    return ok("create_wall", {{"points", {{0, 1500}, {6000, 1500}}}, {"base", 0}, {"height", height}, {"type", "exterior_siding"}, {"outside", "right"}})["ids"][0]
        .get<std::string>();
  };
  const std::string low = wall(3900);  // 900 over 2FL
  for (const auto& w : fireSpreadWalls(m.document()).walls) EXPECT_EQ(w.metres, 3) << w.level;
  ok("delete", {{"ids", {low}}});
  wall(5800);
  const auto high = fireSpreadWalls(m.document()).walls;
  EXPECT_TRUE(std::any_of(high.begin(), high.end(), [](const auto& w) { return w.metres == 5; }));
}

// 例題E〜N 建具の姿図: 「内開き」 in the heading and 「外開き」 in the figure's own words.
TEST_F(DrawReview6, AJoineryElevationSaysTheDoorsWayAsTheTableDoes) {
  for (const char* swing : {"in", "out"})
    for (const bool fromHall : {true, false}) {
      Modeler model;
      api::CommandApi on{model};
      const auto rect = [](const char* name, double x0, double y0, double x1, double y1) {
        return json{{"name", name}, {"rect", {x0 * 1000, y0 * 1000, x1 * 1000, y1 * 1000}}, {"openings", json::array()}};
      };
      json door = {{"name", "戸"}, {"kind", "door"}, {"width", 780}, {"height", 2000}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", swing}}}};
      json hall = rect("廊下", 0, 0, 4, 2), toilet = rect("トイレ", 0, 2, 4, 4);
      if (fromHall) door["to"] = "トイレ", hall["openings"].push_back(door);
      else door["to"] = "廊下", toilet["openings"].push_back(door);
      const json r = json::parse(on.execute(json{{"command", "layout_storey"}, {"args", {{"base", 0}, {"height", 2700}, {"rooms", {hall, toilet}}}}}.dump()));
      ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 600);
      const auto rows = openingSchedule(model.document()).rows;
      ASSERT_EQ(rows.size(), 1u);
      const bool in = has(rows[0].fitting, "内開き");
      int said = 0;
      for (const auto& sheet : joineryElevationSheets(model.document()))
        for (const auto& i : sheet.view.items) {
          said += has(i.text, "内開き") || has(i.text, "外開き");
          EXPECT_FALSE(has(i.text, in ? "外開き" : "内開き")) << i.text;
        }
      EXPECT_GT(said, 0);
    }
}

// 例題N (Y5通り 軸組図): 「G06」 stood inside G07 on a leader to the beam across it. No member's words inside another member's body.
TEST_F(DrawReview6, ABeamsMarkIsNotWrittenInAnotherBeam) {
  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  const auto member = [&](const char* mark, double u0, double v0, double u1, double v1, gp_Pnt2d at) {
    draw::View::MemberMark one;
    one.text = mark, one.role = "floor_beam", one.at = at;
    one.body = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    view.members.push_back(one);
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline, i.pen = draw::Pen::Cut, i.closed = true, i.points = one.body;
    view.items.push_back(i);
  };
  member("G07", 0, 0, 8000, 330, {1000, 165});
  member("G06", 4000, 60, 4105, 330, {4052, 195});
  view.members[1].at = {4052, 195};
  for (const double v : {-3000.0, 3000.0}) {  // the storey round it
    draw::Item i;
    i.kind = draw::Item::Kind::Line, i.pen = draw::Pen::Visible, i.points = {{0, v}, {8000, v}};
    view.items.push_back(i);
  }
  draw::SheetSpec o;
  o.scale = 50;
  const auto sheet = draw::layoutSheet(view, o);
  ASSERT_TRUE(sheet.ok()) << sheet.error();
  // G07's body and G06's on the sheet: the two closed outlines, by their widths on paper
  std::vector<std::array<double, 4>> bodies;
  std::map<std::string, gp_Pnt2d> at;
  for (const auto& i : sheet->items) {
    if (has(i.text, "G06")) at["G06"] = i.points.at(0);
    if (has(i.text, "G07")) at["G07"] = i.points.at(0);
    if (i.kind != draw::Item::Kind::Polyline || !i.closed || i.points.size() != 4) continue;
    std::array<double, 4> b{1e300, 1e300, -1e300, -1e300};
    for (const auto& p : i.points) b = {std::min(b[0], p.X()), std::min(b[1], p.Y()), std::max(b[2], p.X()), std::max(b[3], p.Y())};
    if (std::abs(b[2] - b[0] - 8000) < 5) bodies.push_back(b);
  }
  ASSERT_EQ(at.size(), 2u);
  ASSERT_EQ(bodies.size(), 1u);
  const auto& b = bodies[0];
  const auto& p = at["G06"];
  EXPECT_FALSE(p.X() > b[0] && p.X() < b[2] && p.Y() > b[1] && p.Y() < b[3]) << p.X() << "," << p.Y();
}
