// Lane smallfix9 (docs/lanes/smallfix9.md):
// - 4: a house whose 小屋裏物置 is taken with the attic storage tool (set_attic_storages) and floored with a slab, with
//   and without a level for that floor (「ロフトFL」), one storey and two: the outline's 階数, the class (新2号／新3号),
//   the wall quantity and the stage 5 stair rows are those of the house without the slab (owner 2026-12-09);
// - 2: an inner wall's door in line with the entrance door is not read as facing the road (daylight estimates);
// - 3: the site plan's face distance is drawn once when the district plan's wall line is 法54条's;
// - 1: the road slant of a corner site's second road on the elevation that sees it across.
#include <gtest/gtest.h>

#include <cmath>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Seen {
  std::string storeys, modelClass, wall, stairs;
  int classStoreys = 0;
};

// How the loft is made: the storage only; its floor as a slab at its floor's height; that slab on a level of its own
// (ロフトFL), the storage taken from the storey under it; the same with the storage taken on the loft's level.
enum class Loft { StorageOnly, Slab, SlabOnLevel, StorageOnLoftLevel };

struct House {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  // 6 × 4 bays, walls 2,700 high on each storey (to the plate, past the ceiling at 2,400), a floor on each storey.
  // The loft is over the top storey at its ceiling (2,400 above its floor), 3,640 × 1,820.
  Seen build(bool twoStoreys, Loft loft) {
    const double top = twoStoreys ? 3400 : 500;
    const double floorZ = top + 2400;
    std::vector<FloorLevel> levels{{"", "1FL", 500}};
    if (twoStoreys) levels.push_back({"", "2FL", 3400});
    const bool own = loft == Loft::SlabOnLevel || loft == Loft::StorageOnLoftLevel;
    if (own) levels.push_back({"", "ロフトFL", floorZ});
    EXPECT_TRUE(m.setLevels(levels));
    for (double z : twoStoreys ? std::vector<double>{500, 3400} : std::vector<double>{500}) {
      ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                         {"height", 2700}, {"base", z}});
      ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", z}, {"thickness", 24}});
    }
    const json outline = json::array({{M, M}, {5 * M, M}, {5 * M, 3 * M}, {M, 3 * M}});
    const std::string storey = twoStoreys ? "2FL" : "1FL";
    ok("set_attic_storages", {{"items", json::array({{{"name", "ロフト"}, {"level", loft == Loft::StorageOnLoftLevel ? "ロフトFL" : storey},
                                                      {"outline", outline}, {"floor_z", floorZ}, {"h_max", 1400}, {"h_avg", 1100}}})}});
    if (loft != Loft::StorageOnly) ok("create_slab", {{"outline", outline}, {"top", floorZ}, {"thickness", 24}});
    return seen(twoStoreys);
  }
  Seen seen(bool twoStoreys) {
    Seen s;
    const draw::Table outline = scheduleTable(m.document(), 10);
    for (const auto& row : outline.rows)
      if (!row.empty() && row[0] == "階数") s.storeys = row.size() > 1 ? row[1] : "";
    const AttachmentExemption exemption = attachmentExemption(m.document());
    s.modelClass = exemption.buildingClass.model;
    s.classStoreys = exemption.buildingClass.storeys;
    json floors = json::array();
    const auto floor = [](const char* id, const char* name, double weight) {
      return json{{"id", id}, {"name", name}, {"area_m2", 19.8744}, {"weight_kn", weight}, {"wind_x_m2", 20}, {"wind_y_m2", 10},
                  {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    };
    floors.push_back(floor("1F", "1階", 120));
    if (twoStoreys) floors.push_back(floor("2F", "2階", 60));
    const json inputs{{"height_m", twoStoreys ? 6 : 3.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                      {"input_basis", "計算テストの仮想入力"}, {"floors", floors}, {"walls", json::array()}};
    const auto wall = construction::checkWallQuantity(m.document(), json{{"inputs", inputs}}.dump());
    EXPECT_TRUE(wall) << wall.error();
    if (wall) s.wall = json::parse(*wall).value("rows", json::array()).dump();
    for (const PermitCheck& c : permitStairChecks(m.document())) s.stairs += c.item + "=" + c.state + "：" + c.details + "\n";
    return s;
  }
};
}  // namespace

TEST(Smallfix9Loft, AtticStorageFlooredWithASlabChangesNoStoreyClassWallOrStairRow) {
  for (const bool two : {false, true}) {
    House plain;
    const Seen want = plain.build(two, Loft::StorageOnly);
    EXPECT_EQ(want.storeys, two ? "地上 2" : "地上 1");
    EXPECT_EQ(want.classStoreys, two ? 2 : 1);
    EXPECT_EQ(want.modelClass, two ? "2" : "3");
    EXPECT_NE(want.wall.find("attic_m2"), std::string::npos) << want.wall;  // the storage's a is in the wall quantity
    if (!two) EXPECT_NE(want.stairs.find("対象外"), std::string::npos) << want.stairs;
    for (const Loft loft : {Loft::Slab, Loft::SlabOnLevel, Loft::StorageOnLoftLevel}) {
      House house;
      const Seen got = house.build(two, loft);
      const std::string where = std::string(two ? "2 階建て" : "平屋") + " の作り " + std::to_string(static_cast<int>(loft));
      EXPECT_EQ(got.storeys, want.storeys) << where;
      EXPECT_EQ(got.classStoreys, want.classStoreys) << where;
      EXPECT_EQ(got.modelClass, want.modelClass) << where;
      EXPECT_EQ(got.wall, want.wall) << where;
      EXPECT_EQ(got.stairs, want.stairs) << where;
    }
  }
}

namespace {
struct Smallfix9 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // 13.000 × 16.000, the road (6.0 m) on the east; a box of 9,100 × 9,100.
  void site() {
    const json outline = ok("create_polygon", {{"points", {{-2000, -3000, 0}, {11000, -3000, 0}, {11000, 13000, 0}, {-2000, 13000, 0}}}});
    ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {11000, -3000, 0}}, {"end", {11000, 13000, 0}}, {"width_m", 6.0}, {"kind", "法42条1項1号道路"},
                         {"source", "架空の道路"}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {9100, 0}, {9100, 9100}, {0, 9100}, {0, 0}})}, {"type", "exterior_siding"},
                       {"height", 2700}, {"base", 500}});
  }
  draw::View view(draw::ViewSpec spec) {
    spec.paperScale = 100;
    auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  static int dimensionsStarting(const draw::View& v, const std::string& head) {
    int n = 0;
    for (const auto& d : v.dimensions) n += d.text.rfind(head, 0) == 0;
    return n;
  }
  static bool textStarting(const draw::View& v, const std::string& head) {
    for (const auto& i : v.items)
      if (i.kind == draw::Item::Kind::Text && i.text.rfind(head, 0) == 0) return true;
    return false;
  }
  static bool noteHas(const draw::View& v, const std::string& words) {
    for (const auto& n : v.calculationNotes)
      if (n.find(words) != std::string::npos) return true;
    return false;
  }
};
}  // namespace

// 2. A door of an inner wall in line with the entrance door, the inner wall taller than the outer walls (fitted up to a
// roof): its rays met no wall towards the road (through the entrance door, over the outer wall's top) and it was read
// as facing the road. The opening schedule's inner wall decides.
TEST_F(Smallfix9, AnInnerDoorInLineWithTheEntranceDoesNotFaceTheRoad) {
  site();
  ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  const std::string inner =
      ok("create_wall", {{"points", {{4550, 0}, {4550, 9100}}}, {"type", "interior_board"}, {"height", 3500}, {"base", 500}})["ids"][0];
  std::string outer;
  double eastMost = -1e300;
  for (const auto& o : m.document().objects()) {  // the east wall (x 9,100)
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall" || o.id == inner) continue;
    const Bnd_Box b = m.document().worldBounds(o);
    if (b.IsVoid() || b.CornerMax().X() < 9000) continue;
    if (outer.empty() || b.CornerMin().X() > eastMost) outer = o.id, eastMost = b.CornerMin().X();
  }
  ASSERT_FALSE(outer.empty());
  ok("place_openings", {{"host", inner}, {"at", {4550, 4000, 500}}, {"face_normal", {1, 0, 0}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  // The entrance: the east (road side) wall, straight across.
  ok("place_openings", {{"host", outer}, {"at", {9100, 4000, 500}}, {"face_normal", {1, 0, 0}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  const auto estimates = daylightFactorEstimates(m.document());
  int innerRows = 0, entrance = 0;
  for (const auto& e : estimates) {
    if (e.host == inner) {
      ++innerRows;
      EXPECT_FALSE(e.facesRoad) << e.mark;
      EXPECT_NE(e.problem.find("内壁の開口"), std::string::npos) << e.problem;
    } else if (e.facesRoad) {
      ++entrance;
    }
  }
  EXPECT_EQ(innerRows, 1);
  EXPECT_EQ(entrance, 1);  // the entrance door still faces the road
}

// 3. The nearest faces' distances are in the line's note, on the road's side and the others' (lane siteplan1: as dimensions they
// ran beside the walls' own distances).
TEST_F(Smallfix9, TheFaceDistancesAreInTheSetbackLinesNote) {
  site();
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  const auto district = [](double road, double neighbor) {
    return json{{"status", "inside"}, {"name", "架空の地区計画"}, {"subarea", "B地区"},
                {"source", {{"title", "架空の条例 別表"}, {"checked_on", "2026-12-09"}, {"note", "テストのための値"}}},
                {"items", {{"wall_position", {{"road_m", road}, {"neighbor_m", neighbor}}}, {"max_height", "none"},
                           {"max_coverage_pct", "none"}, {"max_far_pct", "none"}}}};
  };
  ok("set_district_plan", district(1.0, 0.6));
  EXPECT_EQ(dimensionsStarting(view(draw::sitePlanView()), "面 "), 0);
  ok("set_district_plan", district(1.0, 1.0));
  const auto same = view(draw::sitePlanView());
  EXPECT_EQ(dimensionsStarting(same, "面 "), 0);
  // The nearest face: the road side (11,000 − 9,100 − half the wall) and the west 2,000 − half the wall.
  const auto note = std::find_if(same.calculationNotes.begin(), same.calculationNotes.end(), [](const auto& n) { return n.rfind("外壁後退ライン（", 0) == 0; });
  ASSERT_NE(note, same.calculationNotes.end());
  EXPECT_NE(note->find("最短 道路側 1,"), std::string::npos) << *note;
  EXPECT_NE(note->find("・隣地側 1,"), std::string::npos) << *note;
}

// 1. A corner site: the elevation that sees the second road across draws that road's slant, at the width its 令132条
// zone gives it; the one that sees the first road draws the study's slant as before.
TEST_F(Smallfix9, TheSecondRoadsSlantIsDrawnWhereItIsSeenAcross) {
  const auto made = m.createPolygon({gp_Pnt(-3000, -3500, 0), gp_Pnt(15000, -3500, 0), gp_Pnt(15000, 10500, 0), gp_Pnt(-3000, 10500, 0)},
                                    "敷地");
  ASSERT_TRUE(made);
  ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*made, "架空の地積測量図"}));
  ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {15000, -3500, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0},
                       {"source", "架空"}});
  ok("set_site_road", {{"start", {15000, -3500, 0}}, {"end", {15000, 10500, 0}}, {"kind", "法42条1項1号道路（東）"},
                       {"width_m", 4.5}, {"source", "架空"}, {"another", true}});
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {9100, 0}, {9100, 7280}, {0, 7280}, {0, 0}})}, {"type", "exterior_siding"},
                     {"height", 5700}, {"base", 500}});
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 6000 * 1.25}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}}});
  const auto study = savedHeightStudy(m.document());
  ASSERT_TRUE(study);
  const auto slant = roadSlantOf(*study);
  ASSERT_TRUE(slant);
  const auto elevation = [&](int side) {
    auto spec = draw::elevationView(m.document(), side);
    spec.heightDims = true;
    spec.roadSlant = slant;
    return view(spec);
  };
  // South: sees the east (second) road across.
  const auto south = elevation(0);
  EXPECT_TRUE(textStarting(south, "道路斜線（道路2")) << "south";
  EXPECT_TRUE(noteHas(south, "令132条の区域"));
  EXPECT_FALSE(textStarting(south, "道路斜線（勾配"));
  // East: sees the south (first) road across: the study's slant as before, no second road's.
  const auto east = elevation(1);
  EXPECT_TRUE(textStarting(east, "道路斜線（勾配"));
  EXPECT_FALSE(textStarting(east, "道路斜線（道路2"));
  // No road slant asked for (no study's slant on the view): none for the second road either.
  auto plain = draw::elevationView(m.document(), 0);
  plain.heightDims = true;
  EXPECT_FALSE(textStarting(view(plain), "道路斜線"));
}
