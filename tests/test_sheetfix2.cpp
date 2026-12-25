// The findings of reading all of 例題H's sheets again (docs/467, 2026-12-23): one test per cause, on small models.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct SheetFix2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  std::string south;
  // Walls 8000 x 5000 (120 thick, 3000 tall) with a gable roof over them, its eave out to y = -eave, the boundary at -1400.
  void house(double eave) {
    south = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}})["ids"][0];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600}, {"height", 1100}, {"sill", 900}});
    ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4},
                       {"eave", eave}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    const std::string outline =
        ok("create_polygon", {{"points", {{-5000, -1400, 0}, {13000, -1400, 0}, {13000, 10000, 0}, {-5000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  }
  doc::DaylightFactorEstimate estimate() {
    for (const auto& e : doc::daylightFactorEstimates(m.document()))
      if (e.problem.empty() && e.factor >= 0) return e;
    ADD_FAILURE() << "no estimate";
    return {};
  }
};
}  // namespace

// The horizontal distance is from the eave's tip itself, wherever it falls between the 100 mm steps.
TEST_F(SheetFix2, DaylightIsMeasuredFromTheEavesTip) {
  house(756);
  EXPECT_NEAR(estimate().horizontal, 1400 - 756, 0.2);
}

// Lane reviewfix1 (令20条2項1号): a part set back from the opening's plane counts too: an upper storey behind the window,
// its face 1,440 in from the outer face's line of the lower wall, 9,000 high.
TEST_F(SheetFix2, DaylightCountsTheUpperStoreySetBack) {
  south = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}})["ids"][0];
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600}, {"height", 1100}, {"sill", 900}});
  const std::string outline =
      ok("create_polygon", {{"points", {{-5000, -1400, 0}, {13000, -1400, 0}, {13000, 10000, 0}, {-5000, 10000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  const auto low = estimate();
  EXPECT_NEAR(low.vertical, 3000 - 1450, 0.01);
  ok("create_wall", {{"points", {{0, 1500}, {8000, 1500}}}, {"thickness", 120}, {"height", 6000}, {"base", 3000}});
  const auto high = estimate();
  EXPECT_NEAR(high.vertical, 9000 - 1450, 0.01);
  EXPECT_NEAR(high.horizontal, 1400 + 1500 - 60, 0.5);
  EXPECT_LT(high.factor, low.factor);
  EXPECT_NE(high.basis.find("後退した部分"), std::string::npos) << high.basis;
}

// Lane reviewfix1 (excheck1 §4 の 4): a deflection a little over the limit is not written 「1/250 ＞ 1/250」.
TEST(ReviewFix1, ADeflectionJustOverTheLimitReadsSo) {
  EXPECT_EQ(doc::sagDenominatorText(1.0 / 300), "300");
  EXPECT_EQ(doc::sagDenominatorText(1.0 / 250), "250");
  EXPECT_EQ(doc::sagDenominatorText(1.0 / 249.7), "249.7");
  EXPECT_EQ(doc::sagDenominatorText(1.0 / 249.98), "249.98");
  EXPECT_EQ(doc::sagDenominatorText(0), "∞");
}

// A factor given over the model's is told by check_drawing_set; one at or under it is not.
TEST_F(SheetFix2, AGivenDaylightFactorOverTheModelsIsTold) {
  house(756);
  const double model = estimate().factor;
  ASSERT_LT(model, 2.5);
  const auto told = [&] {
    int n = 0;
    for (const auto& d : doc::inputDiffers(m.document())) n += d.kind == "daylight_factor_differs";
    return n;
  };
  EXPECT_EQ(told(), 0);
  ok("set_opening_daylight", {{"host", south}, {"factor", model + 0.3}, {"basis", "架空"}});
  EXPECT_EQ(told(), 1);
  EXPECT_NE(ok("check_drawing_set").dump().find("daylight_factor_differs"), std::string::npos);
  ok("apply_daylight_factors");
  EXPECT_EQ(told(), 0);
}

// In an L-shaped room the arrow stays in the room: the straight way from the room's far arm crosses the notch.
TEST_F(SheetFix2, TheAirsArrowStaysInItsRoom) {
  // the room: 0..6000 x 0..1500 with an arm up at 0..1500 to 6000; the air comes from the arm's top out at the foot's
  // upper wall, x 5000: the straight way comes to it from outside the room.
  const std::vector<gp_Pnt2d> room = {{0, 0}, {6000, 0}, {6000, 1500}, {1500, 1500}, {1500, 6000}, {0, 6000}};
  draw::View view;
  view.maxU = 6000;
  view.maxV = 6000;
  draw::Item frame;
  frame.kind = draw::Item::Kind::Polyline;
  frame.points = room;
  frame.closed = true;
  view.items.push_back(frame);
  view.airflows.push_back({gp_Pnt2d(750, 5000), gp_Pnt2d(5000, 1000), "廊下", room});
  draw::SheetSpec spec;
  spec.scale = 100;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  // the room's corner on the sheet
  const draw::Item* drawn = nullptr;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Polyline && i.points.size() == room.size() && i.labelKey.empty() &&
        std::abs(i.points[0].Distance(i.points[1]) - room[0].Distance(room[1])) < 1)
      drawn = &i;
  ASSERT_NE(drawn, nullptr);
  const gp_Vec2d shift(room[0], drawn->points[0]);
  int arrows = 0;
  for (const auto& i : sheet->items) {
    if (i.labelKey.find("airflow") == std::string::npos) continue;
    ++arrows;
    for (const gp_Pnt2d& q : i.points) {
      const gp_Pnt2d p = q.Translated(-shift);
      EXPECT_TRUE(p.Y() <= 1501 || p.X() <= 1501) << "out of the room at " << p.X() << ", " << p.Y();
    }
  }
  EXPECT_GE(arrows, 1);
}

// A balcony to the house's corner: no cantilever can be on the outline's line, so the front beam runs on out to its end.
TEST_F(SheetFix2, TheBalconysFrontBeamReachesItsEnd) {
  constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;
  std::string south2;
  for (const auto& [base, top] : {std::pair{FL1, FL2}, std::pair{FL2, PLATE}})
    south2 = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                {"type", "exterior_siding"}, {"base", base}, {"height", top - base}})["ids"][3];
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                     {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  ok("create_balcony", {{"host", south2}, {"at", {4 * M, -500}}, {"top", FL2 - 30}, {"width", 4 * M}, {"depth", M}});
  json args = {{"from_walls", true}};
  args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
  args["preview"] = false;
  const json made = ok("generate_frame", args);
  double x1 = -1e9;
  for (const auto& o : m.document().objects()) {
    const auto key = o.attributes.find("frame_key");
    if (key == o.attributes.end() || key->second.rfind("balcony/", 0) != 0 || key->second.find("/front") == std::string::npos) continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    x1 = std::max(x1, d);
  }
  EXPECT_NEAR(x1, 6 * M, 100) << made.at("overhang_members").dump();
  EXPECT_NE(made.at("warnings").dump().find("持ち出して"), std::string::npos);  // still the design's to decide
}

// The drains proposed take the indoor row's size, not the buried pipe's in the row before; of several, the largest.
TEST_F(SheetFix2, DrainsTakeTheIndoorPipesSize) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  const std::string outline = ok("create_polygon", {{"points", {{0, 0, 0}, {12000, 0, 0}, {12000, 12000, 0}, {0, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {9000, 3000}}, {"name", "No.1"}}}}, {"source", "架空"}});
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {3000, 3000, 600}}});
  ok("set_pipe_materials", {{"rows", {{{"system", "drain"}, {"place", "屋外埋設"}, {"material", "VU"}, {"diameter", "100φ"}},
                                      {{"system", "drain"}, {"place", "床下・PS"}, {"material", "VP"}, {"diameter", "40・50・75φ"}}}}});
  const json p = ok("propose_pipe_routes", {{"systems", {"drain"}}});
  ASSERT_FALSE(p["runs"].empty()) << p.dump();
  for (const auto& r : p["runs"]) EXPECT_EQ(r["size"], "75φ");
  EXPECT_NE(p.dump().find("いちばん太い"), std::string::npos);
}

// A door beside a corner: the arrow keeps in its room, clear of the wall's line beside it, though a name is in its way.
TEST_F(SheetFix2, TheAirsArrowMovedOffANameStaysInItsRoom) {
  const std::vector<gp_Pnt2d> room = {{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}};
  draw::View view;
  view.maxU = 3640;
  view.maxV = 2730;
  draw::Item frame;
  frame.kind = draw::Item::Kind::Polyline;
  frame.points = room;
  frame.closed = true;
  view.items.push_back(frame);
  draw::Item name;
  name.kind = draw::Item::Kind::Text;
  name.points = {gp_Pnt2d(900, 700)};
  name.text = "洋室";
  name.height = 300;
  name.hAlign = 1;
  view.items.push_back(name);
  view.airflows.push_back({gp_Pnt2d(1820, 1365), gp_Pnt2d(0, 450), "洋室", room});
  draw::SheetSpec spec;
  spec.scale = 100;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  const draw::Item* drawn = nullptr;
  for (const auto& i : sheet->items)
    if (i.kind == draw::Item::Kind::Polyline && i.points.size() == room.size() && i.labelKey.empty() &&
        std::abs(i.points[0].Distance(i.points[1]) - room[0].Distance(room[1])) < 1)
      drawn = &i;
  ASSERT_NE(drawn, nullptr);
  const gp_Vec2d shift(room[0], drawn->points[0]);
  int arrows = 0;
  for (const auto& i : sheet->items) {
    if (i.labelKey.find("airflow") == std::string::npos) continue;
    ++arrows;
    for (const gp_Pnt2d& q : i.points) {
      const gp_Pnt2d p = q.Translated(-shift);
      EXPECT_TRUE(p.X() > 99 && p.Y() > 99) << p.X() << ", " << p.Y();
    }
  }
  EXPECT_GE(arrows, 1);
}

// The meters and the stop valve stand on the ground, under the lowest floor: the services plan of that storey has them.
TEST_F(SheetFix2, TheServicesPlanShowsWhatStandsOnTheGround) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3600}}}}});
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 6000}, {"base", 600}});
  for (const char* kind : {"water_meter", "stop_valve", "gas_meter"})
    ok("place_device", {{"kind", kind}, {"position", {kind[0] == 'w' ? 7600 : kind[0] == 's' ? 7000 : 8200, -800, 0}}});
  const auto shown = [&](double cut) {
    draw::ViewSpec plan = draw::planView(cut);
    plan.depth = 1500;
    plan.mep = true;
    const auto view = draw::makeView(m.document(), plan);
    EXPECT_TRUE(view) << view.error();
    int n = 0;
    for (const std::string& s : view->symbols)
      for (const char* kind : {"device:water_meter", "device:stop_valve", "device:gas_meter"}) n += s.rfind(kind, 0) == 0;
    return n;
  };
  EXPECT_EQ(shown(2100), 3);  // 1FL + 1500
  EXPECT_EQ(shown(5100), 0);  // 2FL + 1500
}

// A beam's words go on the beam beside the column's × that stands at its middle, not over it.
TEST_F(SheetFix2, AMembersWordsKeepOffTheColumnsMark) {
  draw::View view;
  view.minU = 0, view.maxU = 3640, view.minV = 0, view.maxV = 400;
  const auto beam = [&](double y) {
    draw::Item outline;
    outline.kind = draw::Item::Kind::Polyline;
    outline.closed = true;
    outline.points = {{0, y}, {3640, y}, {3640, y + 120}, {0, y + 120}};
    view.items.push_back(outline);
    return outline.points;
  };
  // beams side by side, so no leader gets out to a clear place
  for (int k = 0; k < 3; ++k) {
    const auto body = beam(k * 140.0);
    view.members.push_back({gp_Pnt2d(1820, k * 140.0 + 60), "G0" + std::to_string(k + 1) + " 240", body});
  }
  const auto words = [&] {  // G02's words, from the left end of the lowest beam
    draw::SheetSpec spec;
    spec.scale = 50;
    const auto sheet = draw::layoutSheet(view, spec);
    EXPECT_TRUE(sheet) << sheet.error();
    gp_Pnt2d origin(1e300, 1e300), at;
    int found = 0;
    for (const auto& i : sheet->items) {
      if (i.pen == draw::Pen::Visible && i.kind != draw::Item::Kind::Text)  // the beams (their lines stop at the words)
        for (const gp_Pnt2d& p : i.points) origin = gp_Pnt2d(std::min(origin.X(), p.X()), std::min(origin.Y(), p.Y()));
      if (i.kind == draw::Item::Kind::Text && i.text == "G02 240") at = i.points[0], ++found;
    }
    EXPECT_EQ(found, 1);
    return gp_Pnt2d(at.X() - origin.X(), at.Y() - origin.Y());
  };
  // The mark put where the words went without it: they go elsewhere.
  const gp_Pnt2d before = words();
  view.markBoxes.push_back({gp_Pnt2d(before.X() + 100, before.Y() + 10), gp_Pnt2d(before.X() + 220, before.Y() + 110)});
  const gp_Pnt2d after = words();
  EXPECT_TRUE(after.X() > before.X() + 220 || after.X() + 400 < before.X() + 100 || after.Y() > before.Y() + 110 || after.Y() + 125 < before.Y() + 10)
      << before.X() << ", " << before.Y() << " -> " << after.X() << ", " << after.Y();
}

// Lane reviewfix1 (excheck1 §4 の 1): two walls as near the boundary but for a rounding: the first in the model is named,
// whichever of the two the rounding favours.
TEST_F(SheetFix2, OfWallsAsNearTheFirstIsNamed) {
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  const std::string first = ok("create_wall", {{"points", {{0, 0}, {3000, 0}}}, {"thickness", 120}, {"height", 3000}})["ids"][0];
  ok("create_wall", {{"points", {{5000, -0.2}, {8000, -0.2}}}, {"thickness", 120}, {"height", 3000}});  // 0.2 mm nearer
  auto r = doc::measureWallPosition(m.document(), 1000, 1000, false);
  ASSERT_TRUE(r.closest) << r.summary;
  EXPECT_EQ(r.closest->id, first);
  ASSERT_TRUE(r.closestNeighbor);
  EXPECT_EQ(r.closestNeighbor->id, first);
  // truly nearer: that one
  const std::string nearer = ok("create_wall", {{"points", {{0, 5000}, {-500, 5000}}}, {"thickness", 120}, {"height", 3000}})["ids"][0];
  r = doc::measureWallPosition(m.document(), 1000, 1000, false);
  ASSERT_TRUE(r.closest);
  EXPECT_EQ(r.closest->id, nearer);
}

// Lane reviewfix1 (excheck1 §4 の 2): all of a wall along the boundary is as near: the point named on it does not move from one
// end to the other with a rounding (例題H: the 「面」 dimension was at another place after the file was opened again).
TEST_F(SheetFix2, TheNearestPointOfAWallAlongTheBoundaryDoesNotJump) {
  const auto measured = [](double tilt) {
    doc::Modeler model;
    api::CommandApi commands{model};
    const auto run = [&](const std::string& command, const json& args) {
      const json r = json::parse(commands.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
      return r.value("result", json());
    };
    const std::string site = run("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
    run("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    run("create_wall", {{"points", {{0, -tilt}, {6000, tilt}}}, {"thickness", 120}, {"height", 3000}});
    return doc::measureWallPosition(model.document(), 1000, 1000, false);
  };
  const auto one = measured(0.002), other = measured(-0.002);
  ASSERT_TRUE(one.closestNeighbor);
  ASSERT_TRUE(other.closestNeighbor);
  EXPECT_NEAR(one.closestNeighbor->neighborMm, other.closestNeighbor->neighborMm, 0.1);
  EXPECT_LT(one.closestNeighbor->neighborAt[0].Distance(other.closestNeighbor->neighborAt[0]), 1.0);
  EXPECT_LT(one.closestNeighbor->nearest[0].Distance(other.closestNeighbor->nearest[0]), 1.0);
}

// Lane reviewfix1 (review10 §2 の 5): the height study's ground against the 平均地盤面 worked out from the 接地外周.
TEST_F(SheetFix2, TheHeightStudysGroundIsHeldToTheAverageGround) {
  house(600);
  ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "yokohama_5"}, {"source", "架空の都市計画図"}});
  const std::string contact = ok("create_polygon", {{"points", {{0, 0, 0}, {8000, 0, 0}, {8000, 5000, 0}, {0, 5000, 0}}}})["id"];
  ok("set_site_ground", {{"outline", contact}, {"datum", "道路の中心"}, {"source", "架空の測量図"}, {"datum_z", -500},
                         {"samples", {{0, 0, 200}, {8000, 0, 200}, {8000, 5000, 200}, {0, 5000, 200}}}});  // the average at z = -300
  const auto study = [&](double ground) {
    ok("set_height_study", {{"ground_z", ground}, {"north_rise_m", 10}, {"district", true}, {"single_north_road", false},
                            {"boundaries", {{{13000, 10000, 0}, {-5000, 10000, 0}}}}});
    int n = 0;
    for (const auto& d : doc::inputDiffers(m.document())) n += d.kind == "height_ground_differs";
    return n;
  };
  EXPECT_EQ(study(0), 1);
  EXPECT_NE(ok("check_drawing_set").dump().find("height_ground_differs"), std::string::npos);
  EXPECT_EQ(study(-300), 0);
}

// Lane reviewfix1 (review10 §2 の 2; 法28条1項): a door's glass is what is counted for daylight when its area is given; a
// hinged door counted whole says so.
TEST_F(SheetFix2, ADoorsGlassIsCountedForDaylight) {
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", wall}, {"openings", {1}}, {"fitting", {{"type", "swing_single"}}}});
  ok("set_opening_daylight", {{"host", wall}, {"factor", 1.0}, {"basis", "架空の値"}});
  const auto row = [&] {
    const auto s = doc::openingSchedule(m.document());
    EXPECT_EQ(s.rows.size(), 1u);
    return s.rows.empty() ? doc::OpeningRow{} : s.rows.front();
  };
  EXPECT_TRUE(row().wholeDoorCounted()) << row().kind << " " << row().fitting;
  EXPECT_NEAR(row().daylightMm2(), 1.6e6, 1);
  ok("set_opening_daylight", {{"host", wall}, {"glass_m2", 0.5}});
  EXPECT_FALSE(row().wholeDoorCounted());
  EXPECT_NEAR(row().daylightMm2(), 0.5e6, 1);
  EXPECT_DOUBLE_EQ(row().daylightFactor, 1.0);  // the rest stays
  // more glass than the door: refused
  const json r = json::parse(api.execute(json{{"command", "set_opening_daylight"}, {"args", {{"host", wall}, {"glass_m2", 1.7}}}}.dump()));
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NEAR(row().glassM2, 0.5, 1e-9);
  // the door made smaller than the glass given: no more than the door is counted
  ok("set_opening_daylight", {{"host", wall}, {"glass_m2", 1.5}});
  EXPECT_FALSE(row().glassOverOpening());
  ok("set_opening_size", {{"host", wall}, {"height", 1200}});
  EXPECT_NEAR(row().glassM2, 1.5, 1e-9);
  EXPECT_TRUE(row().glassOverOpening());
  EXPECT_NEAR(row().daylightMm2(), 0.96e6, 1);
  ok("set_opening_daylight", {{"host", wall}, {"glass_m2", -1}});
  EXPECT_TRUE(row().wholeDoorCounted());
}

// Lane reviewfix1 (review10 §2 の 7): a 庇 over a door is on its storey's plan in dashes and on the storey's over it as seen
// from above, and has its row on the 外部仕上表.
TEST_F(SheetFix2, ACanopyIsOnThePlansAndTheFinishes) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 5800}, {"base", 500}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 900}, {"height", 2100}, {"sill", 0}});
  const auto lines = [&](double cut, double below, draw::Pen pen) {
    draw::ViewSpec plan = draw::planView(cut);
    plan.wallsBelow = below;
    const auto view = draw::makeView(m.document(), plan);
    EXPECT_TRUE(view) << view.error();
    int n = 0;
    for (const auto& i : view->items)
      if (i.kind == draw::Item::Kind::Polyline && i.pen == pen && i.points.size() == 4 && !i.closed &&
          std::abs(i.points[1].Distance(i.points[2]) - 1200) < 0.5 && std::abs(i.points[0].Distance(i.points[1]) - 700) < 0.5)
        ++n;
    return n;
  };
  EXPECT_EQ(lines(1600, 500, draw::Pen::Hidden), 0);
  ok("make_canopy", {{"host", wall}, {"opening", 1}, {"depth", 700}, {"extra", 150}});
  EXPECT_EQ(lines(1600, 500, draw::Pen::Hidden), 1);
  EXPECT_EQ(lines(4500, 3400, draw::Pen::Visible), 1);
  EXPECT_EQ(lines(4500, 3400, draw::Pen::Hidden), 0);
  ok("set_project_outline", {{"items", {{"ext_canopy", "ガルバリウム鋼板 t0.35"}}}});
  const auto t = doc::exteriorFinishTable(m.document());
  EXPECT_TRUE(std::any_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r[0] == "庇" && r[1] == "ガルバリウム鋼板 t0.35"; }));
}
