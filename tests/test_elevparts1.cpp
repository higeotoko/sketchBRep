// Lane elevparts1 (docs/lanes/elevparts1.md): what is on the outer walls, on the construction set's elevations alone; the sleeves
// through the foundation; the tops of what is laid on the ground.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkHeights.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
struct ElevParts1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string foundation;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void frame(json inputs) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs["frame"] = f.at("frame");
    foundation = ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  double top() {
    for (const Object& o : m.document().objects())
      if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) return json::parse(it->second).at("top_z").get<double>();
    return 0;
  }
  std::string pipe(const char* system, json points, json more = json::object()) {
    json a{{"system", system}, {"points", points}};
    a.update(more);
    return ok("set_pipe_run", a).value("id", std::string());
  }
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("place_openings", {{"at", {1800, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 1200}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}});
  }
  draw::View elevation(int side, bool parts) {
    draw::ViewSpec spec = draw::elevationView(m.document(), side);
    spec.paperScale = 100;
    spec.heightDims = true;  // as the drawing set: the marks of the elevation come with its heights
    spec.outerParts = parts;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    return v ? *v : draw::View{};
  }
  static std::string all(const draw::View& v) {
    std::string s;
    for (const auto& i : v.items) s += i.text + "\n";
    for (const auto& b : v.bracingMarks) s += b.text + "\n";
    for (const auto& n : v.calculationNotes) s += n + "\n";
    return s;
  }
};
}  // namespace

// Each on the wall it is on, at its input's place; the size only where one is given; nothing on the other sets' elevation.
TEST_F(ElevParts1, WhatIsOnTheOuterWallsIsDrawnAndNamed) {
  house();
  const auto place = [&](const char* kind, json at, json more = json::object()) {
    json a{{"kind", kind}, {"position", at}};
    a.update(more);
    return ok("place_device", a);
  };
  place("supply_vent", {4000, 60, 2100}, {{"airflow", {0, 1}}});
  place("exhaust_fan", {5200, 60, 2100}, {{"airflow", {0, -1}}, {"note", "100φ"}});
  place("water_heater", {3200, -250, -600});
  place("ac_outdoor", {5000, -300, -600});
  place("power_meter", {6000, -80, 1200});
  const std::string plain = all(elevation(0, false)), work = all(elevation(0, true)), north = all(elevation(2, true));
  for (const char* w : {"給気口", "（径 未入力）", "排気口", "φ100", "給湯器", "エアコンの室外機", "電力量計"}) {
    EXPECT_TRUE(has(work, w)) << w << "\n" << work;
    EXPECT_FALSE(has(plain, w)) << w;
    EXPECT_FALSE(has(north, w)) << w;
  }
  EXPECT_TRUE(has(work, "実寸ではありません"));
  // the hole at its own size, where the fan is
  const auto v = elevation(0, true);
  EXPECT_EQ(std::count_if(v.items.begin(), v.items.end(), [](const draw::Item& i) { return i.kind == draw::Item::Kind::Arc && std::abs(i.radius - 50.0) < 1e-6; }), 1);
  for (const auto& i : v.items)
    if (i.text == "給" || i.text == "湯") EXPECT_GE(i.height, 2.5);
}

// One far from every outer wall has no place on an elevation: told, not drawn.
TEST_F(ElevParts1, OneWithNoWallByItIsToldInANote) {
  house();
  ok("place_device", {{"kind", "water_meter"}, {"position", {3000, -4000, -600}}});
  const auto v = elevation(0, true);
  EXPECT_TRUE(has(all(v), "描いていない物：水道メーター")) << all(v);
  EXPECT_TRUE(std::none_of(v.bracingMarks.begin(), v.bracingMarks.end(), [](const auto& b) { return has(b.text, "水道メーター"); }));
}

// (Lane drawfix3: a drain is drawn with its fall, 1/50 about the stem: a level one has no height until its slope and its ます are given.)
TEST_F(ElevParts1, APipeThroughTheStemIsASleeveWithItsPlace) {
  frame({{"type", "strip"}});
  const double z = top() - 200;
  const std::string drain = pipe("drain", {{1365, -600, z - 12}, {1365, 900, z + 18}}, {{"size", "100φ"}});
  auto s = pipeSleeves(m.document());
  ASSERT_EQ(s.sleeves.size(), 1u);
  EXPECT_NEAR(s.sleeves[0].at.X(), 1365, 0.1);
  EXPECT_NEAR(s.sleeves[0].at.Y(), 0, 1.0);
  EXPECT_NEAR(s.sleeves[0].at.Z(), z, 0.1);
  EXPECT_EQ(s.sleeves[0].part, "立上り");
  EXPECT_TRUE(s.inside.empty());
  auto t = pipeSleeveTable(m.document());
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_EQ(t.rows[0][0], "S1");
  EXPECT_TRUE(has(t.rows[0][3], "+455")) << t.rows[0][3];
  EXPECT_EQ(t.rows[0][5], "−200");
  EXPECT_EQ(t.rows[0][6], "未入力");
  EXPECT_EQ(t.rows[0][7], "未入力");
  // the person's; kept when another key is changed; undone in one step
  ok("set_pipe_run", {{"id", drain}, {"sleeve", "150φ"}, {"sleeve_bars", "斜め 4-D13"}});
  ok("set_pipe_run", {{"id", drain}, {"place", "床下"}});
  t = pipeSleeveTable(m.document());
  EXPECT_EQ(t.rows[0][6], "150φ");
  EXPECT_EQ(t.rows[0][7], "斜め 4-D13");
  const json listed = ok("list_pipe_runs");
  EXPECT_EQ(listed.at("foundation").at("sleeves").at(0).at("sleeve"), "150φ");
  EXPECT_EQ(listed.at("runs").at(0).at("sleeve_bars"), "斜め 4-D13");
  EXPECT_FALSE(run("set_pipe_run", {{"id", drain}, {"sleeve", "150φ\n"}}).value("ok", true));
  ok("undo"), ok("undo");
  EXPECT_EQ(pipeSleeveTable(m.document()).rows[0][6], "未入力");
}

TEST_F(ElevParts1, PipesAtOnePlaceAreOneAndThoseInTheConcreteAreTold) {
  frame({{"type", "strip"}});
  const double z = top() - 200;
  pipe("drain", {{1365, -600, z - 12}, {1365, 900, z + 18}}, {{"size", "75φ"}});
  pipe("drain", {{1365, -900, z - 18}, {1365, 700, z + 14}}, {{"size", "100φ"}});
  auto s = pipeSleeves(m.document());
  ASSERT_EQ(s.sleeves.size(), 1u);
  EXPECT_EQ(s.sleeves[0].runs.size(), 2u);
  EXPECT_EQ(s.sleeves[0].pipes.size(), 2u);
  pipe("water", {{1375, -600, z}, {1375, 900, z}});
  s = pipeSleeves(m.document());
  ASSERT_EQ(s.sleeves.size(), 1u);
  EXPECT_TRUE(std::count(s.sleeves[0].close.begin(), s.sleeves[0].close.end(), "違う管が同じ所")) << pipeSleevesJson(m.document());
  // along the stem; and ending in it
  pipe("gas", {{500, 0, z}, {4000, 0, z}});
  s = pipeSleeves(m.document());
  EXPECT_FALSE(s.inside.empty());
  bool told = false;
  for (const SiteFit& f : siteFits(m.document())) told = told || (f.kind == "pipe_in_foundation" && f.workOnly && has(f.text, "ガス管"));
  EXPECT_TRUE(told);
  // the wires and the ducts are not sleeves of the foundation's
  const auto before = s.sleeves.size();
  pipe("power", {{2275, -600, z}, {2275, 900, z}});
  EXPECT_EQ(pipeSleeves(m.document()).sleeves.size(), before);
}

// What is near is named with how far, and never as a law's value.
TEST_F(ElevParts1, ASleeveByAColumnABoltOrAPassageIsNamed) {
  frame({{"type", "strip"}});
  const double z = top() - 100;
  double boltX = -1;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "anchor_bolt") {
      const auto b = m.document().worldBounds(o);
      const double x = (b.CornerMin().X() + b.CornerMax().X()) / 2, y = (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
      if (std::abs(y) < 60 && x > 300 && x < 5100) boltX = x;
    }
  ASSERT_GT(boltX, 0);
  pipe("drain", {{boltX + 60, -600, z - 12}, {boltX + 60, 900, z + 18}}, {{"size", "100φ"}});
  auto s = pipeSleeves(m.document());
  ASSERT_EQ(s.sleeves.size(), 1u);
  std::string words;
  for (const auto& w : s.sleeves[0].close) words += w + "|";
  EXPECT_TRUE(has(words, "アンカーボルト")) << words;
  pipe("water", {{910, -600, z}, {910, 700, z}}, {{"size", "20A"}});
  words.clear();
  for (const auto& p : pipeSleeves(m.document()).sleeves)
    if (std::abs(p.at.X() - 910) < 1)
      for (const auto& w : p.close) words += w + "|";
  EXPECT_TRUE(has(words, "柱の真下")) << words;
  bool notLaw = false;
  for (const SiteFit& f : siteFits(m.document())) notLaw = notLaw || (f.kind == "sleeve_near" && has(f.todo, "法令の値ではありません"));
  EXPECT_TRUE(notLaw);
}

// Up through a mat: a sleeve of the slab, no height of a level pipe.
TEST_F(ElevParts1, ARiserThroughTheMat) {
  frame({{"type", "mat"}});
  const double z = top();
  pipe("water", {{1820, 1500, z - 1200}, {1820, 1500, z}}, {{"size", "20A"}});
  const auto s = pipeSleeves(m.document());
  ASSERT_EQ(s.sleeves.size(), 1u);
  EXPECT_TRUE(s.sleeves[0].upright());
  EXPECT_TRUE(has(s.sleeves[0].part, "耐圧盤"));
  EXPECT_EQ(pipeSleeveTable(m.document()).rows[0][4], "縦に貫く");
}

// The plan has the numbers and the note, the tops and where they are measured from; the other sets' plan none of it.
TEST_F(ElevParts1, TheFoundationPlanSaysThem) {
  frame({{"type", "mat"}});
  const double z = top() - 150;
  pipe("drain", {{1365, -600, z - 12}, {1365, 900, z + 18}}, {{"size", "100φ"}});
  ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
  spec.paperScale = 50;
  for (const bool work : {false, true}) {
    spec.workInFull = work;
    const auto v = draw::makeView(m.document(), spec);
    ASSERT_TRUE(v) << (v ? "" : v.error());
    const std::string words = all(*v);
    EXPECT_EQ(has(words, "S1\n"), work) << words;
    EXPECT_EQ(has(words, "基礎を貫くスリーブ"), work);
    EXPECT_EQ(has(words, "上端の高さ（仕上げなし）：耐圧盤 GL"), work) << words;
  }
}

TEST_F(ElevParts1, TheTopsAreInTheListOfHeights) {
  const auto row = [&](const std::string& name) -> std::vector<std::string> {
    for (const auto& r : heightTable(m.document()).rows)
      if (r[0] == name) return r;
    return {};
  };
  frame({{"type", "strip"}, {"damp_proof_thickness", 60}, {"stem_height", 600}});
  ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  auto r = row("防湿コンクリートの上端");
  ASSERT_GE(r.size(), 3u);
  // The stem's foot and the 60 over it, from the GL (-600).
  const long at = std::lround(top() - 600 + 60 + 600);
  EXPECT_LT(at, 0);
  EXPECT_EQ(r[2], std::to_string(at));
  EXPECT_TRUE(row("耐圧盤の上端").empty());
}
