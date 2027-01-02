// Lane refcompare2 (docs/lanes/refcompare2.md): how the 天井裏等 are kept from the rooms (平成15年国土交通省告示第274号 第一第三号) on
// the paper with the airflow and in the set's check, and the boundary on the 敷地面積求積図 (its points with their markers, its
// sides by name and length, what is beyond). A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SiteMarkers.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct RefCompare2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string living, bed;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"thickness", 120}, {"height", 2700}});
    living = ok("create_room", {{"at", {1800, 1800}}, {"name", "居間"}})["id"];
    bed = ok("create_room", {{"at", {5400, 1800}}, {"name", "寝室"}})["id"];
    for (const auto& id : {living, bed}) {
      ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
      ASSERT_TRUE(m.setRoomDaylight(id, "dwelling", "equipment"));
    }
    ok("set_room_ventilation", {{"id", living}, {"fan_m3h", 60}, {"fan_unit", "換気1"}, {"method", "type3"}});
    ok("set_room_ventilation", {{"id", bed}, {"fan_m3h", 30}, {"fan_unit", "換気2"}, {"method", "type1"}});
  }
  // 14 x 11 m, the road on the south, its south-east corner cut (1 m sides).
  void site() {
    const std::string s = ok("create_polygon", {{"points", {{-3000, -4000, 0}, {10000, -4000, 0}, {11000, -3000, 0}, {11000, 7000, 0}, {-3000, 7000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {-3000, -4000, 0}}, {"end", {10000, -4000, 0}}, {"width_m", 4.0}, {"frontage_m", 13.0},
                         {"kind", "法42条1項1号道路"}, {"source", "架空の測量図"}});
  }
  std::string atticNotes() {
    std::string out;
    for (const auto& n : ventilationVolumeTable(m.document()).notes)
      if (n.find("天井裏等") != std::string::npos) out += n + "\n";
    return out;
  }
  static bool has(const draw::Sheet& sheet, const std::string& words) {
    return std::any_of(sheet.items.begin(), sheet.items.end(),
                       [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text.find(words) != std::string::npos; });
  }
  static int times(const draw::Sheet& sheet, const std::string& words) {
    return static_cast<int>(std::count_if(sheet.items.begin(), sheet.items.end(),
                                          [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == words; }));
  }
};
}  // namespace

TEST_F(RefCompare2, TheAtticsMeasureIsWrittenWithTheAirflow) {
  house();
  std::string notes = atticNotes();
  EXPECT_NE(notes.find("換気1（第三種）、換気2（第一種）　未入力"), std::string::npos) << notes;
  // 本文 with a 第三種 is doubtful, with a 第一種 it is the notice's own words.
  ok("set_room_ventilation", {{"id", living}, {"air_pressure", "positive"}});
  ok("set_room_ventilation", {{"id", bed}, {"air_pressure", "positive"}});
  notes = atticNotes();
  EXPECT_NE(notes.find("換気1（第三種）　要確認："), std::string::npos) << notes;
  EXPECT_NE(notes.find("換気2（第一種）　本文："), std::string::npos) << notes;
  ok("set_room_ventilation", {{"id", living}, {"air_pressure", "f3star"}});
  ok("set_room_ventilation", {{"id", bed}, {"air_pressure", "airtight"}});
  notes = atticNotes();
  EXPECT_NE(notes.find("換気1（第三種）　ロ："), std::string::npos) << notes;
  EXPECT_NE(notes.find("換気2（第一種）　イ："), std::string::npos) << notes;
  EXPECT_EQ(notes.find("未入力"), std::string::npos) << notes;
  EXPECT_EQ(notes.find("適合"), std::string::npos) << notes;
}

TEST_F(RefCompare2, TheCheckOfTheSetTellsTheMeasureNotGiven) {
  house();
  const auto found = [&]() -> std::string {
    DrawingSetSpec spec;
    spec.purpose = "submit";
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << set.error();
    std::string out;
    if (set)
      for (const auto& f : checkDrawingSetContents(m.document(), *set))
        if (f.kind == "attic_hcho_missing") {
          EXPECT_EQ(f.severity, "warning");
          EXPECT_NE(set->names.at(f.sheet).find("必要換気量の計算"), std::string::npos);
          out += f.text + "\n";
        }
    return out;
  };
  std::string text = found();
  EXPECT_NE(text.find("換気1"), std::string::npos) << text;
  EXPECT_NE(text.find("換気2"), std::string::npos) << text;
  ok("set_room_ventilation", {{"id", living}, {"air_pressure", "positive"}});  // a 第三種
  ok("set_room_ventilation", {{"id", bed}, {"air_pressure", "airtight"}});
  text = found();
  EXPECT_NE(text.find("換気1」 は第三種換気"), std::string::npos) << text;
  EXPECT_EQ(text.find("換気2"), std::string::npos) << text;
  ok("set_room_ventilation", {{"id", living}, {"air_pressure", "f3star"}});
  EXPECT_TRUE(found().empty());
}

TEST_F(RefCompare2, TheBoundaryIsOnTheSitesAreaSheet) {
  house();
  site();
  const auto sheet = [&] {
    const auto sheets = areaEvidenceSheets(m.document(), 100);
    EXPECT_TRUE(sheets) << sheets.error();
    return sheets ? sheets->front() : draw::Sheet{};
  };
  draw::Sheet s = sheet();
  EXPECT_TRUE(has(s, "境界の点と辺"));
  EXPECT_TRUE(has(s, "登録した敷地境界の輪郭"));  // the formulas' own notes stay
  EXPECT_TRUE(has(s, "曲線の境界は"));
  EXPECT_EQ(times(s, "道路境界線 13,000"), 1);
  EXPECT_EQ(times(s, "隣地境界線 14,000"), 1);
  EXPECT_EQ(times(s, "隣地境界線 11,000"), 1);
  EXPECT_FALSE(has(s, "隣地境界線 1,414"));  // the cut corner: too short for the words, in the table
  EXPECT_EQ(times(s, "1,414"), 1);
  EXPECT_TRUE(has(s, "短い辺は、この表のとおり"));
  EXPECT_TRUE(has(s, "法42条1項1号道路　幅員 4.00 m"));
  EXPECT_EQ(times(s, "未入力"), 5);  // no marker is made up
  const json rows = ok("site_info").at("markers").at("points");
  ASSERT_EQ(rows.size(), 5u);
  json points = json::array();
  for (int i = 1; i <= 4; ++i) points.push_back({{"point", i}, {"marker", "concrete"}});
  points.push_back({{"at", rows[4]["at"]}, {"marker", "other"}, {"note", "塀の角"}});
  const json answer = ok("set_site_markers", {{"points", points}, {"source", "架空の測量図"}});
  EXPECT_EQ(answer.at("points").at(4).at("marker_text"), "塀の角");
  s = sheet();
  EXPECT_EQ(times(s, "コンクリート杭"), 4);
  EXPECT_EQ(times(s, "塀の角"), 1);
  EXPECT_EQ(times(s, "未入力"), 0);
  EXPECT_TRUE(has(s, "境界標の確認資料：架空の測量図"));
  ok("undo");
  EXPECT_EQ(times(sheet(), "未入力"), 5);
}

TEST_F(RefCompare2, TheMarkersAreCheckedAndKept) {
  EXPECT_FALSE(call("set_site_markers", {{"points", {{{"point", 1}, {"marker", "concrete"}}}}}).value("ok", true));  // no boundary
  site();
  EXPECT_FALSE(call("set_site_markers", {{"points", {{{"point", 6}, {"marker", "concrete"}}}}}).value("ok", true));
  EXPECT_FALSE(call("set_site_markers", {{"points", {{{"point", 1}, {"marker", "wood"}}}}}).value("ok", true));
  EXPECT_FALSE(call("set_site_markers", {{"points", {{{"point", 1}, {"marker", "other"}}}}}).value("ok", true));  // what?
  EXPECT_FALSE(call("set_site_markers", {{"points", {{{"at", {0, 0}}, {"marker", "stone"}}}}}).value("ok", true));
  EXPECT_FALSE(call("set_site_markers", {{"points", {{{"point", 1}, {"marker", "stone"}}, {{"point", 1}, {"marker", "nail"}}}}}).value("ok", true));
  ok("set_site_markers", {{"points", {{{"point", 2}, {"marker", "stone"}}}}});
  const auto path = testing::TempDir() + "refcompare2_markers.sbr";
  ASSERT_TRUE(m.save(path));
  Modeler other;
  ASSERT_TRUE(other.load(path));
  const auto rows = siteBoundaryRows(other.document()).rows;
  ASSERT_EQ(rows.size(), 5u);
  EXPECT_EQ(rows[1].marker, "stone");
  EXPECT_TRUE(rows[0].marker.empty());
}
