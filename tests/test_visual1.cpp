// Lane visual1 (docs/lanes/visual1.md, docs/406 その 20): the colours laid over the model (overlay), from the results
// the app already has. A 2-storey frame of 4 × 2 bays, with the roof framed as 和小屋 and as 登り梁.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <set>

#include <Bnd_Box.hxx>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Overlays.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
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
    json inputs = {{"x_bays", 4}, {"y_bays", 2}};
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
    EXPECT_EQ(walls.guide, "余裕の目安（合格とは言わない）");
    EXPECT_NE(walls.thresholds.find("0.90"), std::string::npos);
    ASSERT_EQ(walls.legend.size(), 4u);
    EXPECT_EQ(walls.legend[0].rgb, (std::array<int, 3>{250, 250, 250}));  // 余裕あり＝白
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
      EXPECT_EQ(i.group.rfind("段階", 0), 0u);
      targeted |= !i.targets.empty();
    }
    EXPECT_FALSE(permit.items.empty());
    EXPECT_TRUE(targeted);
    // Read only, through the AI's tool too.
    const json r = call("overlay", {{"kind", "columns"}, {"low_from", 0.8}});
    EXPECT_EQ(r["items"].size(), columns.items.size());
    EXPECT_EQ(r["guide"], "余裕の目安（合格とは言わない）");
    EXPECT_EQ(r["legend"][1]["rgb"], json::array({245, 200, 40}));  // 少ない＝黄
    call("overlay", {{"kind", "other"}}, false);
    EXPECT_EQ(m.history().revision(), revision);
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
}
