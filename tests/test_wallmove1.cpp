// Lane wallmove1 (docs/lanes/wallmove1.md): a bearing wall whose drawn wall was moved, deleted, made shorter, turned or given a window
// is not counted where it was, and says where; fit_bearing_walls puts it in on the wall as it is now, in one step. Every size here is
// the test's own; the example houses as they are given out.
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/BearingWall.h"
#include "sbr/WallSupport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct WallMove1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string inner;  // the inner wall, on Y3 from X1 to X5
  double fl1 = 0, fl2 = 0;
  json run(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  // 6 x 4 bays, two storeys, the outline walls of the first, one inner wall, and the calculation.
  void house() {
    ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level("1FL"), fl2 = level("2FL");
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    inner = ok("create_wall", {{"points", json::array({{0, 2 * M}, {4 * M, 2 * M}})}, {"thickness", 130}, {"align", "center"}, {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
    const auto floor = [](const char* id) {
      return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12},
                  {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    };
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                            {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", {floor("1"), floor("2")}},
                                            {"walls", json::array()}}}});
  }
  std::string add(const char* from, const char* to, const char* kind = "brace_45x90", int storey = 1) {
    const json r = ok("add_bearing_wall", {{"from", from}, {"to", to}, {"storey", storey}, {"kind", kind}, {"verified", true}, {"preview", false},
                                           {"expected_revision", m.history().revision()}});
    EXPECT_EQ(r.value("status", std::string()), "ok") << r.dump().substr(0, 1500);
    return r.value("id", std::string());
  }
  json quantity() { return ok("check_wall_quantity"); }
  json wall(const std::string& id) {
    const json all = quantity();
    for (const auto& w : all.at("walls"))
      if (w.at("id") == id) return w;
    return json::object();
  }
  double counted(const char* floor, const char* direction) {
    const json all = quantity();
    for (const auto& r : all.at("rows"))
      if (r.at("floor") == floor && r.at("direction") == direction) return r.at("known_existing_m");
    return -1;
  }
  json fit(json args = json::object()) {
    const json seen = ok("fit_bearing_walls", args);
    EXPECT_EQ(seen.value("status", std::string()), "ok") << seen.dump().substr(0, 2000);
    args["preview"] = false;
    args["expected_revision"] = seen.at("revision");
    return ok("fit_bearing_walls", args);
  }
  std::vector<const Object*> parts(const std::string& kind) const {
    std::vector<const Object*> out;
    for (const Object& o : m.document().objects())
      if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == kind) out.push_back(&o);
    return out;
  }
  // How many of a kind have their middle on y (along X), in the first storey, from a to b.
  int on(const std::string& kind, double y, double a, double b) const {
    int n = 0;
    for (const auto* o : parts(kind)) {
      const Bnd_Box box = m.document().worldBounds(*o);
      double x0, y0, z0, x1, y1, z1;
      box.Get(x0, y0, z0, x1, y1, z1);
      if (std::abs((y0 + y1) / 2 - y) < 40 && x0 > a - 130 && x1 < b + 130 && z0 < fl2 - 500) ++n;
    }
    return n;
  }
};
}  // namespace

TEST_F(WallMove1, AWallMovedIsNotCountedWhereItWas) {
  house();
  const std::string id = add("X2/Y3", "X3/Y3");
  ASSERT_FALSE(HasFailure());
  EXPECT_TRUE(wall(id).at("reasons").empty()) << wall(id).dump();
  EXPECT_FALSE(quantity().contains("walls_off"));
  const double before = counted("1", "X");
  EXPECT_GT(before, 0);

  ok("move", {{"ids", {inner}}, {"vector", {0, 455, 0}}});
  const json now = quantity();
  ASSERT_EQ(now.value("walls_off", json::array()).size(), 1u) << now.dump().substr(0, 2000);
  const json off = now.at("walls_off")[0];
  EXPECT_EQ(off.at("id"), id);
  EXPECT_EQ(off.at("kind"), "no_wall");
  EXPECT_TRUE(has(off.at("text"), "X2〜X3・Y3")) << off.dump();
  EXPECT_TRUE(has(off.at("text"), "455 mm")) << off.dump();
  EXPECT_NEAR(counted("1", "X"), 0, 1e-9);
  // Said by the others too.
  EXPECT_TRUE(has(ok("permit_checks", json::object()).dump(), "描いた壁と合わない耐力壁"));
  // One step back: as it was.
  ASSERT_TRUE(m.undo());
  EXPECT_FALSE(quantity().contains("walls_off"));
  EXPECT_NEAR(counted("1", "X"), before, 1e-9);
}

TEST_F(WallMove1, DeletedTurnedShorterAndAWindow) {
  house();
  const std::string brace = add("X2/Y3", "X3/Y3"), board = add("X4/Y3", "X5/Y3", "plywood_n50_150");
  ASSERT_FALSE(HasFailure());
  ASSERT_TRUE(wall(board).at("reasons").empty()) << wall(board).dump();
  const auto off = [&] {
    std::vector<std::string> out;
    const json all = quantity().value("walls_off", json::array());
    for (const auto& w : all) out.push_back(w.at("id"));
    std::sort(out.begin(), out.end());
    return out;
  };
  std::vector<std::string> both{brace, board};
  std::sort(both.begin(), both.end());
  EXPECT_TRUE(off().empty());
  ok("delete", {{"ids", {inner}}});
  EXPECT_EQ(off(), both);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(off().empty());
  ok("rotate", {{"ids", {inner}}, {"axis_origin", {2 * M, 2 * M, 0}}, {"angle", 90}});
  EXPECT_EQ(off(), both);
  ASSERT_TRUE(m.undo());
  // Shorter: X1 to X3 and a half is left.
  ok("stretch", {{"ids", {inner}}, {"region", {{"min", {3.7 * M, 1.5 * M, fl1 - 100}}, {"max", {4.5 * M, 2.5 * M, fl2 + 100}}}}, {"vector", {-1.5 * M, 0, 0}}});
  EXPECT_EQ(off(), std::vector<std::string>{board});
  ASSERT_TRUE(m.undo());
  ok("place_openings", {{"host", inner}, {"face_normal", {0, -1, 0}}, {"at", {3.5 * M, 2 * M, fl1 + 1200}}, {"width", 600}, {"height", 600}, {"sill", 900}});
  EXPECT_EQ(off(), std::vector<std::string>{board});
  EXPECT_EQ(quantity().at("walls_off")[0].at("kind"), "opening");
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(off().empty());
}

TEST_F(WallMove1, FitPutsTheBraceOnTheWallInOneStep) {
  house();
  const std::string id = add("X2/Y3", "X3/Y3");
  ASSERT_FALSE(HasFailure());
  const double before = counted("1", "X");
  EXPECT_EQ(on("brace", 2 * M, M, 2 * M), 1);
  // A part put right by hand elsewhere stays as it is.
  const Object* beam = nullptr;
  for (const auto* o : parts("floor_beam")) beam = beam ? beam : o;
  ASSERT_NE(beam, nullptr);
  const std::string kept = beam->id;
  ok("move", {{"ids", {kept}}, {"vector", {0, 0, -7}}});
  const auto low = [&] { double a[6]; m.document().worldBounds(*m.document().find(kept)).Get(a[0], a[1], a[2], a[3], a[4], a[5]); return a[2]; };
  const double hand = low();

  for (const double by : {455.0, 910.0}) {
    SCOPED_TRACE(by);
    ok("move", {{"ids", {inner}}, {"vector", {0, by, 0}}});
    const json seen = ok("fit_bearing_walls");  // the preview changes nothing
    EXPECT_EQ(on("brace", 2 * M, M, 2 * M), 1);
    ASSERT_EQ(seen.at("items").size(), 1u);
    // 455: no wall is left on Y3, so the line goes with the wall; 910: onto Y4.
    EXPECT_EQ(seen.at("items")[0].at("action"), by < 900 ? "move_line" : "move") << seen.at("items").dump();
    const auto steps = m.history().revision();
    const json done = fit();
    EXPECT_EQ(done.at("status"), "ok") << done.dump().substr(0, 1500);
    EXPECT_GT(m.history().revision(), steps);
    EXPECT_FALSE(quantity().contains("walls_off")) << quantity().at("walls_off").dump();
    EXPECT_NEAR(counted("1", "X"), before, 1e-9);
    EXPECT_EQ(on("brace", 2 * M, M, 2 * M), 0);
    EXPECT_EQ(on("brace", 2 * M + by, M, 2 * M), 1);
    ASSERT_NE(m.document().find(kept), nullptr);
    EXPECT_NEAR(low(), hand, 1e-6);
    EXPECT_EQ(ok("fit_bearing_walls").at("status"), "nothing");
    ASSERT_TRUE(m.undo());  // one step
    EXPECT_EQ(on("brace", 2 * M, M, 2 * M), 1);
    EXPECT_EQ(quantity().at("walls_off").size(), 1u);
    ASSERT_TRUE(m.undo());
    EXPECT_FALSE(quantity().contains("walls_off"));
  }
}

TEST_F(WallMove1, AWallGoneTakesItsBraceOutOnlyWhenAsked) {
  house();
  add("X2/Y3", "X3/Y3");
  ASSERT_FALSE(HasFailure());
  ok("delete", {{"ids", {inner}}});
  EXPECT_EQ(on("brace", 2 * M, M, 2 * M), 1);  // nothing by itself
  const json seen = ok("fit_bearing_walls");
  ASSERT_EQ(seen.at("items").size(), 1u);
  EXPECT_EQ(seen.at("items")[0].at("action"), "remove") << seen.at("items").dump();
  fit();
  EXPECT_EQ(on("brace", 2 * M, M, 2 * M), 0);
  EXPECT_TRUE(quantity().at("walls").empty());
}

// A storey with no wall drawn yet: the person's word stands, as before.
TEST_F(WallMove1, AStoreyWithNoWallDrawnIsAsBefore) {
  house();
  const std::string id = add("X1/Y1", "X2/Y1", "brace_45x90", 2);
  ASSERT_FALSE(HasFailure());
  EXPECT_TRUE(wall(id).at("reasons").empty()) << wall(id).dump();
  EXPECT_FALSE(quantity().contains("walls_off"));
}

// An outer wall with windows deleted: the frame is made again without it (its id was still in the frame's opening_hosts).
TEST_F(WallMove1, AnOuterWallWithWindowsGone) {
  ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"}});
  std::string host;
  for (const Object& o : m.document().objects())
    if (o.name == "壁 4") host = o.id;
  ASSERT_FALSE(host.empty());
  ok("delete", {{"ids", {host}}});
  EXPECT_EQ(quantity().at("walls_off").size(), 2u);
  const json done = fit();
  EXPECT_EQ(done.at("status"), "ok") << done.dump().substr(0, 1500);
  EXPECT_FALSE(quantity().contains("walls_off"));
}

// The whole north side of example H moved out: its line (the last one) goes to it, and the walls pinned to that line stay where they are.
TEST_F(WallMove1, AnOuterSideTakesItsLineAlong) {
  ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"}});
  std::string host;
  for (const Object& o : m.document().objects())
    if (o.name == "壁 8") host = o.id;
  ASSERT_FALSE(host.empty());
  const auto places = [&] {
    std::vector<double> out;
    for (const Object& o : m.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "wall") continue;
      double a[6];
      m.document().worldBounds(o).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
      for (const double v : {a[0], a[1], a[3], a[4]}) out.push_back(v);
    }
    return out;
  };
  ok("move", {{"ids", {host}}, {"vector", {0, 455, 0}}});
  ASSERT_EQ(quantity().at("walls_off").size(), 1u);
  const auto before = places();
  const json done = fit();
  ASSERT_EQ(done.at("status"), "ok") << done.dump().substr(0, 1500);
  EXPECT_EQ(done.at("items")[0].at("action"), "move_line");
  EXPECT_FALSE(quantity().contains("walls_off"));
  const auto after = places();
  ASSERT_EQ(before.size(), after.size());
  for (std::size_t i = 0; i < before.size(); ++i) EXPECT_NEAR(after[i], before[i], 1.0);
}

// A one-storey house: the columns moved along are given their storey (the frame refused them without one).
TEST_F(WallMove1, AnInnerWallOfAOneStoreyHouse) {
  ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_j.sbr"}});
  std::string host;
  for (const Object& o : m.document().objects())
    if (o.name == "壁 12") host = o.id;
  ASSERT_FALSE(host.empty());
  ok("move", {{"ids", {host}}, {"vector", {-910, 0, 0}}});
  ASSERT_TRUE(quantity().contains("walls_off"));
  const json done = fit();
  EXPECT_EQ(done.at("status"), "ok") << done.dump().substr(0, 1500);
  EXPECT_FALSE(quantity().contains("walls_off"));
}

// The houses given out: nothing moved, nothing said.
TEST_F(WallMove1, TheExampleHousesSayNothingNew) {
  for (const char* name : {"e", "f", "g", "h", "j", "k", "n"}) {
    SCOPED_TRACE(name);
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}});
    const auto clock = std::chrono::steady_clock::now();
    EXPECT_TRUE(construction::bearingWallsOff(m.document()).empty());  // the status bar asks this after each edit
    std::printf("[ %s ] %.0f ms\n", name, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock).count());
    // docs/lanes/uiwin2.md: the colours on what no longer fits: nothing here; each bearing wall has its place.
    for (const auto& id : construction::membersOutsideWalls(m.document())) ADD_FAILURE() << m.document().find(id)->name;
    const auto bands = construction::bearingBands(m.document());
    EXPECT_FALSE(bands.empty());
    for (const auto& band : bands) EXPECT_FALSE(band.off);
    const json all = quantity();
    EXPECT_FALSE(all.contains("walls_off")) << all.value("walls_off", json()).dump().substr(0, 800);
    ASSERT_FALSE(all.at("walls").empty());
    for (const auto& w : all.at("walls")) EXPECT_TRUE(w.at("reasons").empty()) << w.at("id") << w.at("reasons").dump();
    for (const auto& r : all.at("rows")) EXPECT_EQ(r.at("status"), "pass") << r.dump().substr(0, 300);
    EXPECT_EQ(ok("fit_bearing_walls").at("status"), "nothing");
  }
}

// Example H (a grid of its own, no record of its lines): one inner wall moved half a bay; its four walls go with it.
TEST_F(WallMove1, AnInnerWallOfExampleH) {
  ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"}});
  const double before = counted("1", "X");
  std::string host;
  for (const Object& o : m.document().objects())
    if (o.name == "壁 16") host = o.id;
  ASSERT_FALSE(host.empty());
  ok("move", {{"ids", {host}}, {"vector", {0, -455, 0}}});
  EXPECT_LT(counted("1", "X"), before - 5);
  EXPECT_EQ(quantity().at("walls_off").size(), 4u);
  // docs/lanes/uiwin2.md: what stayed behind, where it stands.
  const auto bands = construction::bearingBands(m.document());
  EXPECT_EQ(std::count_if(bands.begin(), bands.end(), [](const auto& b) { return b.off; }), 4);
  EXPECT_FALSE(construction::membersOutsideWalls(m.document()).empty());
  const json done = fit();
  EXPECT_EQ(done.at("status"), "ok") << done.dump().substr(0, 1500);
  EXPECT_FALSE(quantity().contains("walls_off"));
  EXPECT_NEAR(counted("1", "X"), before, 1e-6);
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(counted("1", "X"), before, 1e-9);
}
