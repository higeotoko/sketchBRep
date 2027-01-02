// Lane auditfix1 (docs/lanes/auditfix1.md): what a mock review of the application's papers stopped on (lane review9's A):
// the road's height, a 見付面積 smaller than its drawing's, a brace through a door, the rain's 竪樋 on the sewage's system,
// the 高度地区's limit above the drawn part, a sloped ceiling's two heights, the 登り梁's joints, the 指定容積率 not given.
// Small houses, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct AuditFix1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
  }
  void twoStoreys() {
    levels();
    const json outline = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2900}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", 3500}, {"height", 2800}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", 6300},
                       {"pitch", 4}, {"eave", 600}});
  }
  // A site with a road of 4 m on its south.
  void site(double depth = 7000) {
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, depth, 0}, {-3000, depth, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "架空の測量図"}});
    road();
  }
  void road(json more = json::object()) {
    json a = {{"start", {-3000, -3000, 0}}, {"end", {9000, -3000, 0}}, {"width_m", 4.0}, {"frontage_m", 12.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}};
    a.merge_patch(more);
    ok("set_site_road", a);
  }
  static std::string words(const draw::View& v) {
    std::string out;
    for (const auto& n : v.calculationNotes) out += n + "\n";
    for (const auto& k : v.bracingMarks) out += k.text + "\n";
    for (const auto& i : v.items) out += i.text + "\n";
    for (const auto& d : v.dimensions) out += d.text + "\n";
    return out;
  }
  std::string sitePlan() {
    const auto v = draw::makeView(m.document(), draw::sitePlanView());
    EXPECT_TRUE(v);
    return v ? words(*v) : std::string();
  }
  // Every sheet's words, by a part of its name.
  std::string sheetWords(const std::string& part) {
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(set) << set.error();
    std::string out;
    if (!set) return out;
    for (std::size_t i = 0; i < set->names.size(); ++i)
      if (set->names[i].find(part) != std::string::npos)
        for (const auto& item : set->sheets[i].items) out += item.text + "\n";
    out.erase(std::remove(out.begin(), out.end(), '\n'), out.end());  // a note broken over lines is one text
    return out;
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
};
}  // namespace

// A-3 (規則第1条の3: 配置図 「敷地の接する道の境界部分との高低差」, 断面図 「前面道路の路面の中心の高さ」): not entered, it is said so
// on both sheets and in stage 1; entered, its height is on both, with the difference from the GL.
TEST_F(AuditFix1, TheRoadsHeightIsOnTheSitePlanAndTheSection) {
  twoStoreys();
  site();
  EXPECT_FALSE(roadSurfaceOf(m.document(), *m.document().settings().siteBoundary->road).zMm);
  EXPECT_TRUE(has(sitePlan(), "敷地と道路の高低差 未入力")) << sitePlan();
  const auto roadRow = [&] {
    for (const auto& c : permitChecks(m.document(), 1))
      if (c.item == "道路・接道") return c;
    return PermitCheck{};
  };
  EXPECT_EQ(roadRow().state, "入力不足") << roadRow().details;
  std::string section = sheetWords("B-B 断面図");
  // Lane plainelev1: on the sections what is not given is 「未定」 at its place.
  EXPECT_TRUE(has(section, "路面の中心の高さ 未定")) << section;

  road({{"surface_z", -400}});
  EXPECT_EQ(m.document().settings().siteBoundary->road->surfaceZ.value_or(0), -400);
  EXPECT_NE(roadRow().state, "入力不足") << roadRow().details;
  EXPECT_FALSE(has(sitePlan(), "敷地と道路の高低差 未入力"));
  EXPECT_TRUE(has(sitePlan(), "GL-400")) << sitePlan();
  section = sheetWords("B-B 断面図");
  EXPECT_TRUE(has(section, "GL-400")) << section;
  EXPECT_FALSE(has(section, "路面の中心の高さ 未入力")) << section;
}

// A-3: the height study's datum is the road's centre when it starts there (edge height = width x slope over it); an entered
// height other than it is told.
TEST_F(AuditFix1, TheRoadsHeightAgreesWithTheSlantsStart) {
  twoStoreys();
  site();
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 4000 * 1.25 - 400}, {"slope", 1.25}, {"width_m", 4}, {"distance_m", 20}}}});
  const auto surface = [&] { return roadSurfaceOf(m.document(), *m.document().settings().siteBoundary->road); };
  ASSERT_TRUE(surface().zMm);
  EXPECT_TRUE(surface().fromStudy);
  EXPECT_NEAR(*surface().zMm, -400, 0.5);
  road({{"surface_z", 0}});
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 4000 * 1.25 - 400}, {"slope", 1.25}, {"width_m", 4}, {"distance_m", 20}}}});
  EXPECT_FALSE(surface().fromStudy);
  EXPECT_FALSE(roadSurfaceIssue(m.document(), *m.document().settings().siteBoundary->road).empty());
}

// A-10 (規則第1条の3 表二 「各部分の高さの限度」): a limit wholly over the house by more than 2 m is drawn on the section with its
// height; the site plan names the 高度地区 with its formula, the point's height and its limit.
TEST_F(AuditFix1, AHeightDistrictOverTheHouseIsDrawn) {
  twoStoreys();
  site();
  ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "yokohama_5"}, {"source", "架空の都市計画図"}});
  ok("set_height_study", {{"ground_z", 0}, {"north_rise_m", 10}, {"district", true}, {"single_north_road", false},
                          {"boundaries", {{{9000, -3000, 0}, {9000, 7000, 0}}, {{9000, 7000, 0}, {-3000, 7000, 0}}, {{-3000, 7000, 0}, {-3000, -3000, 0}}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool drawn = false;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].find("B-B 断面図") != std::string::npos)
      for (const auto& item : set->sheets[i].items) drawn |= item.kind == draw::Item::Kind::Line && item.pen == draw::Pen::HeightLimit;
  EXPECT_TRUE(drawn);
  EXPECT_TRUE(has(sheetWords("B-B 断面図"), "高度地区 +10,")) << sheetWords("B-B 断面図");
  const std::string plan = sitePlan();
  EXPECT_TRUE(has(plan, "高度地区：第5種高度地区（")) << plan;
  // Lane siteplan1: the border asked for and the checked point are on the 計画概要's row.
  const std::string outline = sheetWords("計画概要");
  EXPECT_TRUE(has(outline, "地区の境界線は未入力")) << outline;
  EXPECT_TRUE(has(outline, "高度地区の検討位置")) << outline;
}

// A-1 (令第46条第4項): the 見付面積 given less than its drawing's parts: an error only when the parts make the walls short.
TEST_F(AuditFix1, AWindAreaThatHidesAShortageIsAnError) {
  twoStoreys();
  const auto kinds = [&](double metres) {
    json walls = json::array();
    const auto wall = [&](const char* id, const char* floor, const char* dir, json a, json b) {
      walls.push_back({{"id", id}, {"floor", floor}, {"direction", dir}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}});
    };
    for (const char* f : {"1", "2"}) {
      wall((std::string("x") + f).c_str(), f, "X", {0, 0}, {metres, 0});
      wall((std::string("y") + f).c_str(), f, "Y", {0, 0}, {0, 3 * M});
    }
    const auto floor = [](const char* id, const char* name) {
      return json{{"id", id}, {"name", name}, {"area_m2", 19.87}, {"weight_kn", 5}, {"wind_x_m2", 1}, {"wind_y_m2", 1},
                  {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    };
    ok("set_wall_calculation", {{"inputs", {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", {floor("1", "1階"), floor("2", "2階")}}, {"walls", walls}}}});
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(set);
    std::vector<DrawingSetFinding> out;
    for (const auto& f : checkDrawingSetContents(m.document(), *set))
      if (f.kind == "wind_area_short") out.push_back(f);
    return out;
  };
  const auto told = kinds(M);
  ASSERT_FALSE(windAreaShortfalls(m.document()).empty());
  ASSERT_FALSE(told.empty());
  EXPECT_EQ(drawingFindingSeverity("wind_area_short"), "error");
  EXPECT_TRUE(has(told.front().text, "不足")) << told.front().text;
  EXPECT_TRUE(has(sheetWords("見付面積算定図"), "要確認：1階 X 方向")) << sheetWords("見付面積算定図");
  EXPECT_TRUE(has(sheetWords("壁量計算表"), "見付面積を算定図の区画の和にすると不足")) << sheetWords("壁量計算表");
}

// A-7 (系統図 「配管設備の末端の連結先」): the 竪樋 is the rain's: not a basin of the sewage's system, whose basins keep their numbers;
// the rain's own way is written.
TEST_F(AuditFix1, ADownspoutIsNoBasinOfTheSewage) {
  twoStoreys();
  site();
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {1000, 1000, 600}}});
  ok("set_site_drainage", {{"points", {{{"kind", "downspout"}, {"at", {-100, -100}}}, {{"kind", "sewage_basin"}, {"at", {-600, 300}}},
                                       {{"kind", "rain_basin"}, {"at", {-600, -600}}}, {{"kind", "public_basin"}, {"at", {7000, -2500}}}}},
                           {"sewers", {{{"points", {{-3000, -4000}, {9000, -4000}}}, {"label", "公共下水道"}}}},
                           {"rain_outlet", "敷地内で浸透"}, {"no_retaining_wall", true}, {"source", "架空の下水道台帳"}});
  const auto basins = drainBasins(m.document());
  ASSERT_EQ(basins.size(), 2u);
  EXPECT_EQ(basins[0].number, 2);
  EXPECT_EQ(basins[1].number, 4);
  const PlumbingSystem s = plumbingSystem(m.document());
  for (const auto& n : s.drain) EXPECT_FALSE(has(n.label, "竪樋")) << n.label;
  ASSERT_EQ(s.rain.size(), 3u);
  EXPECT_TRUE(has(s.rain[0].label, "敷地内で浸透")) << s.rain[0].label;
  EXPECT_EQ(s.rain[2].parent, s.rain[1].id);  // 竪樋 → 雨水ます → 放流先
  EXPECT_EQ(s.rain[1].parent, s.rain[0].id);
  EXPECT_TRUE(has(words(plumbingSystemView(m.document(), 100)), "雨水の放流先：敷地内で浸透"));
}

// A-14 (法第52条第1項・第2項): the 指定容積率 not given: 未入力, the road's limit beside it as what it is; given, the smaller.
TEST_F(AuditFix1, TheFloorAreaRatioIsNotTheRoadsAlone) {
  twoStoreys();
  site();
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const auto item = [&] {
    for (const auto& face : permitApplicationFaces(m.document()))
      for (const auto& row : face.table.rows)
        if (row[0].find("第52条第1項及び第2項") != std::string::npos) return row[1];
    return std::string();
  };
  EXPECT_EQ(item().rfind("未入力（", 0), 0u) << item();
  EXPECT_TRUE(has(item(), "160 %")) << item();
  ok("set_project_outline", {{"items", {{"designated_far", "200"}}}});
  EXPECT_EQ(item(), "160 %");
  ok("set_project_outline", {{"items", {{"designated_far", "80"}}}});
  EXPECT_EQ(item(), "80 %");
}

// A-4 (令第46条第1項・第4項): a brace whose bay has a door cut in it afterwards: its wall is not counted, the storey is told without it,
// and check_drawing_set tells it as an error; the door taken away, all as before.
TEST_F(AuditFix1, ABraceThroughADoorIsNotCounted) {
  const auto br = [](int i, int j, int u, int v) { return json{{"storey", 1}, {"from", {i, j}}, {"to", {u, v}}}; };
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"braces", {br(0, 0, 1, 0), br(5, 4, 6, 4), br(0, 0, 0, 1), br(6, 3, 6, 4)}}}},
                        {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "1FL") == 0) fl = l.elevation;
  const json made = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                                       {"height", 2700}, {"base", fl}});
  const auto wall = [](const char* id, const char* dir, json a, json b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", dir}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}};
  };
  ok("set_wall_calculation",
     {{"inputs", {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                  {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 5}, {"wind_x_m2", 1}, {"wind_y_m2", 1},
                               {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}}},
                  {"walls", {wall("a", "X", {0, 0}, {M, 0}), wall("b", "X", {5 * M, 4 * M}, {6 * M, 4 * M}), wall("c", "Y", {0, 0}, {0, M}),
                             wall("d", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}}}});
  const auto row = [&](const char* direction) {
    const json q = ok("check_wall_quantity");
    for (const auto& r : q.at("rows"))
      if (r.at("direction") == direction) return r;
    return json::object();
  };
  // (the 見付面積 given, 1 m², is far under the house's: 要確認 by that, lane oneanswer1; the walls are all counted)
  EXPECT_TRUE(row("X").value("model_short", false) && !row("X").contains("walls_left_out")) << row("X").dump();
  const auto errors = [&] {
    int n = 0;
    const json r = ok("check_drawing_set");
    for (const auto& f : r.value("model", json::array())) n += f.value("kind", "") == "member_in_opening" && f.value("severity", "") == "error";
    return n;
  };
  EXPECT_EQ(errors(), 0);
  ok("place_openings", {{"host", made.at("ids")[3]}, {"face_normal", {0, -1, 0}}, {"at", {0.5 * M, 0, fl + 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});
  const json x = row("X");
  // The wall with it is not counted, and it is said (enough without it for the values given: the owner, 2026-12-26, lane houses6a).
  EXPECT_TRUE(x.value("model_short", false)) << x.dump();
  EXPECT_NEAR(x.at("existing_m").get<double>(), 2 * M / 1000, 1e-9) << x.dump();
  ASSERT_EQ(x.at("walls_left_out").size(), 1u) << x.dump();
  EXPECT_EQ(x.at("walls_left_out")[0].at("id"), "a");
  EXPECT_TRUE(has(x.at("reasons").dump(), "筋かいが開口")) << x.dump();
  const auto of272 = ok("check_wall_quantity");
  for (const auto& q : of272.at("quarter_balance"))  // lane wallpart1: its balance is 要確認
    if (q.at("direction") == "X") EXPECT_TRUE(q.value("to_confirm", false)) << q.dump();
  EXPECT_TRUE(row("Y").value("model_short", false) && !row("Y").contains("walls_left_out"));
  const auto through = membersThroughOpenings(m.document());
  EXPECT_TRUE(std::any_of(through.members.begin(), through.members.end(), [](const auto& t) { return t.kind == "brace"; }));
  EXPECT_GE(errors(), 1);
  // The columns at that wall's ends: no N value (without the brace it came out smaller, as if settled).
  int open = 0;
  const json columns = ok("column_n_values").at("columns");
  for (const auto& c : columns)
    if (c.at("at")[1].get<double>() < 1.0 && c.at("at")[0].get<double>() < M + 1.0) {
      ++open;
      EXPECT_EQ(c.at("status"), "not_evaluated") << c.dump();
    }
  EXPECT_EQ(open, 2);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(row("X").value("model_short", false) && !row("X").contains("walls_left_out"));
}

// A-12 (令第47条第1項): the 登り梁's ends on the hardware list and by its table: the 仕口's form, and the fastening 未入力 until given.
TEST_F(AuditFix1, TheSlopedBeamsEndsAreOnTheHardwareList) {
  json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}, {"roof_framing", "noboribari"},
                 {"noboribari", {{"eave_joint", "watariago"}}}};
  // The frame, the roof on its 桁, then the roof raised as the frame asks and the frame made again.
  json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const std::string frame = made.at("frame");
  double eave = 0;
  for (const auto& l : m.levels())
    if (l.id == made.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", eave},
                     {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const auto again = [&] {
    return ok("generate_frame", {{"inputs", inputs}, {"replace", frame}, {"preview", false}, {"expected_revision", m.history().revision()}});
  };
  made = again();
  for (const auto& z : made.value("noboribari", json::array()))
    if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) ok("change_roof", z.at("roof_adjust").at("change_roof"));
  again();
  const auto ends = slopedBeamJoints(m.document());
  ASSERT_GE(ends.size(), 2u);
  EXPECT_EQ(ends[0].place, "桁");
  EXPECT_EQ(ends[0].form, "渡り腮");
  EXPECT_TRUE(ends[0].hardware.empty());
  const auto listed = [&](const std::string& part) {
    for (const auto& r : jointHardwareTable(m.document()).rows)
      if (r[0].rfind("登り梁の端（桁）", 0) == 0) return has(r[1], part);
    return false;
  };
  EXPECT_TRUE(listed("緊結の方法 未入力"));
  inputs["noboribari"]["eave_hardware"] = "架空金物 T-1";
  again();
  EXPECT_TRUE(listed("架空金物 T-1"));
}

// The site plan's notes stay in the column at its right when they are more than its narrowest width holds (they went above the
// drawing, and the site was drawn a scale or two smaller).
TEST_F(AuditFix1, ManyNotesTakeAWiderColumn) {
  twoStoreys();
  site();
  const auto v = draw::makeView(m.document(), draw::sitePlanView());
  ASSERT_TRUE(v) << v.error();
  draw::View view = *v;
  view.calculationNotes.assign(40, "あいうえおかきくけこさしすせそたちつてとなにぬねのはひふへほまみ");  // 32 characters: two lines in 30
  draw::SheetSpec spec;
  spec.scale = 200;
  spec.paper = "A3";
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  EXPECT_FALSE(sheet->overflows);
  int notes = 0;
  for (const auto& i : sheet->items)
    if (has(i.text, "あいうえお")) {
      ++notes;
      EXPECT_GT(i.points.front().X() / spec.scale, sheet->paperWidth / 2) << i.text;
    }
  EXPECT_EQ(notes, 40);
}
