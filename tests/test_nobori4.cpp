// Lane nobori4 (docs/406 その 22, docs/lanes/nobori4.md): the roof build-up 登り梁＋野地直張り, the 垂木 layer as deep as the
// frame's 垂木, and the sloped ceiling (勾配天井): under the 登り梁 (their top on the roof's underside less their plumb
// depth) or under the roof's underside, its average height for 令21条. Houses of several forms (切妻・片流れ・寄棟, 和小屋
// and 登り梁, one and two storeys), none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"
#include "sbr/doc/SlopedCeiling.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct SlopedCeilingTest : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId, room;
  double fl = 0.0;  // the frame's 1FL
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 800);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  double eaveOf(const json& result) const {
    const std::string id = result.at("levels").at("eave_top");
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << "eave_top";
    return 0;
  }
  // A one-storey house x by y bays (the frame), its walls on the grid's outline and one room inside, the roof on the 桁.
  std::string house(int xBays, int yBays, const std::string& kind, const std::string& framing, json more = json::object(),
                    const std::string& build = "slate") {
    json inputs = {{"x_bays", xBays}, {"y_bays", yBays}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}};
    inputs.merge_patch(more);
    const double eave = eaveOf(frame(inputs));
    for (const auto& l : m.levels())
      if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "1FL") == 0) fl = l.elevation;
    const double X = xBays * M, Y = yBays * M;
    call("create_wall", {{"points", {{0, 0}, {X, 0}, {X, Y}, {0, Y}, {0, 0}}}, {"thickness", 120}, {"height", eave - fl}, {"base", fl}});
    room = call("create_room", {{"at", {X / 2 + 100, Y / 2 + 100}}, {"base", fl}, {"name", "居間"}}).at("id");
    const std::string roof = call("create_roof", {{"outline", json::array({{0, 0}, {X, 0}, {X, Y}, {0, Y}})},
                                                  {"kind", kind}, {"height", eave}, {"pitch", 4}, {"eave", 600},
                                                  {"gable_eave", 450}})
                                 .at("id");
    if (!build.empty()) call("set_roof_type", {{"ids", {roof}}, {"type", build}});
    json r = frame({{"roof_framing", framing}});
    // 登り梁: raise the roof as the frame asks, and make it again
    for (const auto& z : r.value("noboribari", json::array()))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
    frame();
    return roof;
  }
  std::vector<const Object*> ofKind(const std::string& kind) const {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == kind && !o.attributes.count("display_only")) out.push_back(&o);
    return out;
  }
  const Object* ceiling() const {
    const auto all = ofKind("ceiling");
    return all.empty() ? nullptr : all.front();
  }
  json scheduleRow() {
    const json schedule = call("room_schedule", json::object());
    for (const auto& r : schedule.at("rooms"))
      if (r.at("id") == room) return r;
    ADD_FAILURE() << schedule.dump().substr(0, 1500);
    return json::object();
  }
};
}  // namespace

// A flat ceiling is as before: the board at the height, the schedule's height the one typed, no sloped_ceiling.
TEST_F(SlopedCeilingTest, AFlatCeilingIsUnchanged) {
  house(8, 6, "hip", "wagoya");
  call("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  call("make_ceilings", json::object());
  const Object* c = ceiling();
  ASSERT_NE(c, nullptr);
  const Bnd_Box box = m.document().worldBounds(*c);
  EXPECT_NEAR(box.CornerMin().Z(), fl + 2400, 1e-6);
  EXPECT_NEAR(box.CornerMax().Z(), fl + 2410, 1e-6);
  EXPECT_FALSE(c->attributes.count("ceiling_shape"));
  const json row = scheduleRow();
  EXPECT_EQ(row.at("ceiling_height"), 2400);
  EXPECT_EQ(row.at("ceiling_shape"), "flat");
  EXPECT_FALSE(row.contains("sloped_ceiling"));
  call("sloped_ceiling", {{"room", room}}, false);  // not a sloped one
}

// The build-up 登り梁＋野地直張り has no 垂木 layer: the roof's underside is the 野地板's, and the 登り梁's top is there.
TEST_F(SlopedCeilingTest, TheSheathingOnSlopedBeamsBuildUp) {
  const json all = call("roof_types", json::object());
  const json types = all.at("types");
  const auto find = [&](const std::string& id) {
    for (const auto& t : types)
      if (t.at("id") == id) return t;
    return json::object();
  };
  for (const char* base : {"metal_standing_seam", "metal_horizontal", "slate", "clay_tile"}) {
    const json t = find(std::string(base) + "_nobori");
    ASSERT_FALSE(t.empty()) << base;
    EXPECT_NEAR(t.at("thickness").get<double>(), find(base).at("thickness").get<double>() - 60, 1e-9) << base;
    for (const auto& l : t.at("layers")) EXPECT_NE(l.at("role"), "core") << base;
    EXPECT_EQ(t.at("name").get<std::string>().rfind("登り梁 ", 0), 0u);
    EXPECT_LE(t.at("name").get<std::string>().size(), 40u);  // a registered type's name
  }
  EXPECT_TRUE(find("metal_standing_seam_insulated_nobori").empty());  // its core is the insulation between 垂木: not offered
  const std::string roof = house(8, 6, "gable", "noboribari", json::object(), "slate_nobori");
  const json info = call("roof_info", {{"id", roof}});
  EXPECT_NEAR(info.at("thickness").get<double>(), 6 + 1 + 12, 1e-6);
  const auto fits = construction::roofsToFit(m.document(), gp_Trsf());
  ASSERT_EQ(fits.size(), 1u);
  const auto beams = ofKind("sloped_beam");
  ASSERT_FALSE(beams.empty());
  for (const auto* b : beams) {
    double x = 0, y = 0, z = 0;
    ASSERT_EQ(std::sscanf(b->attributes.at("high_end_top").c_str(), "%lf,%lf,%lf", &x, &y, &z), 3);
    const int k = fits.front().planeAt(x, std::clamp(y, 1.0, 6 * M - 1));
    ASSERT_GE(k, 0);
    EXPECT_NEAR(z, fits.front().planes[static_cast<std::size_t>(k)].z(x, y), .5);  // on the 野地板's underside
  }
}

// A 切妻 of 登り梁: the ceiling under the 登り梁 (their top less 240 plumb), its average = volume / area, the board made
// along it, the schedule's height the average.
TEST_F(SlopedCeilingTest, AGableOfSlopedBeams) {
  house(8, 6, "gable", "noboribari", json::object(), "slate_nobori");
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  const json c = call("sloped_ceiling", {{"room", room}});
  EXPECT_TRUE(c.at("under_beams").get<bool>());
  const double plumb = 240 * std::sqrt(1 + .4 * .4);
  bool sloped = false;
  for (const auto& p : c.at("pieces"))
    if (!p.at("flat").get<bool>()) {
      sloped = true;
      EXPECT_NEAR(p.at("drop").get<double>(), plumb, .1);
    }
  EXPECT_TRUE(sloped);
  // average rounded to the mm
  EXPECT_NEAR(c.at("average").get<double>() * c.at("area_m2").get<double>() / 1e3, c.at("volume_m3").get<double>(),
              c.at("area_m2").get<double>() * 0.6 / 1e3);
  EXPECT_LT(c.at("lowest").get<double>(), c.at("average").get<double>());
  EXPECT_GT(c.at("highest").get<double>(), c.at("average").get<double>());
  EXPECT_NEAR(c.at("uncovered_m2").get<double>(), 0, 1e-6);
  // over a 登り梁's middle: its top less its plumb depth
  const auto beams = ofKind("sloped_beam");
  ASSERT_FALSE(beams.empty());
  const auto sc = slopedCeilingOfRoom(m.document(), room);
  ASSERT_TRUE(sc);
  int checked = 0;
  for (const auto* b : beams) {
    double x0, y0, z0, x1, y1, z1;
    std::sscanf(b->attributes.at("low_end_top").c_str(), "%lf,%lf,%lf", &x0, &y0, &z0);
    std::sscanf(b->attributes.at("high_end_top").c_str(), "%lf,%lf,%lf", &x1, &y1, &z1);
    const auto z = slopedCeilingZ(*sc, (x0 + x1) / 2, (y0 + y1) / 2);
    if (!z) continue;  // over a wall line, outside the room's inner outline
    EXPECT_NEAR(*z, (z0 + z1) / 2 - plumb, .5);
    ++checked;
  }
  EXPECT_GT(checked, 0);
  call("make_ceilings", json::object());
  const Object* board = ceiling();
  ASSERT_NE(board, nullptr);
  EXPECT_EQ(board->attributes.at("ceiling_shape"), "sloped");
  const Bnd_Box box = m.document().worldBounds(*board);
  EXPECT_NEAR(box.CornerMin().Z(), fl + c.at("lowest").get<double>(), 1.0);
  EXPECT_NEAR(box.CornerMax().Z(), fl + c.at("highest").get<double>() + 10, 1.0);
  const json row = scheduleRow();
  EXPECT_EQ(row.at("ceiling_shape"), "sloped");
  EXPECT_NEAR(row.at("ceiling_height").get<double>(), c.at("average").get<double>(), 0.5);
  // back to flat: the ceiling height typed makes the flat board again (one step)
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "flat"}, {"ceiling_height", 2400}});
  ASSERT_NE(ceiling(), nullptr);
  EXPECT_NEAR(m.document().worldBounds(*ceiling()).CornerMin().Z(), fl + 2400, 1e-6);
  EXPECT_EQ(ofKind("ceiling").size(), 1u);
}

// base503 (例題N 主寝室): the 平面図 and the 平面詳細図 tell a 勾配天井's height as its average (the first said it as a flat one's, the
// second not at all); flat again: the height typed.
TEST_F(SlopedCeilingTest, ThePlansTellItsAverageHeight) {
  house(8, 6, "gable", "noboribari", json::object(), "slate_nobori");
  const auto words = [&](bool detail) {
    draw::ViewSpec plan = draw::planView(fl + 1100);
    plan.depth = 1500;
    plan.excludeTags = planExcludedTags();
    std::string all;
    const auto take = [&](const draw::View& view) {
      for (const auto& i : view.items) all += i.text + "\n";
    };
    if (detail) {
      for (const auto& s : planDetailSheets(m.document(), plan, "1FL 平面詳細図", 50, "A3")) take(s.view);
    } else if (const auto view = draw::makeView(m.document(), plan)) {
      take(*view);
    }
    return all;
  };
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  EXPECT_NE(words(false).find("(平均CH"), std::string::npos) << words(false);
  EXPECT_NE(words(true).find("平均CH="), std::string::npos) << words(true);
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "flat"}, {"ceiling_height", 2400}});
  EXPECT_NE(words(false).find("(CH2400)"), std::string::npos) << words(false);
  EXPECT_NE(words(true).find("CH=2,400"), std::string::npos) << words(true);
  EXPECT_EQ(words(true).find("平均"), std::string::npos);
}

// A 片流れ of 和小屋 (垂木 on 母屋): no 登り梁, the ceiling under the roof's underside (the 垂木 layer's bottom).
TEST_F(SlopedCeilingTest, AShedOfRaftersFollowsTheRoof) {
  house(6, 5, "shed", "wagoya", {{"roof", "shed"}});
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  const json c = call("sloped_ceiling", {{"room", room}});
  EXPECT_FALSE(c.at("under_beams").get<bool>());
  const auto fits = construction::roofsToFit(m.document(), gp_Trsf());
  ASSERT_EQ(fits.size(), 1u);
  ASSERT_EQ(fits.front().planes.size(), 1u);
  const auto sc = slopedCeilingOfRoom(m.document(), room);
  ASSERT_TRUE(sc);
  const auto& plane = fits.front().planes.front();
  for (const auto& [x, y] : {std::pair{1000.0, 1000.0}, std::pair{4000.0, 3500.0}}) {
    const auto z = slopedCeilingZ(*sc, x, y);
    ASSERT_TRUE(z);
    EXPECT_NEAR(*z, plane.z(x, y), 1e-6);
  }
  EXPECT_NEAR(c.at("highest").get<double>() - c.at("lowest").get<double>(),
              plane.slope() * (5 * M - 120), 1.0);  // across the room's inner width, one way
}

// A 寄棟 with a ceiling height given: the ceiling follows the roof up to it, flat above; the average lies between.
TEST_F(SlopedCeilingTest, AHipCappedAtTheCeilingHeight) {
  house(8, 6, "hip", "noboribari", json::object(), "metal_standing_seam_nobori");
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  const json free = call("sloped_ceiling", {{"room", room}});
  const double cap = std::round(free.at("lowest").get<double>() + 400);
  ASSERT_LT(cap, free.at("highest").get<double>());
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}, {"ceiling_height", cap}});
  const json c = call("sloped_ceiling", {{"room", room}});
  EXPECT_NEAR(c.at("highest").get<double>(), cap, 0.5);
  EXPECT_NEAR(c.at("lowest").get<double>(), free.at("lowest").get<double>(), 0.5);
  bool flat = false;
  for (const auto& p : c.at("pieces")) flat |= p.at("flat").get<bool>();
  EXPECT_TRUE(flat);
  EXPECT_LT(c.at("average").get<double>(), cap);
  EXPECT_GT(c.at("average").get<double>(), free.at("lowest").get<double>());
  call("make_ceilings", json::object());
  EXPECT_NEAR(m.document().worldBounds(*ceiling()).CornerMax().Z(), fl + cap + 10, 1.0);
}

// The rules: 令21条 reads the average; a sloped ceiling is not with 天井なし.
TEST_F(SlopedCeilingTest, TheRulesReadTheAverage) {
  house(8, 6, "gable", "noboribari", json::object(), "slate_nobori");
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  call("set_room_daylight", {{"id", room}, {"kind", "dwelling"}});
  bool found = false;
  for (const auto& check : permitRoomLawChecks(m.document()))
    if (check.item == "居室の天井の高さ") {
      found = true;
      EXPECT_NE(check.details.find("勾配天井の室"), std::string::npos) << check.details;
    }
  EXPECT_TRUE(found);
  call("set_room_finish", {{"id", room}, {"no_ceiling", true}}, false);
}

// Two storeys' worth of levels: a 1F room under the 2F floor takes no roof over the 2F; under a 下屋 it does.
TEST_F(SlopedCeilingTest, ARoomUnderTheUpperFloorTakesNoRoofAbove) {
  call("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  call("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  room = call("create_room", {{"at", {3000, 2000}}, {"name", "寝室"}}).at("id");
  call("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "gable"},
                       {"height", 5600}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  call("sloped_ceiling", {{"room", room}}, false);
  const std::string lower = call("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})},
                                                {"kind", "shed"}, {"height", 2700}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 450}})
                                .at("id");
  const json c = call("sloped_ceiling", {{"room", room}});
  for (const auto& p : c.at("pieces")) EXPECT_EQ(p.at("roof"), lower);  // the 下屋, not the roof over the 2F
  EXPECT_LT(c.at("highest").get<double>(), 5600);
}

// frameinputs 聞く事 6: the 垂木 layer as deep as the frame's 垂木 (50×75), for every roof of the build-up.
TEST_F(SlopedCeilingTest, TheRafterLayerTakesTheFramesRafter) {
  const std::string roof = house(8, 6, "gable", "wagoya", {{"sections", {{"rafter", "TIMBER-50x75"}}}}, "metal_standing_seam");
  const double before = call("roof_info", {{"id", roof}}).at("thickness");
  const json fit = call("set_roof_rafter_layer", {{"ids", {roof}}});
  EXPECT_NEAR(fit.at("depth").get<double>(), 75, 1e-9);
  const json info = call("roof_info", {{"id", roof}});
  EXPECT_NEAR(info.at("thickness").get<double>(), before + 15, 1e-6);
  bool layer = false;
  for (const auto& l : info.at("layers"))
    if (l.at("name") == "垂木（小屋組）") layer = std::abs(l.at("thickness").get<double>() - 75) < 1e-9;
  EXPECT_TRUE(layer) << info.dump();
  EXPECT_NEAR(call("set_roof_rafter_layer", {{"ids", {roof}}, {"depth", 60}}).at("depth").get<double>(), 60, 1e-9);
  // a build-up with no 垂木 layer has none to fit
  call("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam_nobori"}});
  call("set_roof_rafter_layer", {{"ids", {roof}}}, false);
}

// The drawings: the section writes the average (平均CH=) and draws the ceiling cut along the roof; the 矩計図 the height
// over its cut (（勾配天井）); the 展開図 goes up to the ceiling's highest and gives its average. A flat room as before.
TEST_F(SlopedCeilingTest, TheDrawingsShowTheSlopedCeiling) {
  house(8, 6, "gable", "noboribari", json::object(), "slate_nobori");
  const std::string south = [&] {
    for (const auto* w : ofKind("wall")) return w->id;
    return std::string();
  }();
  call("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, fl + 1500}}, {"sill", 900}, {"width", 1650},
                          {"height", 1100}});
  call("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  call("make_ceilings", json::object());
  const json c = call("sloped_ceiling", {{"room", room}});
  const auto mm = [](double v) {
    std::string t = std::to_string(std::llround(v));
    if (t.size() > 3) t.insert(t.size() - 3, ",");
    return t;
  };
  const std::string average = mm(c.at("average").get<double>());
  // 展開図
  call("set_detail_drawings", {{"elevation_rooms", {room}}});
  const auto elevations = interiorElevationDrawings(m.document());
  ASSERT_EQ(elevations.size(), 1u);
  int dims = 0;
  for (const auto& d : elevations[0].view.dimensions) dims += d.text == "平均CH=" + average;
  EXPECT_GE(dims, 1);
  bool table = false;  // its table's 天井高: the average and the range
  for (const auto& r : elevations[0].table.rows)
    table |= r.size() > 1 && r[0] == "天井高" && r[1].find("勾配天井 平均 " + average) == 0;
  EXPECT_TRUE(table);
  // 矩計図
  bool sloped = false;
  std::string seen;
  for (const auto& d : kanabakariDrawings(m.document()))
    for (const auto& dim : d.view.dimensions) sloped |= dim.text.rfind("この位置の高さ ", 0) == 0, seen += dim.text + " / ";
  std::string levels;
  for (const auto& l : m.levels()) levels += l.name + "=" + std::to_string(l.elevation) + " ";
  EXPECT_TRUE(sloped) << seen << " | " << levels;
  // Lane mockreview3 (模擬審査 3 回目、例題N): its 仕上げ row's height at the wall's inside face is the ceiling's lowest there (the
  // eaves' side), not the one 600 mm further in (2,913 for 2,673).
  const std::string lowest = mm(c.at("lowest").get<double>());
  std::string finishes;
  bool atFace = false;
  for (const auto& d : kanabakariDrawings(m.document()))
    for (const auto& r : d.table.rows)
      for (const auto& cell : r)
        if (cell.find("外壁の内側の面で ") != std::string::npos)
          finishes += cell + " / ", atFace |= cell.find("外壁の内側の面で " + lowest + "）") != std::string::npos;
  EXPECT_TRUE(atFace) << lowest << " | " << finishes;
  // 断面図
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool written = false;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].find("断面図") != std::string::npos && set->names[i].find("矩計") == std::string::npos)
      for (const auto& item : set->sheets[i].items) written |= item.kind == draw::Item::Kind::Text && item.text == "平均CH=" + average;
  EXPECT_TRUE(written);
}
