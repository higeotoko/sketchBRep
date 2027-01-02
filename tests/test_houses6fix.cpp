// Lane houses6fix (docs/lanes/houses6fix.md): what the review of lanes houses6a and houses6b found: the storey a low 小屋裏's roof is of,
// the snow's words, the 人通口 a raised 防湿コンクリート shuts, the 火打 through a sheet, an opening low in a wall by an earth floor.
// Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/SlopedCeiling.h"
#include "sbr/doc/UnderfloorReach.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910.0, kFl = 550, kFl2 = 3500, kBear = 4400;
struct Houses6Fix : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  static json asked(api::CommandApi& to, const std::string& command, const json& args) {
    return json::parse(to.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  static json ok(api::CommandApi& to, const std::string& command, json args = json::object()) {
    const json r = asked(to, command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json ok(const std::string& command, json args = json::object()) { return ok(api, command, args); }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  static std::string attr(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  static json rect(double x0, double y0, double x1, double y1) { return {{x0 * M, y0 * M}, {x1 * M, y0 * M}, {x1 * M, y1 * M}, {x0 * M, y1 * M}}; }
  static void walls(api::CommandApi& to, json points, double base, double height) {
    points.push_back(points[0]);
    ok(to, "create_wall", {{"points", points}, {"type", "exterior_siding"}, {"base", base}, {"height", height}});
  }
  struct Wall {
    std::string id;
    double x0, y0, z0, x1, y1, z1;
    bool upper() const { return z0 > kFl2 - 10; }
  };
  static std::vector<Wall> wallsOf(const Modeler& of) {
    std::vector<Wall> out;
    for (const Object& o : of.document().objects()) {
      if (attr(o, "kind") != "wall") continue;
      Bnd_Box b = of.document().worldBounds(o);
      b.SetGap(0);
      Wall w{o.id, 0, 0, 0, 0, 0, 0};
      b.Get(w.x0, w.y0, w.z0, w.x1, w.y1, w.z1);
      out.push_back(w);
    }
    return out;
  }
  static void levels(api::CommandApi& to) {
    ok(to, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", kFl}}, {{"name", "2FL"}, {"elevation", kFl2}}}}});
  }
  static std::string roof(api::CommandApi& to, const json& outline, double height, json more = json::object()) {
    json args = {{"outline", outline}, {"kind", "gable"}, {"ridge", "long"}, {"height", height}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    args.update(more);
    return ok(to, "create_roof", args).at("id");
  }
};
}  // namespace

// 1: a 小屋裏 2 階, its walls drawn lower or higher than the roof's bearing height: the roof is that storey's, whatever they are
// drawn to, and the storey below keeps its own height.
TEST_F(Houses6Fix, TheRoofOfALowUpperStoreyIsThatStoreys) {
  for (const double height : {900.0, 1500.0, 2400.0})
    for (const bool named : {true, false}) {  // with and without a 2FL in the levels
      SCOPED_TRACE(std::to_string(height) + (named ? "" : " no 2FL"));
      Modeler house;
      api::CommandApi to{house};
      if (named) levels(to);
      walls(to, rect(0, 0, 8, 4), kFl, kFl2 - kFl);
      walls(to, rect(0, 0, 8, 4), kFl2, height);
      const std::string id = roof(to, rect(0, 0, 8, 4), kBear);
      const auto under = house.wallsUnderRoof(id);
      EXPECT_EQ(under.size(), 4u);
      for (const Wall& w : wallsOf(house)) EXPECT_EQ(std::count(under.begin(), under.end(), w.id), w.upper() ? 1 : 0) << w.z0;
      ok(to, "fit_walls_to_roof", {{"roof", id}});
      for (const Wall& w : wallsOf(house)) {
        if (w.upper()) EXPECT_GT(w.z1, kBear - 1) << w.id;
        else EXPECT_NEAR(w.z1, kFl2, 1.0) << w.id;
      }
      EXPECT_EQ(house.wallsUnderRoof(id).size(), 4u);  // the same when asked again
    }
}

// 1: the same storey with a 下屋 beside it: each roof has its own storey's walls, in whichever order they are fitted.
TEST_F(Houses6Fix, ALeanToBesideALowUpperStoreyInAnyOrder) {
  for (const double bearing : {kBear, kFl2 + 2700})  // a 小屋裏, and a whole storey (lane houses6a's 9)
    for (const bool sides : {true, false})  // the 下屋's side against the upper wall given, or not
      for (const bool mainFirst : {true, false}) {
        SCOPED_TRACE(std::to_string(bearing) + (sides ? " sides" : "") + (mainFirst ? " main first" : " lean-to first"));
        Modeler house;
        api::CommandApi to{house};
        levels(to);
        walls(to, rect(0, 0, 12, 4), kFl, kFl2 - kFl);
        walls(to, rect(4, 0, 12, 4), kFl2, 2700);
        const json low = sides ? json{{"gable_sides", {1, 3}}, {"wall_sides", {1}}} : json{{"gable_sides", {1, 3}}};
        const std::string upper = roof(to, rect(4, 0, 12, 4), bearing), lean = roof(to, rect(0, 0, 4, 4), kFl2 + 200, low);
        for (const std::string& id : mainFirst ? std::vector<std::string>{upper, lean, upper} : std::vector<std::string>{lean, upper, lean}) {
          ok(to, "fit_walls_to_roof", {{"roof", id}});
          for (const Wall& w : wallsOf(house)) {
            const std::string fitted = attr(*house.document().find(w.id), "top_roof");
            if (w.upper()) EXPECT_NE(fitted, lean) << w.x0 << " " << w.y0;
            else EXPECT_NE(fitted, upper) << w.x0 << " " << w.y0;
          }
        }
        for (const Wall& w : wallsOf(house)) {
          const std::string fitted = attr(*house.document().find(w.id), "top_roof");
          if (w.upper()) EXPECT_EQ(fitted, upper) << w.x0 << " " << w.y0;
          else if (w.x1 < M) EXPECT_EQ(fitted, lean);  // the 下屋's gable end
        }
      }
}

// 1: 'wall_sides': "auto" and cut_roof_by_upper_storey tell the storey the same way.
TEST_F(Houses6Fix, ALowUpperStoreysOwnWallsAreNotHigherWalls) {
  const auto start = [](api::CommandApi& to) { levels(to); };
  const auto sidesOf = [](const json& made) { return made.at("wall_sides").get<std::vector<int>>(); };
  const auto create = [](const json& outline, const char* kind, double height) {
    return json{{"outline", outline}, {"kind", kind}, {"height", height}, {"pitch", 2}, {"eave", 600}, {"wall_sides", "auto"}};
  };
  const std::vector<int> none;
  for (const double height : {900.0, 1500.0, 2400.0}) {
    SCOPED_TRACE(height);
    Modeler house;
    api::CommandApi to{house};
    start(to);
    walls(to, rect(0, 0, 10, 6), kFl, kFl2 - kFl);
    walls(to, rect(0, 0, 8, 6), kFl2, height);
    const json upper = ok(to, "create_roof", create(rect(0, 0, 8, 6), "gable", kBear));
    EXPECT_EQ(sidesOf(upper), none);
    // the 下屋 beside it (its own bearing height low enough for the walls to stand well over it)
    if (height > 1000) EXPECT_EQ(sidesOf(ok(to, "create_roof", create(rect(8, 0, 10, 6), "shed", kFl2 + 200))), std::vector<int>{3});
    const json cut = asked(to, "cut_roof_by_upper_storey", {{"id", upper.at("id")}});
    EXPECT_FALSE(cut.at("ok").get<bool>());
    EXPECT_TRUE(has(cut.dump(), "No walls standing higher")) << cut.dump();
    ok(to, "fit_walls_to_roof", {{"roof", upper.at("id")}});  // the gables up to the ridge: still its own
    EXPECT_EQ(sidesOf(ok(to, "change_roof", {{"id", upper.at("id")}, {"wall_sides", "auto"}})), none);
  }
  // A 下屋 a little over the upper floor in the bend of an upper storey, and one drawn on under that storey: its walls stand higher.
  const json bend = {{0, 0}, {3 * M, 0}, {3 * M, 4 * M}, {7 * M, 4 * M}, {7 * M, 0}, {10 * M, 0}, {10 * M, 8 * M}, {0, 8 * M}};
  Modeler house;
  api::CommandApi to{house};
  start(to);
  walls(to, rect(0, 0, 10, 8), kFl, kFl2 - kFl);
  walls(to, bend, kFl2, 2700);
  json low = create(rect(3, 0, 7, 4), "shed", kFl2 + 200);
  low["fall"] = {0, -1};
  EXPECT_EQ(sidesOf(ok(to, "create_roof", low)), (std::vector<int>{1, 2, 3}));
  json whole = create(rect(0, 0, 10, 8), "hip", kFl2 + 200);
  whole.erase("wall_sides");
  const std::string id = ok(to, "create_roof", whole).at("id");
  EXPECT_TRUE(house.wallsUnderRoof(id).empty() || !Modeler::roofOwnFloor(house.document(), *Modeler::roofSpecIn(house.document(), id), id));
  const json left = ok(to, "cut_roof_by_upper_storey", {{"id", id}}).at("roofs");
  ASSERT_EQ(left.size(), 1u);
  EXPECT_NEAR(left[0].at("plan_area").get<double>(), (4 * M + 600) * 4 * M / 1e6, 0.1);  // with its eave
  // A 小屋裏 beside a whole upper storey: the wall between them stands higher.
  Modeler wing;
  api::CommandApi by{wing};
  start(by);
  walls(by, rect(6, 0, 12, 6), kFl2, 2700);
  ok(by, "create_wall", {{"points", {{6 * M, 0}, {0, 0}, {0, 6 * M}, {6 * M, 6 * M}}}, {"type", "exterior_siding"}, {"base", kFl2}, {"height", 900}});
  json attic = create(rect(0, 0, 6, 6), "shed", kBear);
  attic["fall"] = {-1, 0};
  EXPECT_EQ(sidesOf(ok(by, "create_roof", attic)), std::vector<int>{1});
}

// 1 (lane houses6b's D-8): the wall between a house and its lower lean-to is the main roof's, whichever is fitted first.
TEST_F(Houses6Fix, TheWallBetweenAHouseAndItsLeanToIsTheMainRoofs) {
  for (const bool mainFirst : {true, false}) {
    Modeler house;
    api::CommandApi to{house};
    levels(to);
    ok(to, "create_wall", {{"points", {{0, 6 * M}, {10 * M, 6 * M}}}, {"type", "interior_board"}, {"base", kFl}, {"height", 3000}});
    const std::string upper = roof(to, rect(0, 0, 10, 6), kFl + 3000, {{"kind", "hip"}});
    const std::string lean = roof(to, rect(0, 6, 10, 8), kFl + 2200, {{"kind", "shed"}, {"fall", {0, 1}}, {"wall_sides", {0}}, {"pitch", 1.5}});
    for (const std::string& id : mainFirst ? std::vector<std::string>{upper, lean} : std::vector<std::string>{lean, upper})
      if (!house.wallsUnderRoof(id).empty()) ok(to, "fit_walls_to_roof", {{"roof", id}});
    ASSERT_EQ(wallsOf(house).size(), 1u);
    EXPECT_EQ(attr(*house.document().find(wallsOf(house)[0].id), "top_roof"), upper) << mainFirst;
    EXPECT_LT(wallsOf(house)[0].z1, kFl + 3100) << mainFirst;
  }
}

// 2: the 勾配天井 of the storey below is not that roof; the 小屋裏's own room has it.
TEST_F(Houses6Fix, TheSlopedCeilingOfTheStoreyBelowIsNotTheUpperRoof) {
  for (const double height : {900.0, 1500.0, 2400.0}) {
    Modeler house;
    api::CommandApi to{house};
    levels(to);
    walls(to, rect(0, 0, 8, 4), kFl, kFl2 - kFl);
    walls(to, rect(0, 0, 8, 4), kFl2, height);
    const std::string low = ok(to, "create_room", {{"at", {2 * M, 2 * M}}, {"base", kFl}, {"name", "LOW"}}).at("id");
    std::string attic;  // (a room is read a metre over its floor: none between walls 900 high)
    if (height > 1000) attic = ok(to, "create_room", {{"at", {2 * M, 2 * M}}, {"base", kFl2}, {"name", "ATTIC"}}).at("id");
    roof(to, rect(0, 0, 8, 4), kBear);
    const auto ceiling = [&](const std::string& id) -> std::optional<SlopedCeiling> {
      ok(to, "set_room_finish", {{"id", id}, {"ceiling_shape", "sloped"}, {"ceiling_height", 0}});
      for (const RoomInfo& r : house.rooms())
        if (r.id == id) return slopedCeiling(house.document(), r, roomFinishOf(*house.document().find(id)));
      return std::nullopt;
    };
    EXPECT_FALSE(ceiling(low)) << height;
    if (attic.empty()) continue;
    const auto own = ceiling(attic);
    ASSERT_TRUE(own) << height;
    EXPECT_GT(own->lowest, kBear - kFl2 - 1);
    EXPECT_LT(own->highest, kBear - kFl2 + 2 * M * 0.4 + 200);
  }
}

// 3: the snow is in the wall quantity when a person chose so and the weight comes from the model: not said to be out of it.
TEST_F(Houses6Fix, TheSnowsWordsSayWhereItIsCounted) {
  ok("set_member_check", {{"snow", {{"region", "heavy"}, {"depth_cm", 200}, {"unit_n_m2_cm", 30}, {"source", "架空"}}}});
  const auto words = [&] {
    for (const PermitCheck& c : siteOrdinanceChecks(m.document()))
      if (c.item == kSnowItem) return c.details;
    return std::string();
  };
  const auto wall = [&](bool option, json first, json second) {
    json f1 = {{"id", "1"}, {"name", "1階"}, {"wind_x_m2", 5}, {"wind_y_m2", 5}}, f2 = {{"id", "2"}, {"name", "2階"}, {"wind_x_m2", 5}, {"wind_y_m2", 5}};
    f1.update(first), f2.update(second);
    json in = {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮の値"}, {"floors", {f1, f2}}};
    if (option) in["lw_options"] = {{"snow", true}};
    ok("set_wall_calculation", {{"inputs", in}});
    return words();
  };
  const json snow = {{"snow_kn", 40}, {"snow_source", "架空"}}, heavy = {{"snow_kn", 40}, {"snow_source", "架空"}, {"weight_kn", 80}, {"area_m2", 40}};
  const std::string out = "壁量計算・横架材の検討（固定＋積載）・基礎の検討には入っていません";
  EXPECT_TRUE(has(words(), out)) << words();
  EXPECT_TRUE(has(wall(false, snow, snow), out)) << words();  // given, not chosen
  EXPECT_TRUE(has(wall(true, heavy, heavy), out)) << words();  // the weights are a person's
  EXPECT_TRUE(has(wall(true, json::object(), json::object()), out)) << words();
  const std::string all = wall(true, snow, snow);
  EXPECT_FALSE(has(all, "壁量計算・")) << all;
  EXPECT_TRUE(has(all, "地震力の重さに積雪荷重を足す選び方")) << all;
  EXPECT_TRUE(has(all, "横架材の検討（固定＋積載）・基礎の検討には入っていません")) << all;
  EXPECT_FALSE(has(all, " だけ。")) << all;
  const std::string some = wall(true, heavy, snow);
  EXPECT_TRUE(has(some, "2階 だけ。1階 は")) << some;
}

// 4: a 防湿コンクリート laid up into the 人通口 leaves too little of them: no way under the floor.
TEST_F(Houses6Fix, APassageTheRaisedSlabFillsIsShut) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 561}}}}});
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {0, 2}}, {"to", {8, 2}}}})}}},
                                          {"preview", false}, {"expected_revision", m.history().revision()}});
  std::string foundation;
  const auto generate = [&](json change) {
    json args = {{"inputs", change}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!foundation.empty()) args["replace"] = foundation;
    const json r = ok("generate_foundation", args);
    foundation = r.at("foundation");
    return r;
  };
  const auto said = [&] {
    std::string all;
    for (const SiteFit& f : siteFits(m.document()))
      if (has(f.kind, "underfloor")) all += f.todo + "\n";
    return all;
  };
  // the stems' top at 400, the 人通口 330 down from it: their lower edge at 70
  generate({{"type", "strip"}, {"frame", made.at("frame")}, {"top_z", 400}, {"stem_height", 1000}, {"damp_proof_thickness", 60}, {"damp_proof_top_z", 50}});
  EXPECT_EQ(underfloorReach(m.document()).overFill, 0);
  ASSERT_EQ(underfloorReach(m.document()).parts.size(), 1u);
  const json high = generate({{"damp_proof_top_z", 150}});
  EXPECT_TRUE(has(high.at("warnings").dump(), "床下の通り道に数えません")) << high.at("warnings").dump();
  const auto shut = underfloorReach(m.document());
  EXPECT_GT(shut.overFill, 0);
  EXPECT_EQ(shut.parts.size(), 2u);
  EXPECT_FALSE(shut.remakingJoins);
  EXPECT_TRUE(has(said(), "damp_proof_top_z")) << said();
  EXPECT_FALSE(has(said(), "全部の床下をつなぎます")) << said();
  // one high enough to have 330 left over the slab is open, though partly filled
  const json tall = generate({{"damp_proof_top_z", 60}, {"passages", json::array({{{"at", {2.5 * M, 2 * M}}, {"width", 600}, {"height", 380}}})}, {"passages_auto", false}});
  EXPECT_TRUE(has(tall.at("warnings").dump(), "ふさがります")) << tall.at("warnings").dump();
  EXPECT_FALSE(has(tall.at("warnings").dump(), "床下の通り道に数えません")) << tall.at("warnings").dump();
  EXPECT_EQ(underfloorReach(m.document()).parts.size(), 1u);
}

// 5: a 火打 at the corner goes through the sheet inside the wall: told on the sheet, as the other members through it are. It is a
// notch in the sheet's top edge: the nails go on under it where the 桁 has wood left there, else there is a gap as wide as it is.
TEST_F(Houses6Fix, AFireBraceThroughASheetIsToldOnTheSheet) {
  struct Case { const char *beam, *side; int least, most; };  // the gap told (mm); 0: no notch
  for (const Case& c : {Case{"TIMBER-105x150", "inside", 30, 30}, Case{"TIMBER-105x105", "inside", 151, 400}, Case{"TIMBER-105x240", "inside", 0, 0},
                        Case{"TIMBER-105x150", "outside", 0, 0}}) {
    SCOPED_TRACE(std::string(c.beam) + " " + c.side);
    Modeler house;
    api::CommandApi to{house};
    ok(to, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", kFl}}}}});
    walls(to, rect(0, 0, 8, 6), kFl, 2800);
    ok(to, "generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"sections", {{"eave_beam", c.beam}}}}}, {"preview", false},
                              {"expected_revision", house.history().revision()}});
    ok(to, "set_wall_calculation", {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮の値"},
        {"floors", {{{"id", "1"}, {"name", "1"}, {"area_m2", 39.7}, {"wind_x_m2", 20}, {"wind_y_m2", 20}, {"walls_complete", true},
                     {"plan", {{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}}}}}}}});
    const json wall = {{"kind", "plywood_n50_150"}, {"storey", 1}, {"from", {0, 0}}, {"to", {M, 0}}, {"verified", true}, {"panel", {{"side", c.side}}}};
    ok(to, "add_bearing_walls", {{"walls", json::array({wall})}, {"preview", false}, {"expected_revision", house.history().revision()}});
    int sheets = 0;
    std::string told;
    for (const Object& o : house.document().objects())
      if (attr(o, "kind") == "wall_panel") ++sheets, told += attr(o, "panel_notch");
    EXPECT_EQ(sheets, 1);
    EXPECT_GE(std::atoi(told.c_str()), c.least) << told;
    EXPECT_LE(std::atoi(told.c_str()), c.most) << told;
    EXPECT_FALSE(has(told, "hole"));
    const json rows = ok(to, "check_wall_quantity").at("walls");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].contains("panel_notches"), c.most == 30) << rows[0].dump();
    EXPECT_EQ(has(rows[0].dump(), "守れません"), c.least > 150) << rows[0].dump();
    EXPECT_EQ(has(rows[0].dump(), "隣の柱間へ耐力壁を移すか"), c.least > 150) << rows[0].dump();  // what to do about it
  }
}

// 5: an earth floor takes down the doors and the openings that start at the floor; a hole lower or higher in the wall stays.
TEST_F(Houses6Fix, OnlyAnOpeningFromTheFloorGoesDownToTheEarthFloor) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 560}}}}});
  walls(api, rect(0, 0, 8, 6), 300, 3060);  // from under the floor
  std::string south;
  for (const Wall& w : wallsOf(m))
    if (w.y1 < M && w.x1 - w.x0 > 4 * M) south = w.id;
  ASSERT_FALSE(south.empty());
  const auto put = [&](double x, double bottom, double width, double height) {
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {x * M, 0, bottom + height / 2}}, {"width", width}, {"height", height}, {"sill", bottom - 300}});
  };
  put(2, 560, 1600, 2000);  // a garage's
  put(5, 380, 400, 150);    // a vent under the floor
  put(6.5, 1460, 700, 900);  // a window's, no fitting yet
  const std::string room = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", 560}, {"name", "車庫"}}).at("id");
  const auto bottoms = [&] {
    std::multiset<long> out;
    const auto list = m.openings(south);
    for (const auto& o : list.value()) out.insert(std::lround(o.bottom));
    return out;
  };
  ASSERT_EQ(bottoms(), (std::multiset<long>{380, 560, 1460}));
  EXPECT_EQ(ok("make_earth_floor", {{"room", room}, {"floor_offset", -100}}).at("doors_lowered"), 1);
  EXPECT_EQ(bottoms(), (std::multiset<long>{380, 460, 1460}));
  EXPECT_EQ(ok("make_earth_floor", {{"room", room}, {"floor_offset", -200}}).at("doors_lowered"), 1);  // goes on with it
  EXPECT_EQ(bottoms(), (std::multiset<long>{360, 380, 1460}));
  ok("remove_earth_floor", {{"room", room}});
  EXPECT_EQ(bottoms(), (std::multiset<long>{380, 560, 1460}));
}
