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

#include "../src/core/src/DrawingInternal.h"
#include "../src/core/src/SiteOutward.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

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
  // GL 0, 1FL 600; the outer walls of 6 x 4 bays, a door 800 x 2000 in the middle of the south wall; the ground at the
  // walls measured 0 on the north and `south` on the south.
  std::string southWall;
  void slopedHouse(double south) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                      {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    southWall = w.at("ids")[3];
    ok("place_openings", {{"host", southWall}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    const std::string lot = ok("create_polygon", {{"points", {{-3000, -4000, 0}, {9000, -4000, 0}, {9000, 7000, 0}, {-3000, 7000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", lot}, {"source", "架空の測量図"}});
    const std::string foot = ok("create_polygon", {{"points", {{0, 0, 0}, {6 * M, 0, 0}, {6 * M, 4 * M, 0}, {0, 4 * M, 0}}}})["id"];
    ok("set_site_ground", {{"outline", foot}, {"datum", "架空の KBM"}, {"source", "架空の測量図"}, {"datum_z", 0},
                           {"samples", {{0, 0, south}, {6 * M, 0, south}, {6 * M, 4 * M, 0}, {0, 4 * M, 0}}}});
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
  const json checked = ok("check_frame", {{"rules", {"COM-01"}}});  // kept: a loop over a temporary's member would dangle
  for (const auto& r : checked.at("results")) {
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

// 家 B-2: out of a 旗竿地 at a side whose other side holds the middle of the corners: by the way round, not by that middle.
TEST(Houses3Site, OutOfAFlagLotIsByItsOutline) {
  // a 2 m pole up to a lot 12 x 10: the middle of the corners is east of the pole's east side
  const std::vector<gp_Pnt> lot = {{0, 0, 0}, {2000, 0, 0}, {2000, 15000, 0}, {12000, 15000, 0}, {12000, 25000, 0}, {0, 25000, 0}};
  for (const bool turned : {false, true}) {
    std::vector<gp_Pnt> v = lot;
    if (turned) std::reverse(v.begin(), v.end());
    EXPECT_NEAR(detail::siteOutward(v, lot[1], lot[2]).X(), 1, 1e-9);
    EXPECT_NEAR(detail::siteOutward(v, lot[2], lot[1]).X(), 1, 1e-9);
    EXPECT_NEAR(detail::siteOutward(v, lot[2], lot[3]).Y(), -1, 1e-9);
    EXPECT_NEAR(detail::siteOutward(v, lot[5], lot[0]).X(), -1, 1e-9);
    EXPECT_NEAR(detail::siteOutward(v, lot[4], lot[5]).Y(), 1, 1e-9);
  }
}

// 家 B-3・C-4: the 建蔽率 over its limit is told, on the area table too; after the relief given it is compared with that.
TEST_F(Houses3, TheCoverageIsComparedWithItsLimitAfterRelief) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});  // the area table's storey
  shedHouse();
  skewSite();
  EXPECT_EQ(coverageExceeded(m.document()), "");  // no limit given
  ok("set_project_outline", {{"items", {{"designated_coverage", "10"}, {"designated_far", "80"}}}});
  EXPECT_TRUE(has(coverageExceeded(m.document()), "指定建蔽率 10 % を超えています"));
  const auto stage = [&] {
    for (const PermitCheck& c : permitElevationChecks(m.document()))
      if (c.item == "建蔽率（法第53条）") return c.state;
    return std::string();
  };
  EXPECT_EQ(stage(), "限度を超える");
  ok("set_project_outline", {{"items", {{"form_coverage_special", "60"}}}});
  EXPECT_EQ(coverageExceeded(m.document()), "");
  EXPECT_EQ(stage(), "参考値内");  // docs/406 その 46 E
  EXPECT_TRUE(coverageLimit(m.document()).relieved);
  EXPECT_NEAR(coverageLimit(m.document()).percent, 60, 1e-9);
}

// 家 B-5・B-14: on 「着工前に確かめる事」: what does not fit as drawn is a row (it was dropped with SiteFit's short words), the
// short words and a bare 「未入力」 are none.
TEST(Houses3Words, WhatDoesNotFitIsARowBeforeWork) {
  draw::Sheet sheet;
  sheet.scale = 1;
  double y = 200;
  for (const char* text : {"注1　要確認（このままでは納まりません）：床の厚さ。", "注2　要確認（このままでは納まりません）：梁の端が受けに載っていません。", "注3　未入力。"}) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text;
    i.text = text, i.height = 2.5, i.points = {gp_Pnt2d(10, y -= 10)};
    sheet.items.push_back(i);
  }
  WorkPaper paper;
  paper.number = "S-05", paper.name = "2階床伏図", paper.sheet = &sheet;
  const draw::Table t = beforeWorkTable({paper}, {});
  ASSERT_EQ(t.rows.size(), 1u) << testing::PrintToString(t.rows);
  EXPECT_EQ(t.rows[0][0], "要確認");
  EXPECT_TRUE(has(t.rows[0][1], "梁の端が受けに載っていません")) << t.rows[0][1];
}

// 家 B-6: a type of one layer is a build-up (it was 「構成 未入力」), with no line between layers.
TEST_F(Houses3, OneLayerIsABuildUp) {
  ok("define_type", {{"name", "合板だけ"}, {"part", "floor"}, {"layers", {{{"name", "構造用合板"}, {"thickness", 24}}}}});
  const std::string slab = ok("create_slab", {{"outline", {{0, 0}, {3000, 0}, {3000, 3000}, {0, 3000}}}, {"top", 0}, {"thickness", 24}})["id"];
  ok("set_type_name", {{"ids", {slab}}, {"name", "合板だけ"}});
  const Object& o = *m.document().find(slab);
  const auto usage = Modeler::layerUsage(m.document(), o);
  ASSERT_TRUE(usage);
  ASSERT_EQ(usage->layers.size(), 1u);
  EXPECT_EQ(usage->layers[0].name, "構造用合板");
  EXPECT_TRUE(Modeler::typeLayerDepths(m.document(), o).empty());
}

// 家 D-7・D-4・B-7: a porch at a door over lower ground is made from that ground; its 「GL+」 is the drawings' GL; past the
// boundary it is told.
TEST_F(Houses3, APorchStandsOnTheGroundAtItsDoor) {
  slopedHouse(-900);
  ok("make_porch", {{"host", southWall}, {"opening", 1}, {"depth", 1200}});
  const auto porches = porchesIn(m.document());
  ASSERT_EQ(porches.size(), 1u);
  EXPECT_NEAR(porches[0].groundZ, -900, 1);
  EXPECT_NEAR(porches[0].topZ, 420, 1);  // the door's foot 600 - 180
  std::string words;
  for (const PermitCheck& c : porchSiteChecks(m.document())) words += c.details;
  EXPECT_TRUE(has(words, "GL+420")) << words;
  EXPECT_FALSE(has(words, "GL+1320")) << words;
  EXPECT_TRUE(has(words, "足元の地盤 GL")) << words;
  EXPECT_TRUE(siteOverhangs(m.document()).empty());
  Modeler other;  // the same porch on a lot whose south side is 800 from the wall's line
  api::CommandApi second{other};
  const auto call = [&](const char* c, json a) { return json::parse(second.execute(json{{"command", c}, {"args", a}}.dump())); };
  const json w = call("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  const std::string south = w.at("result").at("ids")[3];
  call("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  const json made = call("make_porch", {{"host", south}, {"opening", 1}, {"depth", 1200}});
  ASSERT_TRUE(made.value("ok", false)) << made.dump();
  const json side = call("create_polygon", {{"points", {{-3000, -800, 0}, {9000, -800, 0}, {9000, 7000, 0}, {-3000, 7000, 0}}}});
  ASSERT_TRUE(call("set_site_boundary", {{"outline", side["result"]["id"]}, {"source", "架空の測量図"}}).value("ok", false));
  const auto over = siteOverhangs(other.document());
  ASSERT_EQ(over.size(), 1u);
  EXPECT_EQ(over[0].kind, "porch");
  EXPECT_TRUE(has(siteOverhangText(over[0]), "ポーチ・外の段"));
}

// 家 D-3・D-5: the steps up to the entrance outside are told on the first storey's plan, and are no hole of the second floor.
TEST_F(Houses3, AnOutsideStairIsNoHoleOfTheSecondFloor) {
  slopedHouse(-900);
  ok("create_stair", {{"path", {{2000, -3500}, {2000, -1500}}}, {"base", -900}, {"rise", 1300}, {"width", 1000}});
  EXPECT_TRUE(floorHoles(m.document(), "second_floor").empty());
  const auto toldOn = [&](double floorZ) {
    for (const std::string& n : planSheetNotes(m.document(), floorZ))
      if (has(n, "外の階段")) return true;
    return false;
  };
  EXPECT_TRUE(toldOn(600));
  EXPECT_FALSE(toldOn(3500));
  ok("create_stair", {{"path", {{1000, 500}, {1000, 3200}}}, {"base", 600}, {"rise", 2900}, {"width", 800}});
  EXPECT_EQ(floorHoles(m.document(), "second_floor").size(), 1u);
}

// 家 D-2: a section without the heights (a 矩計図, a detail) has the measured ground, not the site's flat outline.
TEST_F(Houses3, ADetailSectionHasTheMeasuredGround) {
  slopedHouse(-900);
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(2000, 2000, 0), gp_Dir(1, 0, 0));
  spec.paperScale = 30;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  double low = 1e300, high = -1e300;
  for (const auto& i : view->items)
    if (i.pen == draw::Pen::Ground)
      for (const auto& p : i.points) low = std::min(low, p.Y()), high = std::max(high, p.Y());
  ASSERT_LT(low, high);
  EXPECT_NEAR(high - low, 900, 1);
  EXPECT_TRUE(std::any_of(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& b) { return b.text == "地盤 -900"; }));
}

// 家 C-2: the roof's 火打 at the corners of a plan one bay deep do not cross each other.
TEST_F(Houses3, TheCornerBracesOfANarrowRoofDoNotCross) {
  frame({{"x_bays", 6}, {"y_bays", 1}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}});
  std::vector<Part> braces;
  for (const auto& p : parts("horizontal_brace"))
    if (p.key.find("floor/") == std::string::npos) braces.push_back(p);
  ASSERT_EQ(braces.size(), 4u);
  for (std::size_t i = 0; i < braces.size(); ++i)
    for (std::size_t j = i + 1; j < braces.size(); ++j) {
      const auto &a = braces[i].b, &b = braces[j].b;
      EXPECT_FALSE(a[0] < b[3] - 1 && b[0] < a[3] - 1 && a[1] < b[4] - 1 && b[1] < a[4] - 1) << braces[i].key << " " << braces[j].key;
    }
}

// 家 C-5: a 下屋 round a corner has an arrow and a pitch for each of its slopes on the upper storey's plan.
TEST_F(Houses3, AHippedLeanToHasAnArrowPerSlope) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  ok("create_wall", {{"points", {{0, 0}, {10920, 0}, {10920, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
  ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
  ok("create_slab", {{"outline", {{0, 0}, {5460, 0}, {5460, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
  ok("create_roof", {{"outline", {{5460, 0}, {10920, 0}, {10920, 5460}, {5460, 5460}}}, {"kind", "hip"}, {"height", 2900}, {"pitch", 3}, {"eave", 450}});
  draw::ViewSpec spec = draw::planView(4000);  // as the drawing set makes the 2FL's
  spec.depth = 1500;
  spec.wallsBelow = 2900;
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  EXPECT_EQ(std::count_if(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& b) { return b.text == "勾配 3/10"; }), 4);
}

// 家 D-1・B-9: the N value's first storey is the frame's first storey whatever the 壁量計算's floors are called; the wall
// quantity table has the model's floor area where none was given.
TEST_F(Houses3, TheFirstStoreyIsNotReadFromTheFloorsName) {
  frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2},
         {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}, {{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  std::array<double, 2> fl{};
  for (const auto& l : m.document().settings().levels) {
    if (has(l.name, "1FL")) fl[0] = l.elevation;
    if (has(l.name, "2FL")) fl[1] = l.elevation;
  }
  for (const double z : fl)
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", z}});
  const auto floor = [](const char* id, const char* name) {
    return json{{"id", id}, {"name", name}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  const auto wall = [](const char* id, const char* on) {
    return json{{"id", id}, {"floor", on}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {M, 0}}, {"height_mm", 2700}, {"verified", true}};
  };
  ok("set_wall_calculation", {{"inputs", {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                          {"floors", {floor("1F", "1階"), floor("2F", "2階")}}, {"walls", {wall("a", "1F"), wall("b", "2F")}}}}});
  int first = 0, second = 0;
  const json n = ok("column_n_values");
  for (const auto& c : n.at("columns")) {
    EXPECT_EQ(c.at("storey").get<int>(), c.at("floor_id") == "1F" ? 1 : 2) << c.dump();
    (c.at("floor_id") == "1F" ? first : second)++;
  }
  EXPECT_GT(first, 0);
  EXPECT_GT(second, 0);
  for (const auto& h : draw::detail::holdDownColumns(m.document())) EXPECT_EQ(h.firstStorey, h.floorId == "1F");
  const json q = ok("check_wall_quantity");
  for (const auto& r : q.at("rows")) EXPECT_NEAR(r.value("area_used_m2", 0.0), 6 * 4 * M * M / 1e6, 0.02) << r.dump();
}
