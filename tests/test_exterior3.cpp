// Lane exterior3 (docs/lanes/exterior3.md): the ますの表 with its heights worked out, the site's devices, the paved surfaces' section,
// what is there only when planned, the ground's falls; and that the application's sheets are the same with all of it.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ExteriorDevices.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFit.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Exterior3 : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, std::move(args));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  void refused(const std::string& command, json args, const std::string& part) {
    const std::string r = call(command, std::move(args)).dump();
    EXPECT_TRUE(has(r, "\"ok\":false") && has(r, part)) << r;
  }
  // A 16 m x 15 m site with a one-storey house on it, its 塀 and grid.
  void house() {
    ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
    ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
    const auto site = m.createPolygon({gp_Pnt(-3000, -6000, -500), gp_Pnt(13000, -6000, -500), gp_Pnt(13000, 9000, -500), gp_Pnt(-3000, 9000, -500)}, "敷地");
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "架空の地積測量図"}));
  }
  // The 門柱 the devices go on, with everything else this lane has.
  static json works() {
    return {{"works",
             {{{"kind", "gate_post"}, {"points", {{3300, -5800}, {4500, -5800}}}, {"thickness_mm", 150}, {"height_mm", 1500}},
              {{"kind", "parking"}, {"points", {{8000, -5900}, {12900, -5900}, {12900, -500}, {8000, -500}}}, {"finish", "土間コンクリート"}, {"thickness_mm", 150},
               {"bed", "捨てコンクリート"}, {"base", "再生砕石"}, {"base_mm", 120}, {"curb", "コンクリート"}, {"curb_width_mm", 120}, {"curb_height_mm", 240},
               {"joint", "伸縮目地"}, {"joint_width_mm", 10}, {"joint_spacing_mm", 3000}, {"slope", "2%"}},
              {{"kind", "paving"}, {"points", {{-2800, 5600}, {-300, 5600}, {-300, 8000}, {-2800, 8000}}}},
              {{"kind", "carport"}, {"points", {{8000, -5800}, {12800, -5800}, {12800, -600}, {8000, -600}}}, {"height_mm", 2400}, {"cars", 2}},
              {{"kind", "apron"}, {"points", {{0, 5460}, {0, 0}}}, {"width_mm", 600}}}},
            {"heights", {{{"at", {-2500, 0}}, {"height_mm", -450}}, {{"at", {-700, 0}}, {"height_mm", -500}}, {{"at", {-2500, 7000}}, {"height_mm", -450}}}}};
  }
  static std::string cells(const draw::Table& t) {
    std::string out;
    for (const auto& r : t.rows) {
      for (const auto& c : r) out += c + "|";
      out += "\n";
    }
    return out;
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::string words(const draw::Sheet& sheet) {
    std::string out;
    for (const auto& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  }
  static std::string words(const doc::DrawingSet& s, const std::string& only = {}) {
    std::string out;
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (only.empty() || s.names[k].find(only) == 0) out += "== " + s.names[k] + "\n" + words(s.sheets[k]);
    return out;
  }
  std::vector<std::string> fits() {
    std::vector<std::string> out;
    for (const auto& f : doc::siteFits(m.document())) out.push_back(f.kind);
    return out;
  }
};
json basins(double topAt3, bool lower) {
  json third = {{"kind", "public_basin"}, {"at", {12000, -5000}}};
  if (lower) third["invert_mm"] = topAt3;
  return {{"points", {{{"kind", "sewage_basin"}, {"at", {2000, -1000}}, {"size", "φ150"}, {"depth_mm", 450}, {"top_mm", -500}, {"invert_mm", -800}},
                      {{"kind", "sewage_basin"}, {"at", {7000, -1000}}},
                      third}},
          {"routes", {{{"kind", "sewage"}, {"points", {{2000, -1000}, {7000, -1000}, {12000, -1000}, {12000, -5000}}}, {"pipe", "VUφ100"}, {"slope", "1/100"}}}},
          {"no_retaining_wall", true}, {"source", "架空の台帳"}};
}
}  // namespace

// One 管底 given: the others by the slope and the length; none without a slope.
TEST_F(Exterior3, TheInvertsComeFromTheSlopeWhereTheyCan) {
  house();
  ok("set_site_drainage", basins(0, false));
  auto t = doc::exteriorDrainageTables(m.document());
  ASSERT_GE(t.size(), 1u);
  std::string c = cells(t[0]);
  EXPECT_TRUE(has(c, "|φ150|450|-0.500|-0.800|未入力|")) << c;
  EXPECT_TRUE(has(c, "-0.850（計算）")) << c;  // 5 m at 1/100
  EXPECT_TRUE(has(c, "-0.940（計算）")) << c;  // 9 m more
  EXPECT_TRUE(has(c, "から")) << c;            // where it is: from the grid or the boundary
  json none = basins(0, false);
  none["routes"][0].erase("slope");
  ok("set_site_drainage", none);
  c = cells(doc::exteriorDrainageTables(m.document())[0]);
  EXPECT_FALSE(has(c, "計算")) << c;
  const auto kinds = fits();
  EXPECT_EQ(std::count(kinds.begin(), kinds.end(), "drain_uphill"), 0);
}

// The lower end given higher than the upper one is told, on the table and where the set is checked.
TEST_F(Exterior3, APipeThatGoesUpIsTold) {
  house();
  ok("set_site_drainage", basins(-700, true));
  const auto t = doc::exteriorDrainageTables(m.document());
  ASSERT_EQ(t.size(), 2u);
  EXPECT_TRUE(has(cells(t[1]), "要確認：下流の管底が低くない")) << cells(t[1]);
  const auto kinds = fits();
  EXPECT_GE(std::count(kinds.begin(), kinds.end(), "drain_uphill"), 1);
  EXPECT_TRUE(has(ok("check_drawing_set", {{"limit", 1}}).at("model").dump(), "drain_uphill"));
  // The bottom of a ます over its own pipe.
  json deep = basins(-1000, true);
  deep["points"][0]["depth_mm"] = 200;
  ok("set_site_drainage", deep);
  const auto again = fits();
  EXPECT_EQ(std::count(again.begin(), again.end(), "basin_depth"), 1);
  EXPECT_FALSE(call("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {0, 0}}, {"top_mm", "high"}}}}, {"no_retaining_wall", true}, {"source", "x"}}).value("ok", true));
}

TEST_F(Exterior3, TheDevicesStandOnThePostOrTheGround) {
  house();
  ok("set_exterior_works", works());
  const auto intercom = ok("place_device", {{"kind", "intercom_door"}, {"position", {3900, -5950, 0}}});
  const auto plate = ok("place_device", {{"kind", "nameplate"}, {"position", {4200, -5950, 0}}, {"product", "ステンレス"}});
  EXPECT_TRUE(has(plate.dump(), "門柱")) << plate;
  EXPECT_DOUBLE_EQ(plate["height"].get<double>(), 1350);
  const auto tap = ok("place_device", {{"kind", "ground_tap"}, {"position", {-1500, 2000, 0}}});
  EXPECT_TRUE(has(tap.dump(), "地面"));
  const auto lamp = ok("place_device", {{"kind", "gate_light"}, {"position", {3500, -5950, 0}}, {"circuit", "3"}});
  ok("place_device", {{"kind", "site_outlet"}, {"position", {11000, 6000, 0}}});
  refused("place_device", {{"kind", "ground_tap"}, {"position", {3000, 2700, 0}}}, "室の外");
  refused("place_device", {{"kind", "gate_light"}, {"position", {3000, 2700, 0}}}, "室の外");
  refused("place_device", {{"kind", "mailbox"}, {"position", {4000, -5950, 0}}, {"circuit", "1"}}, "circuit");
  const auto all = doc::exteriorDevices(m.document());
  ASSERT_EQ(all.size(), 5u);
  EXPECT_EQ(all[0].kind, "gate_light");
  EXPECT_EQ(all[0].mark, "設1");
  EXPECT_NEAR(all[0].heightMm, 1350, 0.01);  // the usual 1,800 is over this 1,500 post: under its top
  EXPECT_NEAR(all[0].at.Y(), -5875, 0.01);  // the face of a 150 mm wall on y = -5800
  ASSERT_TRUE(all[0].front);
  EXPECT_NEAR(all[0].front->Y(), -1, 1e-6);
  const std::string c = cells(doc::exteriorDeviceTable(m.document()));
  EXPECT_TRUE(has(c, "|門灯|") && has(c, "1,350（目安）|未入力|3|")) << c;
  EXPECT_TRUE(has(c, "|外のコンセント|") && has(c, "防雨形か 未入力")) << c;
  EXPECT_TRUE(has(c, "|散水栓|") && has(c, "|地面|")) << c;
  // changed, listed, taken back in one step each
  const int undo = m.history().undoCount();
  ok("change_device", {{"id", plate["id"]}, {"height", 1500}, {"product", "真ちゅう"}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  const std::string listed = ok("list_devices").dump();
  EXPECT_TRUE(has(listed, "真ちゅう") && has(listed, "gate_light")) << listed;
  ok("change_device", {{"id", lamp["id"]}, {"height", 2000}});
  for (const auto& d : doc::exteriorDevices(m.document())) {
    if (d.kind == "nameplate") { EXPECT_NEAR(d.heightMm, 1500, 0.01); }
    if (d.kind == "gate_light") { EXPECT_NEAR(d.heightMm, 2000, 0.01); }
  }
  // the 外構図 has their symbols, the storey's electrical plan says where they are
  const auto s = set("construction");
  const std::string plan = words(s, "外構図");
  EXPECT_TRUE(has(plan, "設1") && has(plan, "設3") && has(plan, "\n表\n") && has(plan, "設4 散水栓") && has(plan, "外の設備の表")) << plan;
  EXPECT_TRUE(has(words(s), "建物から離れた外の物は「外構図」に描いた")) << "";
}

TEST_F(Exterior3, ThePavingIsCutByTheThicknessesGiven) {
  house();
  EXPECT_TRUE(doc::exteriorPavingSheets(m.document()).empty());
  ok("set_exterior_works", works());
  const auto sheets = doc::exteriorPavingSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  EXPECT_DOUBLE_EQ(sheets[0].scale, 10.0);
  EXPECT_EQ(sheets[0].view.hatchPatterns, (std::set<int>{8, 9, 10, 17})) << "lane marks1: concrete (the 捨てコンクリート plain; the face, whose bars are not told, neither: codereview17), crushed stone and the ground, in the legend";
  const std::string s = words(set("construction"), "舗装の断面図");
  for (const char* part : {"表層 150", "砕石 120", "下地　厚さ 未入力", "目地：伸縮目地", "縁石：コンクリート", "勾配 2%", "再生砕石"}) EXPECT_TRUE(has(s, part)) << part << "\n" << s;
  EXPECT_TRUE(has(s, "厚さが 1 つも未入力で、描いていない物：")) << s;  // 舗1 and the 犬走り
  EXPECT_TRUE(has(s, "未評価"));
  for (const auto& i : sheets[0].view.items)
    if (i.kind == draw::Item::Kind::Text) { EXPECT_GE(i.height, 2.5) << i.text; }
}

TEST_F(Exterior3, WhatMayBeABuildingIsAskedNotJudged) {
  house();
  ok("set_exterior_works", works());
  const std::string t = cells(doc::exteriorTable(m.document()));
  EXPECT_TRUE(has(t, "カーポート") && has(t, "建築物かどうかは確認が要る")) << t;
  const auto kinds = fits();
  EXPECT_EQ(std::count(kinds.begin(), kinds.end(), "exterior_building"), 1);
  // the 犬走り from its line: 600 to the right of the way the points go (the house on the left)
  const auto w = doc::exteriorWorksOf(m.document());
  const auto& apron = w.works.back();
  ASSERT_EQ(apron.points.size(), 4u);
  double least = 0;
  for (const auto& p : apron.points) least = std::min(least, p[0]);
  EXPECT_NEAR(least, -600, 1.0);
  EXPECT_FALSE(call("set_exterior_works", {{"works", {{{"kind", "paving"}, {"points", {{0, 0}, {1000, 0}, {1000, 1000}}}, {"width_mm", 600}}}}}).value("ok", true));
}

TEST_F(Exterior3, TheGroundFallsBetweenItsHeights) {
  house();
  ok("set_exterior_works", works());
  const auto falls = doc::exteriorGroundFalls(m.document());
  ASSERT_GE(falls.size(), 2u);
  bool towards = false, level = false;
  for (const auto& f : falls) {
    if (f.toBuilding) {
      towards = true;
      EXPECT_EQ(f.slope().find("1/36"), 0u) << f.slope();  // 50 in 1,800
    }
    level = level || f.level();
  }
  EXPECT_TRUE(towards && level);
  const auto kinds = fits();
  EXPECT_EQ(std::count(kinds.begin(), kinds.end(), "ground_to_building"), 1);
  EXPECT_FALSE(doc::exteriorGroundTable(m.document()).rows.empty());
  json asked = works();
  asked["slopes"] = {{{"from", {-700, 0}}, {"to", {-2500, 7000}}}};
  ok("set_exterior_works", asked);
  const auto more = doc::exteriorGroundFalls(m.document());
  EXPECT_TRUE(std::any_of(more.begin(), more.end(), [](const auto& f) { return f.asked; }));
  asked["slopes"] = {{{"from", {0, 0}}, {"to", {-2500, 7000}}}};
  EXPECT_FALSE(call("set_exterior_works", asked).value("ok", true));  // no height there
}

// All of it in: the application's papers have the same words as without it.
TEST_F(Exterior3, TheApplicationIsTheSame) {
  house();
  json plain = works();
  plain["works"] = json::array({works()["works"][0], works()["works"][2]});  // what the 配置図 had before this lane
  plain.erase("heights");
  ok("set_exterior_works", plain);
  json d = basins(0, false);
  d["points"][0].erase("top_mm");
  ok("set_site_drainage", d);
  const std::string submit = words(set("submit")), all = words(set("all"));
  json more = works();
  more["works"] = json::array({works()["works"][0], works()["works"][2], works()["works"][3], works()["works"][4]});
  ok("set_exterior_works", more);
  ok("set_site_drainage", basins(0, false));
  for (const auto& [kind, x, y] : std::vector<std::tuple<const char*, double, double>>{
           {"gate_light", 3500, -5950}, {"garden_light", 9500, 6500}, {"site_outlet", 11000, 6000}, {"nameplate", 4200, -5950}, {"mailbox", 4000, -5950}, {"ground_tap", -1500, 2000}})
    ok("place_device", {{"kind", kind}, {"position", {x, y, 0}}});
  EXPECT_EQ(words(set("submit")), submit);
  EXPECT_EQ(words(set("all")), all);
}
