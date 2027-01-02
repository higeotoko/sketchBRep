// Lane smallfix4 (docs/lanes/smallfix4.md): the foundation after the frame is made again (generate_frame's answer and
// stage 8), the 延焼のおそれのある部分's walls, eaves and openings in one table, and the 住宅用防災機器's exemption and the
// ordinance's name in the plan's legend.
#include <gtest/gtest.h>

#include <algorithm>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Smallfix4 : testing::Test {
  sbr::doc::Modeler m;
  CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json());
  }
  json plan(const std::string& id) {
    const auto r = sbr::construction::checkFoundation(m.document(), json{{"foundation", id}}.dump());
    EXPECT_TRUE(r) << r.error();
    return json::parse(*r).at("plans")[0];
  }
};
bool has(const json& list, const std::string& words) {
  for (const auto& w : list)
    if (w.is_string() && w.get<std::string>().find(words) != std::string::npos) return true;
  return false;
}
}  // namespace

// The frame made again: its answer lists the foundations made from it, tells the one to make again with the command,
// and never makes it again itself; stage 8 then offers it, and generate_foundation {replace} with the same inputs
// makes it current.
TEST_F(Smallfix4, FrameMadeAgainTellsItsFoundationAndHowToMakeItAgain) {
  const json frame = ok("generate_frame", {{"inputs", {{"x_bays", 2}, {"y_bays", 2}, {"storeys", 1}}}, {"preview", false},
                                           {"expected_revision", m.history().revision()}});
  const std::string id = frame.at("frame");
  EXPECT_FALSE(frame.contains("foundations"));  // nothing was made from it yet
  const json made = ok("generate_foundation", {{"inputs", {{"frame", id}}}, {"preview", false},
                                               {"expected_revision", m.history().revision()}});
  const std::string root = made.at("foundation");
  // A second plan from two of its sills picked one by one.
  std::vector<std::string> sills;
  for (const auto& o : m.document().subtree(id)) {
    const auto* object = m.document().find(o);
    if (!object || object->isContainer()) continue;
    const auto kind = object->attributes.find("kind");
    if (kind != object->attributes.end() && kind->second == "sill") sills.push_back(o);
  }
  ASSERT_GE(sills.size(), 2u);
  const json picked = ok("generate_foundation", {{"inputs", {{"sources", {sills[0]}}}}, {"preview", false},
                                                 {"expected_revision", m.history().revision()}});
  const json on = json::parse(sbr::construction::foundationsOnFrame(m.document(), id));
  ASSERT_EQ(on.size(), 2u) << on.dump();
  // The preview: nothing changes, the answer tells both.
  const auto steps = m.history().undoCount();
  json preview = ok("generate_frame", {{"replace", id}, {"inputs", {{"x_bays", 3}}}});
  EXPECT_EQ(m.history().undoCount(), steps);
  ASSERT_TRUE(preview.contains("foundations")) << preview.dump().substr(0, 400);
  ASSERT_EQ(preview.at("foundations").size(), 2u);
  for (const auto& f : preview.at("foundations")) {
    if (f.at("foundation") == root) {
      EXPECT_EQ(f.at("by"), "frame");
      EXPECT_EQ(f.at("status"), "needs_regeneration");
      EXPECT_TRUE(f.at("regenerable"));
      EXPECT_EQ(f.at("args"), json({{"replace", root}}));
    } else {
      EXPECT_EQ(f.at("foundation"), picked.at("foundation"));
      EXPECT_EQ(f.at("by"), "sources");
      EXPECT_FALSE(f.at("regenerable"));
      EXPECT_NE(f.at("why").get<std::string>().find("選び直して"), std::string::npos);
    }
  }
  EXPECT_TRUE(has(preview.at("warnings"), "generate_foundation {\"replace\":\"" + root + "\"}")) << preview.at("warnings").dump();
  EXPECT_TRUE(has(preview.at("warnings"), "基礎は自動では作り直していません"));
  EXPECT_EQ(plan(root).at("status"), "current");
  // Applied: the frame only; the foundation is left for the person.
  json applied = ok("generate_frame", {{"replace", id}, {"inputs", {{"x_bays", 3}}}, {"preview", false},
                                       {"expected_revision", m.history().revision()}});
  EXPECT_TRUE(has(applied.at("warnings"), "作り直す前の土台から作られています"));
  EXPECT_EQ(plan(root).at("status"), "needs_regeneration");
  // Stage 8 says so (the panel's button reads these words).
  bool told = false;
  for (const auto& c : sbr::doc::permitFoundationChecks(m.document()))
    if (!c.targets.empty() && c.targets[0] == root) {
      told = c.details.rfind("土台が変わりました。", 0) == 0 && c.state == "要確認";
    }
  EXPECT_TRUE(told);
  // Made again with the same inputs: current.
  ok("generate_foundation", {{"replace", root}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(plan(root).at("status"), "current");
  // A frame made without replace says nothing of foundations.
  const json other = ok("generate_frame", {{"inputs", {{"x_bays", 1}, {"y_bays", 1}, {"storeys", 1}, {"origin", {20000, 0, 0}}}}});
  EXPECT_FALSE(other.contains("foundations"));
}

namespace {
constexpr const char* kSheetTitle = "外壁・軒裏・開口部の延焼確認";
}

// The drawing set's table of the 延焼のおそれのある部分: the outer walls in it and the eaves with their construction and
// stage 10's state, then the openings, in one table; without a zone asking for walls and eaves, the openings' table.
TEST_F(Smallfix4, TheWallsEavesAndOpeningsOfTheFireSpreadAreOneTable) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  // The 号 of 令第136条の2 is not chosen without the 延べ面積 (lane bugfix3, review 27): a closed room of 9 m², far from the road
  // and out of the 延焼のおそれのある部分, gives the house its floor area.
  ok("create_wall", {{"points", {{6000, 5000}, {9000, 5000}, {9000, 8000}, {6000, 8000}, {6000, 5000}}}, {"thickness", 120}, {"height", 2800},
                     {"type", "exterior_siding"}});
  // Lane lawsafe1: and one on 2F (no outer wall's type: not measured), so that no storey has walls and no floor area.
  ok("create_wall", {{"points", {{6000, 5000}, {9000, 5000}, {9000, 8000}, {6000, 8000}, {6000, 5000}}}, {"thickness", 120}, {"height", 2800},
                     {"base", 3000}});
  const std::string site =
      ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
  ASSERT_TRUE(m.setProjectOutline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  const std::string upper = ok("create_wall", {{"points", {{1000, 1800}, {4100, 1800}}}, {"base", 3000}, {"height", 2800},
                                               {"type", "exterior_siding"}, {"outside", "right"}})["ids"][0];
  ok("create_wall", {{"points", {{1000, 1800}, {4100, 1800}}}, {"base", 0}, {"height", 2800}, {"type", "exterior_siding"}, {"outside", "right"}});
  const auto geometry = m.document().siteBoundaryGeometry(site);
  ASSERT_TRUE(geometry);
  std::size_t north = 0;
  for (std::size_t i = 0; i < geometry->vertices.size(); ++i)
    if (geometry->vertices[i].Y() == 12000 && geometry->vertices[(i + 1) % geometry->vertices.size()].Y() == 12000) north = i;
  ASSERT_TRUE(m.setFireSpreadConditions({{north}, true, "調査票"}));
  const auto table = [&] { return sbr::doc::fireSpreadSheetTable(m.document(), sbr::doc::fireSpreadStudy(m.document(), false, true)); };
  // Not chosen yet: the wall's row asks for it.
  auto t = table();
  EXPECT_EQ(t.title, kSheetTitle);
  ASSERT_GE(t.rows.size(), 2u);
  EXPECT_EQ(t.headers[0], "部位・符号");
  EXPECT_EQ(t.rows[0][0], "外壁");
  EXPECT_EQ(t.rows[0][1], "2FL");
  EXPECT_EQ(t.rows[0][3], "未入力");
  EXPECT_EQ(t.rows[0][5], "5 m 以内");
  EXPECT_EQ(t.rows[0][6], "未入力");
  EXPECT_NE(t.rows[0][7].find("構造の仕様"), std::string::npos);
  EXPECT_EQ(t.rows[1][0], "軒裏");
  // Chosen: the walls' and eaves' construction with the state of stage 10.
  ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_shielded"}, {"roof", "r_noncomb"}, {"source", "仕様書"}});
  t = table();
  EXPECT_EQ(t.rows[0][6], "参考値内");
  EXPECT_EQ(t.rows[0][3], "防火構造");
  EXPECT_NE(t.rows[0][7].find("告示1359号"), std::string::npos) << t.rows[0][7];
  // The option's words once, in the notes (the cells stay short: one sheet wide).
  EXPECT_TRUE(std::any_of(t.notes.begin(), t.notes.end(), [](const std::string& n) {
    return n.rfind("外壁の仕様　", 0) == 0 && n.find("サイディング") != std::string::npos;
  }));
  EXPECT_EQ(t.rows[1][6], "参考値内");
  EXPECT_NE(t.rows[1][7].find("第2 の除外"), std::string::npos) << t.rows[1][7];
  ok("set_fire_envelope", {{"wall", "w_1362"}, {"source", "仕様書"}});
  EXPECT_EQ(table().rows[0][6], "規定外");
  EXPECT_NE(table().rows[0][7].find("防火構造が要る"), std::string::npos);
  // Stage 10's row says where to read them together.
  bool told = false;
  for (const auto& c : sbr::doc::permitElevationChecks(m.document()))
    if (c.item == "延焼ライン・外壁開口部") told = c.details.find(std::string("「") + kSheetTitle + "」") != std::string::npos;
  EXPECT_TRUE(told);
  // The set's sheet has that name.
  // No zone asking for the walls: the openings' table as it was.
  ASSERT_TRUE(m.setProjectOutline({{"fire_zone", "none"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  t = table();
  EXPECT_EQ(t.title, "外壁開口部の延焼確認");
  EXPECT_EQ(t.headers[0], "符号");
  EXPECT_TRUE(std::none_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r[0] == "外壁" || r[0] == "軒裏"; }));
}

namespace {
// A two-storey house: 1F one LDK with a gas stove, 2F one bedroom, a straight stair between them (as test_rules_fire).
struct Alarms : Smallfix4 {
  std::string ldk, bedroom, stair, stove;
  std::string device(const char* kind, double x, double y, double z) {
    const auto id = m.placeDevice(kind, gp_Pnt(x, y, z), std::nullopt, "");
    EXPECT_TRUE(id) << id.error();
    return id ? *id : std::string();
  }
  void house() {
    ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ASSERT_TRUE(m.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
    for (double base : {0.0, 3000.0})
      ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                         {"base", base}});
    ldk = ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}})["id"];
    bedroom = ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}})["id"];
    stair = ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}})["id"];
    const auto made = m.placeDevice("cooking_appliance", gp_Pnt(2000, 1000, 850), std::nullopt, "ガスこんろ");
    ASSERT_TRUE(made);
    stove = *made;
  }
};
}  // namespace

// The exemption (横浜市火災予防条例 第35条の5): given on the stair and the kitchen, they are told as exempted and not
// short, the row stays 要確認 with the ordinance's words; refused inputs change nothing; one undo; taken away again.
TEST_F(Alarms, TheExemptionIsGivenOnRoomsAndStairsAndNeverAPass) {
  house();
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
  device("smoke_detector", 3000, 3000, 5700);  // the bedroom only
  auto c = sbr::doc::homeFireAlarmCheck(m.document());
  EXPECT_EQ(c.state, "要確認");
  EXPECT_EQ(c.targets.size(), 2u);  // the stair's top and the kitchen
  EXPECT_NE(c.details.find("プロパティの「警報器の免除」"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("第35条の5"), std::string::npos) << c.details;
  EXPECT_EQ(c.details.find("免除は見ていません"), std::string::npos);
  // Refused: an unknown equipment, a wall, a source alone. Nothing changed.
  const auto steps = m.history().undoCount();
  EXPECT_FALSE(call("set_home_fire_alarm_exemption", {{"ids", {stair}}, {"equipment", "fire_hose"}})["ok"]);
  EXPECT_FALSE(call("set_home_fire_alarm_exemption", {{"ids", {stove}}, {"equipment", "sprinkler"}})["ok"]);
  EXPECT_FALSE(call("set_home_fire_alarm_exemption", {{"ids", {stair}}, {"equipment", ""}, {"source", "図"}})["ok"]);
  EXPECT_EQ(m.history().undoCount(), steps);
  // Given on the stair and the kitchen in one step.
  ok("set_home_fire_alarm_exemption", {{"ids", {stair, ldk}}, {"equipment", "sprinkler"}, {"source", "スプリンクラー設備図 S-01"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  c = sbr::doc::homeFireAlarmCheck(m.document());
  EXPECT_EQ(c.state, "要確認");  // the effective range is not in the model
  EXPECT_TRUE(c.targets.empty()) << c.details;
  EXPECT_NE(c.details.find("免除を入れた所 2 か所"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("スプリンクラー設備（所定の閉鎖型ヘッド）"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("スプリンクラー設備図 S-01"), std::string::npos);
  // The read-back.
  const json read = ok("home_fire_alarms");
  int exempted = 0;
  for (const auto& p : read.at("places"))
    if (p.at("exemption") == "sprinkler") {
      ++exempted;
      EXPECT_EQ(p.at("state"), "免除（入力）");
      EXPECT_EQ(p.at("exemption_source"), "スプリンクラー設備図 S-01");
    }
  EXPECT_EQ(exempted, 2);
  EXPECT_NE(read.at("exemption_rule").get<std::string>().find("第35条の5"), std::string::npos);
  EXPECT_EQ(read.at("exemption_codes").size(), sbr::doc::homeFireAlarmExemptionCodes().size());
  // Equipment the ordinance does not name: told to read the ordinance.
  ok("set_home_fire_alarm_exemption", {{"ids", {stair}}, {"equipment", "other"}});
  bool other = false;
  for (const auto& p : sbr::doc::homeFireAlarms(m.document()).places)
    if (p.target == stair) other = p.note.find("名前がありません") != std::string::npos;
  EXPECT_TRUE(other);
  // A region whose data holds no exemption text (千葉市): the conditions are read in the ordinance.
  ok("set_project_outline", {{"items", {{"region", "jp-12100"}}}});
  c = sbr::doc::homeFireAlarmCheck(m.document());
  EXPECT_NE(c.details.find("免除の本文は地域のデータにありません"), std::string::npos) << c.details;
  // Undone and taken away.
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
  ok("set_home_fire_alarm_exemption", {{"ids", {stair, ldk}}, {"equipment", ""}});
  c = sbr::doc::homeFireAlarmCheck(m.document());
  EXPECT_EQ(c.targets.size(), 2u);
  EXPECT_EQ(c.details.find("免除を入れた所"), std::string::npos);
}

// No detector at all, every place exempted: asked about (要確認), not 未入力.
TEST_F(Alarms, EveryPlaceExemptedWithoutDetectorsIsAskedAbout) {
  house();
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
  ok("set_home_fire_alarm_exemption", {{"ids", {stair, ldk, bedroom}}, {"equipment", "auto_fire_alarm"}, {"source", "自動火災報知設備図"}});
  const auto c = sbr::doc::homeFireAlarmCheck(m.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
}

// The plan's legend names the region's fire prevention ordinance on the detectors' rows.
TEST_F(Alarms, ThePlansLegendNamesTheOrdinance) {
  house();
  device("smoke_detector", 3000, 3000, 5700);
  const auto legend = [&] {
    auto view = sbr::draw::planView(3000 + 1100);
    view.depth = 1500;
    const auto made = sbr::draw::makeView(m.document(), view);
    EXPECT_TRUE(made);
    sbr::draw::SheetSpec spec;
    spec.scale = 100;
    spec.paper = "A3";
    const auto sheet = sbr::draw::layoutSheet(*made, spec);
    EXPECT_TRUE(sheet);
    // lane drawcheck: a long legend row is written on two lines, the second right under the first: read as one row
    const auto opened = [](const std::string& t) {
      int depth = 0;
      for (std::size_t k = 0; k < t.size(); ++k) {
        if (t.compare(k, 3, "（") == 0) ++depth;
        if (t.compare(k, 3, "）") == 0) --depth;
      }
      return depth > 0;
    };
    std::string out;
    for (const auto& i : sheet->items)
      if (i.text.find("住宅用防災機器（煙式感知器）") == 0 && !i.points.empty()) {
        out = i.text;
        for (const auto& j : sheet->items)
          if (&j != &i && j.kind == sbr::draw::Item::Kind::Text && !j.points.empty() &&
              std::abs(j.points[0].X() - i.points[0].X()) < 1e-6 && std::abs(i.points[0].Y() - j.points[0].Y() - 5.0 * sheet->scale) < 1e-6 &&
              opened(out))  // broken in its brackets: the next line goes on
            out += j.text;
      }
    return out;
  };
  ok("set_project_outline", {{"items", {{"region", "none"}}}});
  EXPECT_EQ(legend(), "住宅用防災機器（煙式感知器）");
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
  EXPECT_EQ(legend(), "住宅用防災機器（煙式感知器）（横浜市火災予防条例 第35条の3）");
}
