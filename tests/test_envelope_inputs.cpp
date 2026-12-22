// docs/lanes/energy1.md (lane energy1): A3-2 段1, the envelope's input table for the national web programs: parts with
// their direction, adjacent space, area, insulation, 工法, the openings' values and overhangs, earth floors, the floor
// areas by class, the stage 9 rows, the tables and the AI's commands. Nothing is worked out (no UA).
#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {

// GL -500, 1FL 0, 2FL 3000. An 8000 x 6000 storey (walls 200 thick on their centre lines, 3000 high), an inner wall at
// x = 2000; two windows 1600 x 1200 in the south wall; a floor slab (top 0) over the whole; rooms 玄関 (2000 x 6000) and
// LDK (6000 x 6000).
struct EnvelopeInputs : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string south, east, inner, slab, entrance, ldk;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                          {"thickness", 200}, {"height", 3000}})["ids"];
    south = walls[0];
    east = walls[1];
    inner = ok("create_wall", {{"points", {{2000, 0}, {2000, 6000}}}, {"thickness", 100}, {"height", 3000}})["ids"][0];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    entrance = ok("create_room", {{"at", {1000, 3000}}, {"name", "玄関"}})["id"];
    ldk = ok("create_room", {{"at", {5000, 3000}}, {"name", "LDK"}})["id"];
  }
  json inputs() { return ok("envelope_inputs"); }
  std::vector<json> parts(const json& all, const std::string& part) {
    std::vector<json> out;
    for (const json& p : all["parts"])
      if (p["part"] == part) out.push_back(p);
    return out;
  }
  json partOf(const json& all, const std::string& id, const std::string& part) {
    for (const json& p : all["parts"])
      if (p["id"] == id && p["part"] == part) return p;
    ADD_FAILURE() << "no " << part << " for " << id << ": " << all.dump();
    return json();
  }
  bool missingHas(const json& p, const std::string& word) {
    for (const json& m : p["missing"])
      if (m.get<std::string>().find(word) != std::string::npos) return true;
    return false;
  }
  void site(const std::string& route) {
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", route}, {"region", 6}, {"source", "架空の案内"}});
  }
};

}  // namespace

// The outer walls are found by which side is clear; the inner wall (both sides meet walls) is not part of the envelope.
// Areas: 壁芯 × height − openings, m² to 1/100. Directions against 真北 once the north is given.
TEST_F(EnvelopeInputs, WallsAndOpeningsFromTheShape) {
  json all = inputs();
  const auto walls = parts(all, "wall");
  EXPECT_EQ(walls.size(), 4u) << all.dump();
  for (const json& w : walls) EXPECT_NE(w["id"], inner);
  const json s = partOf(all, south, "wall");
  EXPECT_NEAR(s["area_m2"].get<double>(), 8.0 * 3.0 - 2 * 1.6 * 1.2, 0.35) << s.dump();
  EXPECT_EQ(s["adjacent"], "outside");
  EXPECT_FALSE(s["adjacent_given"].get<bool>());
  EXPECT_EQ(s["direction"], "");  // no north yet
  EXPECT_TRUE(missingHas(s, "断熱の仕様"));
  EXPECT_EQ(s["method"], "pillar");  // the only 工法 of a wall, guessed for a fill (none given: fill)
  const auto windows = parts(all, "window");
  ASSERT_EQ(windows.size(), 2u) << all.dump();
  EXPECT_DOUBLE_EQ(windows[0]["area_m2"].get<double>(), 1.92);
  EXPECT_TRUE(missingHas(windows[0], "熱貫流率"));
  EXPECT_EQ(windows[0]["overhang"], "none");
  bool northMissing = false;
  for (const json& m : all["missing"]) northMissing |= m["what"].get<std::string>().find("北") == 0;
  EXPECT_TRUE(northMissing) << all["missing"].dump();

  ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  all = inputs();
  EXPECT_EQ(partOf(all, south, "wall")["direction"], "S");
  EXPECT_EQ(partOf(all, east, "wall")["direction"], "E");
  EXPECT_EQ(parts(all, "window")[0]["direction"], "S");
  // North 30° clockwise from the model's +Y: the south wall faces 150° from north: 南東.
  ok("set_site_north", {{"angle", 30}, {"source", "架空の測量図"}});
  all = inputs();
  EXPECT_EQ(partOf(all, south, "wall")["direction"], "SE");
  EXPECT_EQ(partOf(all, south, "wall")["direction_label"], "南東");
}

// The lowest floor is 床 over a 外気に通じる床裏 (guess), its 工法 to choose; 玄関 is an earth floor (guessed from its kind)
// whose area comes off the floor; its perimeter runs along the outer walls (2 + 6 + 2 m) and its top over GL.
TEST_F(EnvelopeInputs, FloorsEarthFloorsAndFloorAreas) {
  json all = inputs();
  const json floor = partOf(all, slab, "floor");
  EXPECT_EQ(floor["direction"], "bottom");
  EXPECT_EQ(floor["adjacent"], "close");
  EXPECT_EQ(floor["method"], "");
  EXPECT_TRUE(missingHas(floor, "工法"));
  const json earth = partOf(all, entrance, "earth_floor");
  EXPECT_NEAR(earth["area_m2"].get<double>(), 12.0, 0.01) << earth.dump();
  EXPECT_NEAR(floor["area_m2"].get<double>(), 48.0 - 12.0, 0.01) << floor.dump();
  EXPECT_NEAR(earth["perimeter_m"].get<double>(), 10.0, 0.05) << earth.dump();
  EXPECT_NEAR(earth["height_over_ground_mm"].get<double>(), 500.0, 1.0) << earth.dump();  // FL 0 − GL −500
  EXPECT_TRUE(missingHas(earth, "土間の高さ"));
  ok("set_room_finish", {{"id", entrance}, {"floor_offset", -180}});
  all = inputs();
  EXPECT_NEAR(partOf(all, entrance, "earth_floor")["height_over_ground_mm"].get<double>(), 320.0, 1.0);
  EXPECT_FALSE(missingHas(partOf(all, entrance, "earth_floor"), "土間の高さ"));
  // floor areas: LDK main 36, 玄関 non 12; n = 48 / 30
  const json f = all["floor_areas"];
  EXPECT_NEAR(f["main_m2"].get<double>(), 36.0, 0.01) << f.dump();
  EXPECT_NEAR(f["non_m2"].get<double>(), 12.0, 0.01);
  EXPECT_NEAR(f["total_m2"].get<double>(), 48.0, 0.01);
  EXPECT_NEAR(f["occupants"].get<double>(), 1.6, 1e-9);
  EXPECT_DOUBLE_EQ(sbr::doc::virtualOccupants(29.99), 1.0);
  EXPECT_DOUBLE_EQ(sbr::doc::virtualOccupants(120.0), 4.0);
  // Said not to be an earth floor: gone, and the floor is whole again.
  ok("set_envelope_inputs", {{"items", {{{"id", entrance}, {"earth_floor", "no"}}}}});
  all = inputs();
  EXPECT_TRUE(parts(all, "earth_floor").empty());
  EXPECT_NEAR(partOf(all, slab, "floor")["area_m2"].get<double>(), 48.0, 0.01);
}

// set_envelope_inputs: several parts in one undo step; a value that does not fit refuses the whole; "" back to the guess.
TEST_F(EnvelopeInputs, InputsByTheAIInOneUndoStep) {
  const auto steps = modeler.history().undoCount();
  ok("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}},
                                         {{"id", east}, {"adjacent", "separator"}},
                                         {{"id", south}, {"index", 1}, {"frame", "wood_resin"}}}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  json all = inputs();
  EXPECT_EQ(partOf(all, slab, "floor")["method"], "rigid");
  EXPECT_TRUE(partOf(all, slab, "floor")["method_given"].get<bool>());
  EXPECT_EQ(partOf(all, east, "wall")["adjacent"], "separator");
  EXPECT_EQ(parts(all, "window")[0]["frame"], "wood_resin");
  EXPECT_EQ(parts(all, "window")[1]["frame"], "");
  const std::string before = modeler.document().find(slab)->attributes.at("envelope");
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "pillar"}}}}})["ok"].get<bool>());  // a wall's
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", ""}}, {{"id", east}, {"adjacent", "sky"}}}}})["ok"].get<bool>());
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", south}, {"index", 9}, {"frame", "metal"}}}}})["ok"].get<bool>());
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", slab}, {"earth_floor", "yes"}}}}})["ok"].get<bool>());  // rooms only
  EXPECT_EQ(modeler.document().find(slab)->attributes.at("envelope"), before);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  // 外皮でない: out of the table.
  ok("set_envelope_inputs", {{"items", {{{"id", east}, {"adjacent", "none"}}}}});
  EXPECT_EQ(parts(inputs(), "wall").size(), 3u);
  ok("set_envelope_inputs", {{"items", {{{"id", east}, {"adjacent", ""}}}}});
  EXPECT_EQ(partOf(inputs(), east, "wall")["adjacent"], "outside");
  ASSERT_TRUE(modeler.undo());
  ASSERT_TRUE(modeler.undo());
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(modeler.document().find(slab)->attributes.count("envelope"), 0u);
}

// A roof without insulation over ceilings without it: the roof is the row, its insulation missing; with insulation its
// area is the outline's inside along the slope (4 寸: 48 / cos(atan 0.4)). An insulated ceiling under it: the ceiling is
// the row (上面, 小屋裏 guessed as 外気に通じる空間, 工法 桁・梁間), the roof is not.
TEST_F(EnvelopeInputs, RoofsAndCeilings) {
  const std::string roof =
      ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}})["id"];
  json all = inputs();
  json r = partOf(all, roof, "roof");
  EXPECT_EQ(r["direction"], "top");
  EXPECT_TRUE(missingHas(r, "屋根か、下の天井に"));
  EXPECT_NEAR(r["area_m2"].get<double>(), 48.0 / std::cos(std::atan(0.4)), 0.2) << r.dump();
  // Found on 例題E: a gable wall fitted up to the roof counts its triangle as it is (not its box): 6 m × 3 m + 6 × 1.2 / 2.
  EXPECT_NEAR(partOf(all, east, "wall")["area_m2"].get<double>(), 18.0, 0.05);
  ok("fit_walls_to_roof", {{"roof", roof}});
  const json gable = partOf(inputs(), east, "wall");
  EXPECT_NEAR(gable["area_m2"].get<double>(), 18.0 + 3.6, 0.5) << gable.dump();
  ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 90}, {"conductivity", 0.020},
                        {"placement", "fill"}, {"source", "架空のカタログ"}});
  r = partOf(inputs(), roof, "roof");
  EXPECT_EQ(r["method"], "rafter");
  EXPECT_NE(r["insulation"].get<std::string>().find("R 4.50"), std::string::npos) << r.dump();
  ok("set_insulation", {{"ids", {roof}}, {"material", ""}, {"thickness_mm", 0}, {"source", ""}});
  ok("set_room_finish", {{"id", ldk}, {"ceiling_height", 2400}});
  const json made = ok("make_ceilings", {{"rooms", {ldk}}});
  std::string ceiling;
  for (const auto& o : modeler.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "ceiling") ceiling = o.id;
  ASSERT_FALSE(ceiling.empty()) << made.dump();
  ok("set_insulation", {{"ids", {ceiling}}, {"material", "グラスウール 16K"}, {"thickness_mm", 155}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "架空のカタログ"}});
  all = inputs();
  const json c = partOf(all, ceiling, "ceiling");
  EXPECT_EQ(c["direction"], "top");
  EXPECT_EQ(c["adjacent"], "open");
  EXPECT_EQ(c["method"], "beam");
  EXPECT_GT(c["area_m2"].get<double>(), 30.0);
  EXPECT_TRUE(parts(all, "roof").empty()) << all.dump();
}

// Stage 9 has the rows (not under 仕様基準); the tables 17 / 18 read the same; the drawing set has them under 性能基準.
TEST_F(EnvelopeInputs, StageNineRowsTablesAndTheDrawingSet) {
  const auto rows = [&] {
    std::map<std::string, std::string> out;
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array())) out[r["item"]] = r["state"];
    return out;
  };
  auto nine = rows();
  EXPECT_EQ(nine["外皮の入力表"], "未入力");
  EXPECT_EQ(nine["床面積の区分（一次エネ）"], "入力済み");  // 玄関・LDK have kinds from their names
  const sbr::draw::Table t = sbr::doc::scheduleTable(modeler.document(), 17);
  EXPECT_EQ(t.title, "外皮の入力表");
  ASSERT_FALSE(t.rows.empty());
  EXPECT_EQ(t.headers.front(), "部位");
  EXPECT_NE(sbr::doc::tableCsv(t).find("工法・断熱の位置"), std::string::npos);
  const sbr::draw::Table f = sbr::doc::scheduleTable(modeler.document(), 18);
  bool occupants = false;
  for (const auto& r : f.rows) occupants |= r[0] == "仮想居住人数";
  EXPECT_TRUE(occupants);
  EXPECT_EQ(sbr::doc::envelopeTableTargets(modeler.document(), 17).size(), sbr::doc::envelopeInputs(modeler.document()).parts.size());
  const auto names = [&] {
    sbr::doc::DrawingSetSpec spec;
    spec.sections = false;
    const auto set = sbr::doc::drawingSet(modeler.document(), spec);
    EXPECT_TRUE(set) << set.error();
    return set ? set->names : std::vector<std::string>{};
  };
  const auto has = [](const std::vector<std::string>& n, const std::string& w) {
    for (const auto& x : n)
      if (x.find(w) != std::string::npos) return true;
    return false;
  };
  site("spec");
  EXPECT_FALSE(rows().count("外皮の入力表"));  // 仕様基準: not needed
  EXPECT_FALSE(has(names(), "外皮の入力表"));
  ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
  EXPECT_TRUE(rows().count("外皮の入力表"));
  EXPECT_TRUE(has(names(), "外皮の入力表"));
  EXPECT_TRUE(has(names(), "床面積の区分"));
}

// Found on 例題E (a timber frame's floor boards only, no floor tool floor): the lowest storey's rooms give the floor rows
// (area, 下面) and say to make the floor. A hinged door with its sill on the floor is a door; a sliding sash down to the
// floor (掃き出し窓) is a window.
TEST_F(EnvelopeInputs, FloorsFromRoomsAndDoorsOrWindows) {
  ok("delete", {{"ids", {slab}}});
  json all = inputs();
  const json floor = partOf(all, ldk, "floor");
  EXPECT_NEAR(floor["area_m2"].get<double>(), 36.0, 0.01) << floor.dump();
  EXPECT_EQ(floor["direction"], "bottom");
  EXPECT_TRUE(missingHas(floor, "床ツール"));
  EXPECT_EQ(parts(all, "floor").size(), 1u);  // 玄関 is an earth floor
  EXPECT_FALSE(call("set_envelope_inputs", {{"items", {{{"id", ldk}, {"method", "rigid"}}}}})["ok"].get<bool>());
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"count", 2}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", east}, {"openings", {1}}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
  ok("set_opening_fittings", {{"host", east}, {"openings", {2}}, {"fitting", {{"type", "sliding_double"}}}});
  all = inputs();
  int doors = 0, eastWindows = 0;
  for (const json& p : all["parts"])
    if (p["id"] == east) (p["part"] == "door" ? doors : eastWindows) += p["part"] == "door" || p["part"] == "window";
  EXPECT_EQ(doors, 1) << all.dump();
  EXPECT_EQ(eastWindows, 1) << all.dump();
}

// 開口部仕様表 (仕様基準) reads the same: 告示第266号 1(3)ロ is for openings mostly of transparent material, so a sliding sash down
// to the floor (marked AD…) is a 窓 there, checked for its solar gain and in the 窓の面積の合計; a hinged door is a ドア. Before
// (例題H's AD3) the sash was a ドア and its solar gain never looked at.
TEST_F(EnvelopeInputs, TheSpecificationTableReadsASlidingSashDownToTheFloorAsAWindow) {
  ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"count", 2}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", east}, {"openings", {1}}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
  ok("set_opening_fittings", {{"host", east}, {"openings", {2}}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_performance", {{"host", east}, {"u_value", 2.33}, {"source", "架空のカタログ"}});
  const sbr::draw::Table table = sbr::doc::openingSpecificationTable(modeler.document());
  int doors = 0, sashes = 0;
  for (const auto& r : table.rows) {
    if (r.at(3) != "U=2.33") continue;
    if (r.at(0) == "ドア") {
      ++doors;
      EXPECT_EQ(r.at(6).find("η"), std::string::npos) << r.at(6);
    } else if (r.at(2).find("引") != std::string::npos) {
      ++sashes;
      EXPECT_EQ(r.at(0), "窓");
      EXPECT_NE(r.at(6).find("η≦0.59"), std::string::npos) << r.at(6);
      EXPECT_NE(r.at(7).find("η 未入力"), std::string::npos) << r.at(7);
    }
  }
  EXPECT_EQ(doors, 1);
  EXPECT_EQ(sashes, 1);
}
