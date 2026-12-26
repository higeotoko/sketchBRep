// A4-4 (docs/lanes/basement.md): 法52条3項's limit (1/3 of the 住宅・老人ホーム等 parts) from the main use and the
// rooms' uses, and basements on a slope judged against the parts of the ground (A4-1), with the designer's word
// per storey (set_level_basement) and the numbers on the area table and stage 3.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Basement.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using nlohmann::json;

namespace {

struct Api {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json::object());
  }
  json areas() { return ok("area_table", json::object()); }
};

// docs/166's building: a basement 8000 x 6000 from -2500 (ceiling up to 1FL at 500) and a ground floor 6000 x 6000.
struct Dwelling : Api {
  std::string below, above;
  void setUp() {
    ASSERT_TRUE(m.setLevels({{"", "B1FL", -2500}, {"", "GL", 0}, {"", "1FL", 500}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000}, {"base", -2500}});
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000}, {"base", 500}});
    below = ok("create_room", {{"at", {4000, 3000}}, {"base", -2500}, {"name", "地下室"}})["id"];
    above = ok("create_room", {{"at", {3000, 3000}}, {"base", 500}, {"name", "居間"}})["id"];
  }
  void use(const std::string& mainUse) { ok("set_project_outline", {{"items", {{"main_use", mainUse}}}}); }
};

bool hasNote(const json& areas, const std::string& words) { return areas["legal_notes"].dump().find(words) != std::string::npos; }

}  // namespace

// The limit is 1/3 of the 住宅等 parts: the whole for a house, less the rooms of another use; nothing without a use.
TEST(Basement, DwellingLimitFromTheUses) {
  Dwelling d;
  d.setUp();
  d.ok("set_room_finish", {{"id", d.below}, {"ratio_part", "basement_dwelling"}});
  // No main use: the limit is not evaluated, nor the ratio's total (never the smaller area by a guess).
  json a = d.areas();
  EXPECT_EQ(a["ratio_floor_area"], "not_evaluated") << a.dump();
  EXPECT_EQ(a["dwelling_share"]["state"], "未評価");
  EXPECT_TRUE(hasNote(a, "地階の住宅等の限度は未評価：主要用途が未入力"));
  // A house: all 84 are 住宅等, 28 the limit.
  d.use("一戸建ての住宅");
  a = d.areas();
  EXPECT_EQ(a["dwelling_share"]["state"], "算出");
  EXPECT_NEAR(a["dwelling_share"]["area"].get<double>(), 84.0, 1e-6);
  EXPECT_NEAR(a["ratio_parts"][0]["limit"].get<double>(), 28.0, 1e-6);
  EXPECT_NEAR(a["ratio_floor_area"].get<double>(), 84.0 - 28.0, 1e-6);
  EXPECT_TRUE(hasNote(a, "住宅等の部分の床面積 84.00 ㎡ の 1/3 = 28.00 ㎡")) << a["legal_notes"].dump();
  // The ground floor's room an office: 住宅等 84 - 36 (its room, 壁芯) = 48, the limit 16.
  d.ok("set_room_finish", {{"id", d.above}, {"use_code", "08470"}, {"use_name", "事務所"}});
  a = d.areas();
  EXPECT_NEAR(a["dwelling_share"]["area"].get<double>(), 48.0, 1e-6) << a["dwelling_share"].dump();
  EXPECT_NEAR(a["ratio_parts"][0]["limit"].get<double>(), 16.0, 1e-6);
  EXPECT_NEAR(a["ratio_floor_area"].get<double>(), 84.0 - 16.0, 1e-6);
  // 老人ホーム is named in the text.
  d.ok("set_room_finish", {{"id", d.above}, {"use_code", ""}, {"use_name", ""}});
  d.use("老人ホーム");
  EXPECT_NEAR(d.areas()["ratio_parts"][0]["limit"].get<double>(), 28.0, 1e-6);
  // An office building with the basement room a dwelling: 住宅等 = that room only (48), limit 16.
  d.use("事務所");
  d.ok("set_room_finish", {{"id", d.below}, {"use_code", "08010"}, {"use_name", "一戸建ての住宅"}});
  a = d.areas();
  EXPECT_NEAR(a["dwelling_share"]["area"].get<double>(), 48.0, 1e-6);
  EXPECT_NEAR(a["ratio_floor_area"].get<double>(), 84.0 - 16.0, 1e-6);
  // A use the words 「その他これらに類するもの」 may take in: asked about, taken as not (not left out).
  d.ok("set_room_finish", {{"id", d.below}, {"use_code", ""}, {"use_name", ""}});
  d.use("寄宿舎");
  a = d.areas();
  EXPECT_NEAR(a["ratio_floor_area"].get<double>(), 84.0, 1e-6);
  EXPECT_FALSE(a["dwelling_share"]["similar"].empty());
  EXPECT_TRUE(hasNote(a, "用途が住宅・老人ホーム等でないので引いていない")) << a["legal_notes"].dump();
  EXPECT_TRUE(hasNote(a, "その他これらに類するもの"));
}

TEST(Basement, UseKinds) {
  EXPECT_EQ(doc::dwellingUseKind("一戸建ての住宅"), "住宅");
  EXPECT_EQ(doc::dwellingUseKind("長屋"), "住宅");
  EXPECT_EQ(doc::dwellingUseKind("共同住宅"), "住宅");
  EXPECT_EQ(doc::dwellingUseKind("有料老人ホーム"), "老人ホーム等");
  EXPECT_EQ(doc::dwellingUseKind("福祉ホーム"), "老人ホーム等");
  EXPECT_EQ(doc::dwellingUseKind("寄宿舎"), "類する");
  EXPECT_EQ(doc::dwellingUseKind("事務所"), "以外");
  EXPECT_EQ(doc::dwellingUseKind(""), "");
}

// The numbers per storey; the dwelling's room in such a basement not marked: stage 3 asks, with the room.
TEST(Basement, NumbersOnTheAreaTableAndStage3) {
  Dwelling d;
  d.setUp();
  d.use("一戸建ての住宅");
  json a = d.areas();
  const json& b1 = a["levels"][0]["basement_check"];
  EXPECT_EQ(b1["state"], "地階");
  EXPECT_NEAR(b1["used"]["depth"].get<double>(), 2500, 1e-6);
  EXPECT_NEAR(b1["used"]["ceiling_above_ground"].get<double>(), 500, 1e-6);
  EXPECT_TRUE(b1["ceiling_1m_or_less"].get<bool>());
  EXPECT_TRUE(b1["out_of_building_area"].get<bool>());
  EXPECT_TRUE(hasNote(a, "地階の判定　B1FL：天井高 3000、地盤面（GL Z 0）から床まで 2500（天井高の 1/3 = 1000 以上 → 地階）"))
      << a["legal_notes"].dump();
  EXPECT_TRUE(hasNote(a, "天井は地盤面から +500（1 m 以下 → 法52条3項の対象）"));
  // The ground floor above the ground: no line.
  EXPECT_FALSE(hasNote(a, "地階の判定　1FL"));
  auto row = [&] {
    for (const auto& c : doc::permitPlanChecks(d.m.document()))
      if (c.item == doc::kBasementCheckItem) return c;
    return doc::PermitCheck{};
  };
  doc::PermitCheck c = row();
  EXPECT_EQ(c.state, "要確認") << c.details;
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], d.below);
  EXPECT_NE(c.details.find("「地階の住宅等」が付いていない"), std::string::npos) << c.details;
  EXPECT_EQ(doc::unmarkedBasementDwellings(d.m.document()).size(), 1u);
  // Marked: the row is a reference with the limit.
  d.ok("set_room_finish", {{"id", d.below}, {"ratio_part", "basement_dwelling"}});
  c = row();
  EXPECT_EQ(c.state, "参考値") << c.details;
  EXPECT_NE(c.details.find("限度（1/3） 28.00 ㎡"), std::string::npos) << c.details;
  // No basement storey, no mark: no row.
  d.ok("set_room_finish", {{"id", d.below}, {"ratio_part", ""}});
  ASSERT_TRUE(d.m.setLevels({{"", "B1FL", -2500}, {"", "GL", -3000}, {"", "1FL", 500}}));
  c = row();
  EXPECT_TRUE(c.item.empty()) << c.details;
}

namespace {

// A4-1's slope: the contact perimeter 10 m x 6 m rises 5 m to the north, parted at Y 4000 into 南 (+468.75) and 北
// (+4531.25), the datum at Z 0. A storey B1FL at Z 0 up to 1FL at Z 3000 (ceiling 3000) over the whole perimeter.
struct Slope : Api {
  void setUp(bool withZones = true) {
    const auto site = m.createRectangle(geom::SketchPlane::ground(), 14000, 10000);
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "Survey"}));
    const auto c = m.createPolyline({gp_Pnt(1000, 1000, 0), gp_Pnt(11000, 1000, 0), gp_Pnt(11000, 7000, 0), gp_Pnt(1000, 7000, 0),
                                     gp_Pnt(1000, 1000, 0)});
    ASSERT_TRUE(c);
    json args = {{"outline", *c},
                 {"datum", "BM"},
                 {"source", "Synthetic survey"},
                 {"datum_z", 0},
                 {"samples", {{1000, 1000, 0}, {11000, 1000, 0}, {11000, 7000, 5000}, {1000, 7000, 5000}}}};
    if (withZones)
      args["zones"] = json::array({{{"name", "南"}, {"spans", json::array({json::array({"P4+3000", "P2+3000"})})}},
                                   {{"name", "北"}, {"spans", json::array({json::array({"P2+3000", "P4+3000"})})}}});
    ok("set_site_ground", args);
    ASSERT_TRUE(m.setLevels({{"", "B1FL", 0}, {"", "1FL", 3000}}));
    ok("create_wall", {{"points", {{1000, 1000}, {11000, 1000}, {11000, 7000}, {1000, 7000}, {1000, 1000}}}, {"thickness", 150}, {"height", 3000}, {"base", 0}});
    ok("create_wall", {{"points", {{1000, 1000}, {11000, 1000}, {11000, 7000}, {1000, 7000}, {1000, 1000}}}, {"thickness", 150}, {"height", 3000}, {"base", 3000}});
  }
  json b1() { return areas()["levels"][0]["basement_check"]; }
};

}  // namespace

TEST(Basement, ASlopeJudgedAgainstThePartsOfTheGround) {
  Slope s;
  s.setUp();
  json a = s.areas();
  ASSERT_TRUE(a["basement_grounds"]["zoned"].get<bool>()) << a["basement_grounds"].dump();
  ASSERT_EQ(a["basement_grounds"]["grounds"].size(), 2u);
  // Against 南 the floor is 469 under (less than 1000): not; against 北 4531 under: a basement. They differ: the
  // lowest (南) is taken, and the designer is asked to choose.
  json b = a["levels"][0]["basement_check"];
  EXPECT_EQ(b["state"], "要確認") << b.dump();
  EXPECT_FALSE(b["basement"].get<bool>());
  EXPECT_EQ(b["used"]["ground"], "南");
  ASSERT_EQ(b["against"].size(), 2u);
  EXPECT_TRUE(hasNote(a, "区分ごと：南 床まで 469 地階でない・北 床まで 4531 地階")) << a["legal_notes"].dump();
  const double whole = a["building_area"].get<double>();
  // Judged against 北: a basement, its ceiling 1531 under the ground, its top too: out of the building area.
  const json set = s.ok("set_level_basement", {{"level", "B1FL"}, {"ground_zone", "北"}});
  EXPECT_EQ(set["levels"][0]["ground_zone"], "北");
  b = s.b1();
  EXPECT_EQ(b["state"], "地階");
  EXPECT_TRUE(b["ceiling_1m_or_less"].get<bool>());
  EXPECT_TRUE(b["out_of_building_area"].get<bool>());
  EXPECT_NEAR(b["used"]["ceiling_above_ground"].get<double>(), 3000 - 4531.25, 1e-6);
  EXPECT_NEAR(s.areas()["building_area"].get<double>(), whole, 1e-6);  // the ground floor covers the same plan
  // 南: not a basement.
  s.ok("set_level_basement", {{"level", "B1FL"}, {"ground_zone", "南"}});
  EXPECT_EQ(s.b1()["state"], "地階でない");
  // Said to be one against 南: asked about, not taken as one.
  s.ok("set_level_basement", {{"level", "B1FL"}, {"basement", "yes"}});
  b = s.b1();
  EXPECT_EQ(b["state"], "要確認");
  EXPECT_FALSE(b["basement"].get<bool>());
  EXPECT_NE(b["reasons"].dump().find("数字では地階でない"), std::string::npos);
  // Said not to be one against 北: not one (the larger side), said why.
  s.ok("set_level_basement", {{"level", "B1FL"}, {"basement", "no"}, {"ground_zone", "北"}});
  b = s.b1();
  EXPECT_EQ(b["state"], "地階でない");
  EXPECT_NE(b["reasons"].dump().find("設計者の指定で地階としない"), std::string::npos);
  // A part that is not there, or a word that is not one: refused, nothing changed.
  EXPECT_FALSE(s.run("set_level_basement", {{"level", "B1FL"}, {"ground_zone", "東"}}).value("ok", true));
  EXPECT_FALSE(s.run("set_level_basement", {{"level", "B1FL"}, {"basement", "maybe"}}).value("ok", true));
  EXPECT_EQ(s.m.levels().front().basement, "no");
  // set_levels keeps the words of a kept level; the edit is one undo step; saved and read back.
  json levels = json::array();
  for (const auto& l : s.m.levels()) levels.push_back({{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});
  s.ok("set_levels", {{"levels", levels}});
  EXPECT_EQ(s.m.levels().front().groundZone, "北");
  doc::Document reopened;
  ASSERT_TRUE(doc::deserializeDocument(doc::serializeDocument(s.m.document()), reopened));
  EXPECT_EQ(reopened.settings().levels.front().basement, "no");
  EXPECT_EQ(reopened.settings().levels.front().groundZone, "北");
  s.ok("undo", json::object());
  EXPECT_EQ(s.m.levels().front().basement, "yes");
  EXPECT_EQ(s.m.levels().front().groundZone, "南");
}

// The parts given but the datum's Z missing: the parts cannot be compared with the levels; said, and GL used.
TEST(Basement, PartsWithoutTheDatumHeightFallBackToGL) {
  Slope s;
  s.setUp();
  ASSERT_TRUE(s.m.setLevels({{"", "B1FL", 0}, {"", "GL", 2000}, {"", "1FL", 3000}}));
  auto ground = *s.m.document().settings().siteBoundary->ground;
  ground.datumZ.reset();
  ASSERT_TRUE(s.m.setSiteGround(ground, std::string(), true));
  const json a = s.areas();
  EXPECT_FALSE(a["basement_grounds"]["zoned"].get<bool>());
  EXPECT_NE(a["basement_grounds"]["problem"].get<std::string>().find("基準点のモデル高さ Z が未入力"), std::string::npos);
  EXPECT_EQ(a["levels"][0]["basement_check"]["used"]["ground"], "GL");
  EXPECT_TRUE(a["levels"][0]["basement_check"]["basement"].get<bool>());  // 2000 >= 3000 / 3
}
