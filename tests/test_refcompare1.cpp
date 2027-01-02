// Lane refcompare1 (docs/lanes/refcompare1.md): what the application's papers lacked beside a real set: the way on the site from
// the exit to the road with its width (施行令 第128条) and the main entrance's mark, how a sloped ceiling's average height was
// worked out (令第21条第2項), and the site plan's sides by name with fewer notes. Small houses, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SitePassage.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct RefCompare1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string living, hall;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // One storey, 7.28 x 3.64 m: a living room with a big window and a 玄関 with its door on the south; the road is on the south.
  void house(double window = 2400) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const std::string wall = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
    ok("create_wall", {{"points", {{5460, 0}, {5460, 3640}}}, {"thickness", 120}, {"height", 2700}});
    living = ok("create_room", {{"at", {2700, 1800}}, {"name", "居間"}})["id"];
    hall = ok("create_room", {{"at", {6400, 1800}}, {"name", "玄関"}})["id"];
    for (const auto& id : {living, hall}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {2700, -60, 1000}}, {"width", window}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "sliding_double"}}}});
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {6370, -60, 1000}}, {"width", 900}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}}}});
    ASSERT_TRUE(m.setRoomDaylight(living, "dwelling", "equipment"));
    ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  }
  void site(double x0 = -3000, double x1 = 11000) {
    const std::string s = ok("create_polygon", {{"points", {{x0, -4000, 0}, {x1, -4000, 0}, {x1, 7000, 0}, {x0, 7000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {x0, -4000, 0}}, {"end", {x1, -4000, 0}}, {"width_m", 4.0}, {"frontage_m", (x1 - x0) / 1000},
                         {"kind", "法42条1項1号道路"}, {"source", "架空の測量図"}});
    ok("set_site_zone", {{"zone", "residential"}, {"source", "確認用"}});
  }
  draw::View plan() {
    const auto v = draw::makeView(m.document(), draw::sitePlanView());
    EXPECT_TRUE(v);
    return v ? *v : draw::View{};
  }
  static std::string notes(const draw::View& v) {
    std::string out;
    for (const auto& n : v.calculationNotes) out += n + "\n";
    return out;
  }
  static int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
  }
  static bool marked(const draw::View& v, const std::string& part) {
    return std::any_of(v.bracingMarks.begin(), v.bracingMarks.end(), [&](const auto& b) { return b.text.find(part) != std::string::npos; });
  }
  static bool dimensioned(const draw::View& v, const std::string& text) {
    return std::any_of(v.dimensions.begin(), v.dimensions.end(), [&](const auto& d) { return d.text == text; });
  }
};
}  // namespace

TEST_F(RefCompare1, TheMainEntranceIsMarkedFromTheEntrancesDoor) {
  house();
  site();
  const auto e = mainEntrance(m.document());
  ASSERT_TRUE(e);
  EXPECT_NEAR(e->at.X(), 6370, 1.0);
  EXPECT_NEAR(e->out.Y(), -1.0, 1e-6);  // out of the building
  EXPECT_TRUE(marked(plan(), "主な出入口"));
  ok("set_site_passage", {{"entrance", {0, 1800}}});  // by hand: the person's
  const auto given = mainEntrance(m.document());
  ASSERT_TRUE(given && given->given);
  EXPECT_NEAR(given->out.X(), -1.0, 1e-6);
}

// 令第127条: a house of one storey whose 居室 has windows is not under 令第128条: nothing is asked for on the drawing.
TEST_F(RefCompare1, AHouseWithWindowsIsNotAskedForTheWay) {
  house();
  site();
  // The roof: what the window's daylight factor is worked out from.
  ok("create_roof", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}});
  const auto r = sitePassageReview(m.document());
  EXPECT_EQ(r.applies, "対象外") << r.reason;
  EXPECT_EQ(r.state, "対象外");
  EXPECT_EQ(notes(plan()).find("敷地内の通路"), std::string::npos) << notes(plan());
}

// A 居室 without windows (令第116条の2) puts the building under it: 900 mm for 3 storeys or fewer under 200 m²; not given: 未入力.
TEST_F(RefCompare1, AWindowlessRoomNeedsTheWay) {
  house(300);
  site();
  auto r = sitePassageReview(m.document());
  EXPECT_EQ(r.applies, "適用") << r.reason;
  EXPECT_EQ(r.requiredMm, 900.0);
  EXPECT_EQ(r.state, "未入力");
  EXPECT_NE(notes(plan()).find("敷地内の通路（令128条、幅員 900 mm 以上）：未入力"), std::string::npos) << notes(plan());

  const json points = ok("site_passage").at("candidate_points");
  ASSERT_EQ(points.size(), 2u) << points.dump();  // straight out to the road
  EXPECT_NEAR(points[1][1].get<double>(), -4000, 1.0);
  ok("set_site_passage", {{"passages", {{{"points", points}}}}});  // no width: the app does not make one up
  EXPECT_EQ(sitePassageReview(m.document()).state, "未入力");
  EXPECT_TRUE(marked(plan(), "通路（令128条）有効幅 未入力"));
  ok("set_site_passage", {{"passages", {{{"points", points}, {"width_mm", 800}}}}});
  EXPECT_EQ(sitePassageReview(m.document()).state, "参考値未満");
  ok("set_site_passage", {{"passages", {{{"points", points}, {"width_mm", 1200}}}}, {"source", "架空の外構図"}});
  r = sitePassageReview(m.document());
  EXPECT_EQ(r.state, "参考値以上") << (r.words.empty() ? "" : r.words[0]);
  EXPECT_TRUE(marked(plan(), "通路（令128条）有効幅 1,200"));
  EXPECT_EQ(notes(plan()).find("敷地内の通路"), std::string::npos);  // lane siteplan1: wide enough: said on the drawing alone
  const auto rows = permitRoomLawChecks(m.document());
  const auto row = std::find_if(rows.begin(), rows.end(), [](const auto& c) { return c.item == "敷地内の通路（令第128条）"; });
  ASSERT_NE(row, rows.end());
  EXPECT_EQ(row->state, "参考値以上") << row->details;
  EXPECT_NE(row->details.find("適合の判定ではありません"), std::string::npos);

  // One undo step, kept in the file, wrong ones refused.
  const std::string kept = m.document().settings().sitePassage;
  EXPECT_FALSE(call("set_site_passage", {{"passages", {{{"points", {{0, 0}}}}}}}).value("ok", true));
  EXPECT_EQ(m.document().settings().sitePassage, kept);
  m.undo();
  EXPECT_NE(m.document().settings().sitePassage, kept);
  m.redo();
  EXPECT_EQ(ok("site_info").at("passage").at("source"), "架空の外構図");
}

TEST_F(RefCompare1, AWayThroughTheWallOrShortOfTheRoadIsTold) {
  house(300);
  site();
  ok("set_site_passage", {{"passages", {{{"points", {{6370, 0}, {6370, -3000}}}, {"width_mm", 1000}},
                                        {{"points", {{6370, 0}, {6370, -300}, {0, -300}, {0, -4000}}}, {"width_mm", 1000}}}}});
  const auto r = sitePassageReview(m.document());
  ASSERT_EQ(r.states.size(), 2u);
  EXPECT_EQ(r.states[0], "要確認");
  EXPECT_NE(r.words[0].find("道の境界まで届いていない"), std::string::npos) << r.words[0];
  EXPECT_NE(r.words[1].find("建物の壁"), std::string::npos) << r.words[1];
  // A fence along the whole road closes it; one open there, or one taken down, does not.
  const auto fence = [&](const json& lines, const std::string& status) {
    json fences = json::array();
    for (const auto& l : lines) fences.push_back({{"points", l}, {"structure", "fence"}, {"fence_height_mm", 1200}, {"status", status}});
    ok("set_site_passage", {{"passages", {{{"points", {{6370, 0}, {6370, -4000}}}, {"width_mm", 1000}}}}});
    ok("set_site_fences", {{"fences", fences}});
    const auto review = sitePassageReview(m.document());
    return review.words.empty() ? std::string("none") : review.words[0];
  };
  const json whole = json::array({json::array({{-3000, -4000}, {11000, -4000}})});
  const json open = json::array({json::array({{-3000, -4000}, {5800, -4000}}), json::array({{6900, -4000}, {11000, -4000}})});
  EXPECT_NE(fence(whole, "new").find("塀がかかる"), std::string::npos);
  EXPECT_EQ(fence(whole, "remove").find("塀"), std::string::npos);
  EXPECT_EQ(fence(open, "new").find("塀"), std::string::npos);
}

TEST_F(RefCompare1, OtherUsesAndSizes) {
  house();
  site();
  ok("set_project_outline", {{"items", {{"main_use", "共同住宅"}}}});
  EXPECT_EQ(sitePassageReview(m.document()).applies, "適用");  // 法別表第一（い）欄（二）: 「住宅」 in its name is not a house
  ok("set_project_outline", {{"items", {{"main_use", "事務所"}}}});
  EXPECT_EQ(sitePassageReview(m.document()).applies, "未判定");
}

// 令第21条第2項: a gable 4/10 over 3.64 m from 2,700 high: the average between the lowest and the highest, by the volume.
TEST_F(RefCompare1, ASlopedCeilingsAverageHeightIsShownWithItsFormula) {
  house();
  ok("create_roof", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}});
  ok("set_room_finish", {{"id", living}, {"ceiling_shape", "sloped"}, {"ceiling_height", 0}});
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {500, 1800, 2300}}, {"airflow", {1, 0}}});
  ASSERT_TRUE(m.setRoomVentilation(living, "", 60.0, std::string("第3種換気")));
  const auto t = ventilationVolumeTable(m.document());
  std::string note;
  for (const auto& n : t.notes)
    if (n.find("平均天井高　居間") != std::string::npos) note = n;
  ASSERT_FALSE(note.empty());
  EXPECT_NE(note.find("容積"), std::string::npos) << note;
  EXPECT_NE(note.find("÷内法の床面積"), std::string::npos) << note;
  EXPECT_NE(note.find("令第21条第2項"), std::string::npos) << note;
  // The figures written give the average written.
  const auto after = [&](const std::string& word) { return std::stod(note.substr(note.find(word) + word.size())); };
  const double volume = after("容積 "), area = after("床面積 "), average = after("m²＝");
  EXPECT_NEAR(volume / area, average, 0.0015) << note;
  ok("set_room_finish", {{"id", living}, {"ceiling_shape", "flat"}, {"ceiling_height", 2400}});
  for (const auto& n : ventilationVolumeTable(m.document()).notes) EXPECT_EQ(n.find("平均天井高　"), std::string::npos) << n;
}

TEST_F(RefCompare1, TheSitePlansSidesHaveTheirNamesAndTheNotesAreFewer) {
  house();
  site();
  auto v = plan();
  EXPECT_TRUE(dimensioned(v, "道路境界線 14,000"));
  EXPECT_TRUE(dimensioned(v, "隣地境界線 14,000"));
  EXPECT_TRUE(dimensioned(v, "隣地境界線 11,000"));
  std::string all = notes(v);
  EXPECT_EQ(count(all, "寸法："), 1) << all;
  EXPECT_EQ(all.find("建物の外形：敷地の端"), std::string::npos) << all;
  EXPECT_EQ(all.find("上面投影線までの最短距離"), std::string::npos) << all;  // the walls' distances are drawn
  // One paper for the road and the fences: written once.
  ok("set_site_fences", {{"fences", {{{"points", {{-3000, 7000}, {11000, 7000}}}, {"structure", "fence"}, {"fence_height_mm", 1200}, {"status", "new"}}}}, {"source", "架空の測量図"}});
  // Lane siteplan1: the papers are on the list of the checks, not on the plain 配置図; the 地盤面算出表's drawing names each once.
  EXPECT_EQ(count(notes(plan()), "架空の測量図"), 0) << notes(plan());
  const auto works = [&] {
    draw::ViewSpec ground = draw::sitePlanView();
    ground.title = "地盤面算出表";
    const auto v = draw::makeView(m.document(), ground);
    EXPECT_TRUE(v);
    return v ? notes(*v) : std::string();
  };
  all = works();
  EXPECT_EQ(count(all, "架空の測量図"), 1) << all;
  EXPECT_NE(all.find("根拠の資料：道路・塀＝架空の測量図"), std::string::npos) << all;
  // Another sheet of the same set: its number alone.
  const auto fence = [&](const std::string& source) {
    ok("set_site_fences", {{"fences", {{{"points", {{-3000, 7000}, {11000, 7000}}}, {"structure", "fence"}, {"fence_height_mm", 1200}, {"status", "new"}}}}, {"source", source}});
    return works();
  };
  ok("set_site_road", {{"start", {-3000, -4000, 0}}, {"end", {11000, -4000, 0}}, {"width_m", 4.0}, {"frontage_m", 14.0},
                       {"kind", "法42条1項1号道路"}, {"source", "架空の町の申請図一式 A-1 配置図"}});
  all = fence("架空の町の申請図一式 A-2 立面図");
  EXPECT_NE(all.find("道路＝架空の町の申請図一式 A-1 配置図／塀＝同 A-2 立面図"), std::string::npos) << all;
}
