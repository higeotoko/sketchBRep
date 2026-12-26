// Lane mockreview3 (docs/lanes/mockreview3.md): what the third mock examination of 例題E・G・H・N found wrong for any house.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Mockreview3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
};
}  // namespace

// 令2条1項2号: what stands out 1 m or more is measured from the wall's centre line. A balcony 910 from the face of a wall
// 191 thick (例題E: 1,005.5 from the line) counts its strip, and is said.
TEST_F(Mockreview3, ABalconyJustOverOneMetreFromTheCentreLineCounts) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {9100, 0}, {9100, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 191}, {"height", 3000}})["ids"];
  const double house = 9100.0 * 7280;
  ok("create_balcony", {{"host", walls[0]}, {"at", {4550, -500}}, {"width", 2730}, {"depth", 910}});
  AreaTable t = areaTable(m.document());
  EXPECT_NEAR(t.buildingArea, house + 730.0 * 5.5, 1.0);
  bool said = false;
  for (const auto& n : t.legalNotes) said |= n.find("壁の中心線から 1 m 以上出たバルコニー") != std::string::npos;
  EXPECT_TRUE(said);
}

// Under 1 m from the centre line: nothing.
TEST_F(Mockreview3, ABalconyUnderOneMetreFromTheCentreLineDoesNot) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {9100, 0}, {9100, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 191}, {"height", 3000}})["ids"];
  ok("create_balcony", {{"host", walls[0]}, {"at", {4550, -500}}, {"width", 2730}, {"depth", 900}});
  EXPECT_NEAR(areaTable(m.document()).buildingArea, 9100.0 * 7280, 1.0);
}

// The 壁量計算表 writes the storey's area as the other papers do (66.24 of 66.248, not 66.25), where the Σwi is from, and
// the formula's lines (α, T, Ai, Lw): the coefficient can be followed from the sheet.
TEST_F(Mockreview3, TheWallTableWritesTheAreaAsTheOtherPapersAndHowLwIsFound) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 2900}, {"", "RFL", 5600}}));
  const auto floor = [](const char* id, double kn) {
    return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 66.248}, {"weight_kn", kn}, {"wind_x_m2", 40.0}, {"wind_y_m2", 40.0}, {"walls_complete", true}};
  };
  json in{{"height_m", 7.8}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
          {"floors", {floor("1", 170), floor("2", 80)}}, {"walls", json::array({{{"id", "a"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"},
          {"start", {0, 0}}, {"end", {2000, 0}}, {"height_mm", 2900}, {"verified", true}}})}};
  ok("set_wall_calculation", {{"inputs", in}});
  const auto text = [&] {
    const draw::Table t = scheduleTable(m.document(), 7);
    std::string s;
    for (const auto& r : t.rows) for (const auto& c : r) s += c + "|";
    for (const auto& n : t.notes) s += n + "\n";
    return s;
  };
  std::string s = text();
  EXPECT_NE(s.find("|66.24|"), std::string::npos) << s;
  EXPECT_EQ(s.find("66.25"), std::string::npos) << s;
  EXPECT_NE(s.find("累積荷重 170.0 kN、出典：未入力"), std::string::npos) << s;
  // Lw of the 2nd storey by hand: α 80/170 = 0.471, T 0.234, Ai 1.272..., 0.2 x 80 / (0.0196 x 66.248) x Ai = 15.67.
  EXPECT_NE(s.find("αi = Σwi / Σw1 = 80.0 / 170.0 = 0.471"), std::string::npos) << s;
  EXPECT_NE(s.find("0.0196 × 66.248) = 15.6"), std::string::npos) << s;
  in["floors"][0]["weight_source"] = "荷重の計算書（架空）";
  ok("set_wall_calculation", {{"inputs", in}});
  s = text();
  EXPECT_NE(s.find("累積荷重 170.0 kN、出典：荷重の計算書（架空））"), std::string::npos) << s;
}

// The 断熱仕様表 said a floor's insulation does not fit its layer, with only the roof's reason under it.
TEST_F(Mockreview3, TheInsulationTableSaysWhyAFloorDoesNotFit) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}})}});
  ok("create_slab", {{"outline", {{0, 0}, {3000, 0}, {3000, 3000}, {0, 3000}}}, {"top", 600}, {"thickness", 24}});
  Modeler::MemberSpec joist;
  joist.start = gp_Pnt(500, 100, 570), joist.end = gp_Pnt(500, 2900, 570);  // its top at 1FL
  joist.section.width = 45, joist.section.depth = 60;
  joist.role = "joist";
  joist.materialClass = "timber";
  ASSERT_TRUE(m.createMember(joist));
  std::vector<std::string> slabs;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "slab") slabs.push_back(o.id);
  ok("set_insulation", {{"ids", slabs}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65}, {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
  int said = 0;
  for (const auto& n : insulationSpecificationTable(m.document()).notes) said += n.find("根太の高さ 60 mm より厚く") != std::string::npos;
  EXPECT_EQ(said, 1);
}

// The frame's floor hole goes by the grid's bays: 例題N's is 640 past the top of the stair, where the 平面図 and the 床面積 have a
// floor and the 2階床伏図 none. Said; not when the hole fits the stair, nor when the rest of it is a 吹抜け.
TEST_F(Mockreview3, AFloorHoleWiderThanItsStairIsSaid) {
  constexpr double M = 910;
  ok("create_stair", {{"path", {{M, 1.5 * M}, {4 * M, 1.5 * M}}}, {"base", 600}, {"rise", 2900}, {"width", 780}});
  const auto frame = [&](int to) {
    const json made = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 3}, {"storeys", 2}, {"levels", {{"first_fl", 600}, {"second_fl", 3500}}},
                                                        {"floor_openings", {{{"storey", 2}, {"x", {1, to}}, {"y", {1, 2}}}}}}},
                                            {"preview", false}, {"expected_revision", m.history().revision()}});
    return made.at("frame");
  };
  const auto wide = [&] {
    std::vector<SiteFit> out;
    for (const SiteFit& f : siteFits(m.document()))
      if (f.kind == "stair_hole_wide") out.push_back(f);
    return out;
  };
  json id = frame(5);
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 3 * M}, {0, 3 * M}, {0, 0}})}, {"height", 2400}, {"base", 3500}, {"thickness", 120}});
  const json room = ok("create_room", {{"at", {0.5 * M, 0.5 * M}}, {"base", 3500}, {"name", "2階ホール"}}).at("id");
  auto told = wide();
  ASSERT_EQ(told.size(), 1u);
  EXPECT_NE(told[0].text.find("階段より 910 mm 大きく"), std::string::npos) << told[0].text;
  EXPECT_NE(told[0].text.find("2階ホール"), std::string::npos) << told[0].text;
  EXPECT_FALSE(siteFitNotes(siteFits(m.document()), "2階床伏図").empty());
  bool checked = false;
  const json set = ok("check_drawing_set", {{"content", false}});
  for (const auto& f : set.at("model")) checked |= f.value("kind", std::string()) == "stair_hole_wide";
  EXPECT_TRUE(checked);
  ok("rename", {{"id", room}, {"name", "吹抜け"}});
  EXPECT_TRUE(wide().empty());
  ok("rename", {{"id", room}, {"name", "2階ホール"}});
  ok("delete", {{"ids", json::array({id})}});
  id = frame(4);
  EXPECT_TRUE(wide().empty());
}

// 例題E: the person gave the storey's area rounded (66.25 of the model's 66.248): the table writes the 66.24 of the 求積図, and says
// what it reckoned with. An area that is another one stays as given.
TEST_F(Mockreview3, TheWallTableWritesARoundedAreaAsTheModels) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 500}, {"", "RFL", 3300}}));
  ok("create_wall", {{"points", {{0, 0}, {8281, 0}, {8281, 8000}, {0, 8000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 500}});
  ok("create_slab", {{"outline", {{0, 0}, {8281, 0}, {8281, 8000}, {0, 8000}}}, {"top", 500}, {"thickness", 24}});
  const auto table = [&](double area) {
    ok("set_wall_calculation", {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
        {"floors", json::array({{{"id", "1F"}, {"name", "1階"}, {"area_m2", area}, {"weight_kn", 100}, {"wind_x_m2", 20}, {"wind_y_m2", 20}, {"walls_complete", true}}})},
        {"walls", json::array()}}}});
    const draw::Table t = scheduleTable(m.document(), 7);
    std::string s = t.rows.at(0).at(2) + "\n";
    for (const auto& n : t.notes) s += n + "\n";
    return s;
  };
  std::string s = table(66.25);
  EXPECT_EQ(s.substr(0, s.find('\n')), "66.24") << s;
  EXPECT_NE(s.find("計算の値は四捨五入した 66.25"), std::string::npos) << s;
  s = table(70.0);
  EXPECT_EQ(s.substr(0, s.find('\n')), "70.00") << s;
}
