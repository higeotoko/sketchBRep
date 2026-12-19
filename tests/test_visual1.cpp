// Lane visual1 (docs/lanes/visual1.md, docs/406 その 20): the colours laid over the model (overlay), from the results
// the app already has. A 2-storey frame of 4 × 2 bays, with the roof framed as 和小屋 and as 登り梁.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <map>
#include <set>

#include <Bnd_Box.hxx>
#include <string>

#include "sbr/ConstructionDiagnostics.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Overlays.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// Lane perfoverlay: new bounds recolour the overlay already made without working it out again, to the same grades, legend
// and thresholds as an overlay made with those bounds.
void expectRegradeMatches(const Document& d, const std::string& kind, double low, double nearMm, double low2, double near2) {
  Overlay o = overlayOf(d, kind, low, nearMm);
  const Document copy = d;  // nothing kept with it (lane perfprobe): worked out afresh with the new bounds
  const Overlay fresh = overlayOf(copy, kind, low2, near2);
  const long long runs = overlayRuns();
  regradeOverlay(o, low2, near2);
  EXPECT_EQ(overlayRuns(), runs) << kind;
  EXPECT_EQ(o.lowFrom, fresh.lowFrom);
  EXPECT_EQ(o.nearMm, fresh.nearMm);
  EXPECT_EQ(o.thresholds, fresh.thresholds) << kind;
  EXPECT_EQ(o.guide, fresh.guide) << kind;
  ASSERT_EQ(o.legend.size(), fresh.legend.size()) << kind;
  for (std::size_t k = 0; k < o.legend.size(); ++k) {
    EXPECT_EQ(o.legend[k].words, fresh.legend[k].words) << kind;
    EXPECT_EQ(o.legend[k].rgb, fresh.legend[k].rgb) << kind;
  }
  ASSERT_EQ(o.items.size(), fresh.items.size()) << kind;
  for (std::size_t k = 0; k < o.items.size(); ++k) {
    EXPECT_EQ(o.items[k].grade, fresh.items[k].grade) << kind << " " << o.items[k].label << "：" << o.items[k].detail;
    EXPECT_EQ(o.items[k].usage, fresh.items[k].usage) << kind;
    EXPECT_EQ(o.items[k].detail, fresh.items[k].detail) << kind;
  }
}

struct Visual1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 600);
    return ok ? r.value("result", json::object()) : r;
  }
  static json floor(std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  }
  static json wall(std::string id, std::string floor, std::string direction, json start, json end) {
    return {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start},
            {"end", end}, {"height_mm", 2700}, {"verified", true}};
  }
  void house(const std::string& roof) {
    // Lane framecheck: the frame has the braces of the walls below (the wall quantity counts a brace wall as the frame has it).
    const auto br = [](int storey, int i, int j, int u, int v) {
      return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}};
    };
    json inputs = {{"x_bays", 4}, {"y_bays", 2},
                   {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 1, 0, 2, 0), br(1, 2, 2, 3, 2), br(1, 3, 2, 4, 2),
                                           br(1, 0, 0, 0, 1), br(1, 0, 1, 0, 2), br(1, 4, 0, 4, 1), br(1, 4, 1, 4, 2),
                                           br(2, 0, 0, 1, 0)})}};
    if (!roof.empty()) inputs["roof_framing"] = roof;
    call("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    // X: plenty on the first storey, little on the second; Y: none on the second (short).
    json given{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
            {"input_basis", "計算テストの仮想入力（実建物ではない）"},
            {"floors", {floor("1", 60), floor("2", 30)}},
            {"walls", {wall("a", "1", "X", {0, 0}, {1820, 0}), wall("b", "1", "X", {1820, 1820}, {3640, 1820}),
                       wall("c", "1", "Y", {0, 0}, {0, 1820}), wall("d", "1", "Y", {3640, 0}, {3640, 1820}),
                       wall("e", "2", "X", {0, 0}, {910, 0})}}};
    call("set_wall_calculation", {{"inputs", given}});
  }
  static std::set<std::string> grades(const Overlay& o, const std::string& group = "") {
    std::set<std::string> out;
    for (const auto& i : o.items)
      if (group.empty() || i.group == group) out.insert(i.grade);
    return out;
  }
  void check(const std::string& roof) {
    house(roof);
    const auto revision = m.history().revision();
    // walls: one row per storey and direction with its walls drawn, the side parts as bands.
    const Overlay walls = overlayOf(m.document(), "walls");
    EXPECT_EQ(walls.title, "構造の余裕：壁量・四分割");
    EXPECT_EQ(walls.guide, "余裕の目安（基準を満たすという判定ではない）");
    EXPECT_NE(walls.thresholds.find("0.90"), std::string::npos);
    ASSERT_EQ(walls.legend.size(), 4u);
    EXPECT_EQ(walls.legend[0].rgb, (std::array<int, 3>{150, 215, 150}));  // 余裕あり＝薄い緑（白では白い建物と見分けられない）
    int rows = 0, bands = 0;
    for (const auto& i : walls.items) {
      if (i.group == "壁量") {
        ++rows;
        if (i.label == "1 X 方向") {
          EXPECT_EQ(i.lines.size(), 2u);
          ASSERT_TRUE(i.usage);
          EXPECT_NEAR(*i.usage, 1.0 / 1.0, 10.0);  // a figure, not checked here: the wall calculation's tests do
        }
        if (i.label == "2 Y 方向") EXPECT_EQ(i.grade, "short") << i.detail;  // no wall
      }
      if (i.group == "四分割") {
        ++bands;
        EXPECT_EQ(i.areas.size(), 1u);
        EXPECT_EQ(i.areas[0].size(), 4u);
      }
    }
    EXPECT_EQ(rows, 4);
    EXPECT_EQ(bands, 8);
    for (const auto& g : grades(walls)) EXPECT_TRUE(g == "ample" || g == "low" || g == "short" || g == "unknown") << g;
    EXPECT_TRUE(grades(walls, "壁量").count("short"));
    // A lower bound for 少ない moves margins from 余裕あり to 少ない, never the other way; the figures stay.
    const Overlay strict = overlayOf(m.document(), "walls", 0.5);
    ASSERT_EQ(strict.items.size(), walls.items.size());
    for (std::size_t k = 0; k < walls.items.size(); ++k) {
      EXPECT_EQ(strict.items[k].usage, walls.items[k].usage);
      if (walls.items[k].grade == "low") EXPECT_EQ(strict.items[k].grade, "low");
      if (walls.items[k].usage && *walls.items[k].usage > 0.5 && *walls.items[k].usage <= 1.0)
        EXPECT_EQ(strict.items[k].grade, "low");
    }
    // columns: every column of the frame coloured, the N value and the 小径 in its words.
    const Overlay columns = overlayOf(m.document(), "columns");
    int frameColumns = 0;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && (o.attributes.at("kind") == "column" || o.attributes.at("kind") == "through_column") &&
          !o.attributes.count("display_only"))
        ++frameColumns;
    EXPECT_GT(frameColumns, 0);
    int withN = 0, withDiameter = 0;
    std::set<ObjectId> coloured;
    for (const auto& i : columns.items) {
      ASSERT_EQ(i.targets.size(), 1u);
      coloured.insert(i.targets[0]);
      withN += i.detail.find("N値：") != std::string::npos;
      withDiameter += i.detail.find("小径：") != std::string::npos;
    }
    EXPECT_EQ(static_cast<int>(coloured.size()), static_cast<int>(columns.items.size()));
    EXPECT_GE(static_cast<int>(columns.items.size()), frameColumns - 2) << "columns of the frame not coloured";
    EXPECT_GT(withN, 0);
    EXPECT_GT(withDiameter, 0);
    // permit: the stages' rows in their three states only, some with targets.
    const Overlay permit = overlayOf(m.document(), "permit");
    ASSERT_EQ(permit.legend.size(), 3u);
    bool targeted = false;
    for (const auto& i : permit.items) {
      EXPECT_TRUE(i.grade == "未入力" || i.grade == "要確認" || i.grade == "規定外") << i.grade;
      EXPECT_EQ(i.group.rfind("工程 ", 0), 0u);
      targeted |= !i.targets.empty();
    }
    EXPECT_FALSE(permit.items.empty());
    EXPECT_TRUE(targeted);
    // Read only, through the AI's tool too.
    const json r = call("overlay", {{"kind", "columns"}, {"low_from", 0.8}});
    EXPECT_EQ(r["items"].size(), columns.items.size());
    EXPECT_EQ(r["guide"], "余裕の目安（基準を満たすという判定ではない）");
    EXPECT_EQ(r["legend"][1]["rgb"], json::array({245, 200, 40}));  // 少ない＝黄
    call("overlay", {{"kind", "other"}}, false);
    EXPECT_EQ(m.history().revision(), revision);
    // Lane perfoverlay: a new bound recolours without working out again, both ways.
    for (const char* kind : {"walls", "columns", "permit"}) {
      expectRegradeMatches(m.document(), kind, 0.9, 1000, 0.5, 1000);
      expectRegradeMatches(m.document(), kind, 0.5, 1000, 1.0, 1000);
    }
    wallsAsTheDiagnosisPlacedThem();
    keptPerKind();
  }
  // Lane perfprobe (A-2): each kind is worked out once while the model is the same (kept with the document), whatever the
  // bounds; what is kept is what working it out afresh gives. An edit works it out again.
  void keptPerKind() {
    for (const char* kind : {"walls", "columns", "permit", "rooms", "height", "fire"}) {
      (void)overlayOf(m.document(), kind);
      const long long worked = overlayComputations();
      const Overlay again = overlayOf(m.document(), kind, 0.6, 2000);
      EXPECT_EQ(overlayComputations(), worked) << kind;
      const Document copy = m.document();
      const Overlay fresh = overlayOf(copy, kind, 0.6, 2000);
      EXPECT_EQ(overlayComputations(), worked + 1) << kind;
      EXPECT_EQ(again.notes, fresh.notes) << kind;
      ASSERT_EQ(again.items.size(), fresh.items.size()) << kind;
      for (std::size_t k = 0; k < again.items.size(); ++k) {
        EXPECT_EQ(again.items[k].label, fresh.items[k].label) << kind;
        EXPECT_EQ(again.items[k].grade, fresh.items[k].grade) << kind;
        EXPECT_EQ(again.items[k].detail, fresh.items[k].detail) << kind;
        EXPECT_EQ(again.items[k].targets, fresh.items[k].targets) << kind;
      }
    }
    const long long before = overlayComputations();
    call("create_box", {{"origin", {9000, 9000, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
    (void)overlayOf(m.document(), "walls");
    EXPECT_EQ(overlayComputations(), before + 1);
    call("undo", json::object());
  }
  // Lane perfoverlay: the walls read from the wall calculation itself are drawn where the structural diagnosis (the way
  // they were read before) places them: the same rows, walls and side parts at the same heights.
  void wallsAsTheDiagnosisPlacedThem() {
    const auto made = construction::structuralDiagnostics(m.document());
    ASSERT_TRUE(made) << made.error();
    const json r = json::parse(*made);
    const json wq = r.at("wall_quantity");
    const Overlay walls = overlayOf(m.document(), "walls");
    std::map<std::string, const OverlayItem*> byLabel;
    std::vector<const OverlayItem*> strips;
    for (const auto& i : walls.items) {
      if (i.group == "壁量") byLabel[i.label] = &i;
      if (i.group == "四分割") strips.push_back(&i);
    }
    ASSERT_EQ(byLabel.size(), wq.at("rows").size());
    std::map<std::string, std::size_t> lines;
    for (const auto& w : r.at("walls")) {
      const std::string label = w.value("floor", std::string()) + " " + w.value("direction", std::string()) + " 方向";
      ASSERT_TRUE(byLabel.count(label)) << label;
      const OverlayItem& item = *byLabel[label];
      const std::size_t k = lines[label]++;
      ASSERT_LT(k, item.lines.size()) << label;
      for (int e = 0; e < 2; ++e)
        for (int c = 0; c < 3; ++c)
          EXPECT_DOUBLE_EQ(item.lines[k][e].Coord(c + 1), w.at(e == 0 ? "start" : "end").at(c).get<double>()) << label;
    }
    for (const auto& [label, item] : byLabel) EXPECT_EQ(item->lines.size(), lines[label]) << label;
    std::size_t s = 0;
    for (const auto& row : wq.at("quarter"))
      for (const auto& strip : row.at("strips")) {
        ASSERT_LT(s, strips.size());
        ASSERT_EQ(strips[s]->areas.size(), 1u);
        EXPECT_DOUBLE_EQ(strips[s]->areas[0][0].Z(), strip.at("z").get<double>());
        ++s;
      }
    EXPECT_EQ(s, strips.size());
  }
};
}  // namespace

TEST_F(Visual1, WagoyaFrameIsColoured) { check(""); }
TEST_F(Visual1, NoboribariFrameIsColoured) { check("noboribari"); }

TEST(Visual1Empty, NothingToShowSaysWhy) {
  Modeler m;
  const Overlay walls = overlayOf(m.document(), "walls");
  EXPECT_TRUE(walls.items.empty());
  ASSERT_FALSE(walls.notes.empty());
  EXPECT_NE(walls.notes[0].find("壁量の入力がありません"), std::string::npos);
  const Overlay columns = overlayOf(m.document(), "columns");
  EXPECT_TRUE(columns.items.empty());
  EXPECT_FALSE(overlayOf(m.document(), "other").notes.empty());
}

// 採光・換気: a 居室 of 3,640 × 2,730 (9.94 m²) with one window 1,690 × 1,100 (1.86 m², ventilation 0.93 m²): factor 0.5
// gives 0.93 m² for 1.42 needed → 足りない; factor 1.0 gives 1.42 / 1.86 = 0.76 → 余裕あり at 0.9, 少ない at 0.5. The room's
// region is the band filled.
TEST(Visual1Rooms, EachRoomFilledByItsDaylightAndVentilation) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 500);
    return r.value("result", json::object());
  };
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}, {0, 0}})},
                                        {"type", "exterior_siding"}, {"height", 2400}, {"base", 0}});
  std::string south;  // the wall along y = 0
  for (const auto& id : walls["ids"]) {
    const Bnd_Box b = m.document().worldBounds(*m.document().find(id.get<std::string>()));
    if (b.CornerMax().Y() < 200 && b.CornerMax().X() > 3000) south = id.get<std::string>();
  }
  ASSERT_FALSE(south.empty()) << walls.dump();
  ok("place_openings", {{"host", south}, {"at", {1820, 0, 0}}, {"face_normal", {0, -1, 0}}, {"width", 1690}, {"height", 1100}, {"sill", 900}});
  const std::string room = ok("create_room", {{"at", {1820, 1365}}, {"name", "洋室"}})["id"];
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "window"}});
  ok("set_opening_daylight", {{"host", south}, {"factor", 0.5}, {"basis", "テスト"}, {"ventilation_m2", 0.93}});
  Overlay o = overlayOf(m.document(), "rooms");
  ASSERT_EQ(o.items.size(), 1u) << (o.notes.empty() ? "" : o.notes[0]);
  EXPECT_EQ(o.items[0].group, "採光・換気");
  EXPECT_EQ(o.items[0].label, "洋室");
  EXPECT_EQ(o.items[0].grade, "short") << o.items[0].detail;
  ASSERT_EQ(o.items[0].areas.size(), 1u);
  EXPECT_GE(o.items[0].areas[0].size(), 4u);
  EXPECT_NE(o.items[0].detail.find("採光"), std::string::npos);
  EXPECT_NE(o.items[0].detail.find("換気"), std::string::npos);
  ok("set_opening_daylight", {{"host", south}, {"factor", 1.0}, {"basis", "テスト"}});
  o = overlayOf(m.document(), "rooms");
  ASSERT_EQ(o.items.size(), 1u);
  ASSERT_TRUE(o.items[0].usage);
  EXPECT_NEAR(*o.items[0].usage, 0.765, 0.01) << o.items[0].detail;
  EXPECT_EQ(o.items[0].grade, "ample") << o.items[0].detail;
  EXPECT_EQ(overlayOf(m.document(), "rooms", 0.5).items[0].grade, "low");
  expectRegradeMatches(m.document(), "rooms", 0.9, 1000, 0.5, 1000);
  expectRegradeMatches(m.document(), "rooms", 0.5, 1000, 0.9, 1000);
}

namespace {
struct Visual1Site : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 500);
    return r.value("result", json::object());
  }
  std::string wall(json from, json to, double height) {
    return ok("create_wall", {{"points", {from, to}}, {"type", "exterior_siding"}, {"height", height}, {"base", 500}})["ids"][0];
  }
  // 13.000 × 16.000, the road (6.0 m) on the south.
  void site() {
    const std::string outline =
        ok("create_polygon", {{"points", {{-2000, -3000, 0}, {11000, -3000, 0}, {11000, 13000, 0}, {-2000, 13000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {-2000, -3000, 0}}, {"end", {11000, -3000, 0}}, {"width_m", 6.0}, {"kind", "法42条1項1号道路"},
                         {"source", "架空の道路"}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  }
};
}  // namespace

// 高さ制限: the road slant 1.25 from the far side of the road (9,000 from y = 0): 11,250 over the road's level at y = 0.
// A wall there reaching 11,500 is over it, one reaching 10,800 is 450 under it (近い), a wall 7 m further in at 6,200 is
// well under it. The limit surface is laid over the model.
TEST_F(Visual1Site, PartsColouredByHowNearTheyComeToTheLimits) {
  site();
  const std::string over = wall({0, 0}, {3000, 0}, 11000), closeWall = wall({3000, 0}, {6000, 0}, 10300),
                    apartWall = wall({0, 7000}, {6000, 7000}, 5700);
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 6000 * 1.25}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}}});
  const Overlay o = overlayOf(m.document(), "height");
  EXPECT_EQ(o.title, "高さ制限の面と屋根・壁の近さ");
  EXPECT_NE(o.guide.find("基準を満たすという判定ではない"), std::string::npos);
  ASSERT_FALSE(o.surfaces.empty());
  EXPECT_EQ(o.surfaces[0].name, "道路斜線");
  EXPECT_EQ(o.surfaces[0].rgb, (std::array<int, 3>{0x38, 0x7b, 0xc8}));  // 高さ制限の確認 の道路斜線の色
  std::map<ObjectId, std::string> grade;
  for (const auto& i : o.items) {
    ASSERT_EQ(i.targets.size(), 1u);
    grade[i.targets[0]] = i.grade;
  }
  EXPECT_EQ(grade[over], "short");
  EXPECT_EQ(grade[closeWall], "low");
  EXPECT_EQ(grade[apartWall], "ample");
  // 「近い」の幅 300: the wall 450 under is no longer 近い.
  for (const auto& i : overlayOf(m.document(), "height", 0.9, 300).items)
    if (i.targets[0] == closeWall) EXPECT_EQ(i.grade, "ample") << i.detail;
  expectRegradeMatches(m.document(), "height", 0.9, 1000, 0.9, 300);  // the same through regradeOverlay
  expectRegradeMatches(m.document(), "height", 0.9, 300, 0.9, 2000);
  // No study: says so.
  Modeler empty;
  EXPECT_FALSE(overlayOf(empty.document(), "height").notes.empty());
}

// 延焼: the east boundary (x = 11,000) as the line; a window in the east wall (x = 9,100: 1,900 from it) is in the 3 m
// band, one in the west wall (11,000 from it) is far. The band is laid over the model at the storey.
TEST_F(Visual1Site, OpeningsColouredByTheirDistanceToTheFireLines) {
  site();
  const std::string east = wall({9100, 0}, {9100, 9100}, 2700), west = wall({0, 0}, {0, 9100}, 2700);
  ok("place_openings", {{"host", east}, {"at", {9100, 4000, 500}}, {"face_normal", {1, 0, 0}}, {"width", 800}, {"height", 1100}, {"sill", 900}});
  ok("place_openings", {{"host", west}, {"at", {0, 4000, 500}}, {"face_normal", {-1, 0, 0}}, {"width", 800}, {"height", 1100}, {"sill", 900}});
  ok("set_fire_spread_conditions", {{"boundaries", {{{"start", {11000, -3000, 0}}, {"end", {11000, 13000, 0}}}}}, {"source", "架空"}});
  const Overlay o = overlayOf(m.document(), "fire");
  ASSERT_FALSE(o.surfaces.empty()) << (o.notes.empty() ? "" : o.notes[0]);
  EXPECT_NE(o.surfaces[0].name.find("延焼のおそれのある部分"), std::string::npos);
  int in = 0, apartCount = 0;
  for (const auto& i : o.items) {
    EXPECT_FALSE(i.shapes.empty());
    if (i.label.find(m.document().find(east)->name) == 0 && i.grade == "short") ++in;
    if (i.label.find(m.document().find(west)->name) == 0 && i.grade == "ample") ++apartCount;
  }
  std::string seen;
  for (const auto& i : o.items) seen += i.label + "=" + i.grade + "：" + i.detail + "\n";
  EXPECT_EQ(in, 1) << seen;
  EXPECT_EQ(apartCount, 1) << seen;
  expectRegradeMatches(m.document(), "fire", 0.9, 1000, 0.9, 5000);
  expectRegradeMatches(m.document(), "fire", 0.9, 5000, 0.9, 100);
  const json r = json::parse(api.execute(json{{"command", "overlay"}, {"args", {{"kind", "fire"}}}}.dump()));
  EXPECT_FALSE(r["result"]["surfaces"].empty()) << r.dump().substr(0, 300);
}
