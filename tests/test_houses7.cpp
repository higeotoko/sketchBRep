// Lane houses7 (docs/lanes/houses7.md): what two more made-up houses (a balcony over first-floor rooms beside a 下屋 and a
// 吹抜け; a 片流れ on a corner lot) brought out, each on a small model. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910.0;
constexpr double FL1 = 550, FL2 = 3500, PLATE = 6200;
struct Houses7 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  json frame(json inputs) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = ok("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  std::string clashes() {
    const auto r = construction::checkFrame(m.document(), json{{"rules", {"COM-01"}}}.dump());
    EXPECT_TRUE(r) << r.error();
    std::string out;
    const json read = r ? json::parse(*r) : json{{"results", json::array()}};
    for (const auto& row : read.at("results"))
      if (row.value("status", "") == "fail") out += row.value("message", "") + "\n";
    return out;
  }
  struct Part {
    std::string key;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Part> parts(const std::string& kind) {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind"), key = o.attributes.find("frame_key");
      if (k == o.attributes.end() || key == o.attributes.end() || k->second != kind || o.attributes.count("display_only")) continue;
      Part p;
      p.key = key->second;
      Bnd_Box box = m.document().worldBounds(o);
      box.SetGap(0);
      box.Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  static std::string warning(const json& made, const std::string& part) {
    const json list = made.value("warnings", json::array());
    for (const auto& w : list)
      if (w.is_string() && w.get<std::string>().find(part) != std::string::npos) return w;
    return {};
  }
  // A lower storey 6×4 bays, the second storey over x 2-6 of it; what is over x 0-2 is the test's own.
  json inputs() const {
    return {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"levels", {{"gl", 0}, {"first_fl", FL1}, {"second_fl", FL2}, {"eave_top", PLATE}}},
            {"roof", "gable"}, {"ridge_axis", "x"}, {"second_floor", {{"x", {2, 6}}, {"y", {0, 4}}}}};
  }
};
}  // namespace

// E-2: the second storey's wall over a 下屋 is a bearing wall with 面材 outside: the 垂木掛け goes on over the sheets and the
// 垂木 end at them (both stood in the sheets: COM-01, and add_bearing_walls refused every wall for it).
TEST_F(Houses7, ARafterHangerGoesOverThePanelsOfTheWall) {
  for (const bool drawn : {false, true}) {
    SCOPED_TRACE(drawn ? "a drawn lean-to" : "the frame's own lean-to");
    if (drawn)
      ok("create_roof", {{"outline", {{0, 0}, {2 * M, 0}, {2 * M, 4 * M}, {0, 4 * M}}}, {"kind", "shed"}, {"height", FL2}, {"pitch", 3},
                         {"eave", 450}, {"gable_eave", 300}, {"fall", {-1, 0}}, {"wall_sides", {1}}});
    json in = inputs();
    const json bare = frame(in);
    double face = 0;
    ASSERT_FALSE(parts("rafter_hanger").empty()) << bare.value("warnings", json()).dump().substr(0, 1500);
    for (const auto& h : parts("rafter_hanger")) face = h.x1;
    EXPECT_NEAR(face, 2 * M - 52.5, 1);  // on the columns' face (lane outerdefault1: the 120 ones' too), without sheets
    const json panel = {{"storey", 2}, {"from", {2, 1}}, {"to", {2, 2}}, {"wall", "bw"}, {"thickness_mm", 12}};
    in["panels"] = json::array({panel});
    const json made = frame(in);
    ASSERT_FALSE(parts("wall_panel").empty());
    for (const auto& p : parts("wall_panel")) EXPECT_NEAR(p.x0, 2 * M - 64.5, 1);  // outside
    for (const auto& h : parts("rafter_hanger")) EXPECT_NEAR(h.x1, 2 * M - 64.5, 1) << h.key;
    for (const auto& r : parts("rafter"))
      if (r.x0 < 0 && r.z0 < FL2 + 300 && r.y0 > 0 && r.y1 < 4 * M) {
        EXPECT_LE(r.x1, 2 * M - 64.5 + 0.5) << r.key;
      }
    EXPECT_FALSE(warning(made, "面材の上から付けました").empty()) << made.at("warnings").dump().substr(0, 2000);
    EXPECT_EQ(clashes(), "");
    // Sheets on the room's face leave it on the columns.
    in["panels"][0]["side"] = "inside";
    frame(in);
    for (const auto& h : parts("rafter_hanger")) EXPECT_NEAR(h.x1, 2 * M - 52.5, 1) << h.key;
  }
}

// E-1: a balcony over the first storey's rooms stands on that storey's 桁 and 小屋梁: no cantilevers through its outer wall
// (their 鼻先の梁 stood in the first storey's 面材), and no word of a roof to be drawn there.
TEST_F(Houses7, ABalconyOverRoomsHasNoCantilevers) {
  const json low = {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}, up = {{2 * M, 0}, {6 * M, 0}, {6 * M, 4 * M}, {2 * M, 4 * M}, {2 * M, 0}};
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}, {{"name", "桁天端"}, {"elevation", PLATE}}}}});
  ok("create_wall", {{"points", low}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", up}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  std::string west;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    if (z0 > FL2 - 100 && x1 < 2 * M + 300) west = o.id;
  }
  ASSERT_FALSE(west.empty());
  ok("create_roof", {{"outline", {{2 * M, 0}, {6 * M, 0}, {6 * M, 4 * M}, {2 * M, 4 * M}}}, {"kind", "gable"}, {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  ok("create_balcony", {{"host", west}, {"at", {2 * M - 500, 2 * M}}, {"top", FL2}, {"width", 4 * M}, {"depth", 2 * M}});
  json args = {{"from_walls", true}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}};
  const json made = ok("generate_frame", args);
  json note;
  for (const auto& n : made.at("overhang_members"))
    if (n.at("kind") == "balcony") note = n;
  ASSERT_TRUE(note.is_object()) << made.at("overhang_members").dump();
  EXPECT_TRUE(note.value("over_rooms", false)) << note.dump();
  EXPECT_EQ(note.value("status", ""), "要確認");
  EXPECT_FALSE(warning(made, "1 階の室の上のバルコニーです").empty());
  EXPECT_TRUE(warning(made, "屋根を描いて").empty()) << warning(made, "屋根を描いて");
  for (const char* kind : {"floor_beam", "rim_beam", "eave_beam", "roof_beam"})
    for (const auto& p : parts(kind)) EXPECT_GE(p.x0, -61) << p.key << " out of the first storey's wall";
  EXPECT_EQ(clashes(), "");
}

// E-3: a 吹抜け at the outer wall, its room named so: the frame had its floor beams and boards across it and the storey below
// its ceiling under it, without a word (only a floor_openings given by hand made the hole).
TEST_F(Houses7, ARoomThatIsAVoidHasNoFloorAndNoCeilingUnderIt) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}, {{"name", "桁天端"}, {"elevation", PLATE}}}}});
  const json round = {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}};
  ok("create_wall", {{"points", round}, {"thickness", 120}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", round}, {"thickness", 120}, {"base", FL2}, {"height", PLATE - FL2}});
  ok("create_wall", {{"points", {{2 * M, 0}, {2 * M, 2 * M}, {4 * M, 2 * M}, {4 * M, 0}}}, {"thickness", 120}, {"base", FL2}, {"height", PLATE - FL2}});
  // E-4: a wall behind the void, in the middle of its far side: a 大梁 under it, which the opening ends at that side.
  ok("create_wall", {{"points", {{3 * M, 2 * M}, {3 * M, 4 * M}}}, {"thickness", 120}, {"base", FL2}, {"height", PLATE - FL2}});
  const std::string living = ok("create_room", {{"at", {M, M}}, {"base", FL1}, {"name", "居間（上は吹抜け）"}}).at("id");
  const std::string over = ok("create_room", {{"at", {3 * M, M}}, {"base", FL2}, {"name", "吹き抜け"}}).at("id");
  doc::RoomFinish finish;
  finish.ceilingHeight = 2400;
  ASSERT_TRUE(m.setRoomFinish(living, finish));
  ASSERT_TRUE(m.makeCeilings({living}));
  const auto boards = [&] {
    double area = 0;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "ceiling") area += geom::volume(m.document().worldShape(o)) / 10.0 / (M * M);
    return area;
  };
  const double whole = (6 * M - 120) * (4 * M - 120) / (M * M);
  EXPECT_NEAR(boards(), whole - (2 * M) * (2 * M - 60) / (M * M), 0.01);  // before any frame
  const auto across = [&] {  // floor parts inside the void
    std::string out;
    for (const char* kind : {"floor_beam", "floor_secondary_beam", "floor_sheathing", "joist"})
      for (const auto& p : parts(kind))
        if (p.z1 > FL2 - 500 && p.z1 < FL2 + 100 && p.x0 < 4 * M - 100 && p.x1 > 2 * M + 100 && p.y0 < 2 * M - 100 && p.y1 > 100) out += p.key + " ";
    return out;
  };
  json args = {{"from_walls", true}, {"inputs", {{"roof", "gable"}}}, {"preview", false}, {"expected_revision", m.history().revision()}};
  json made = ok("generate_frame", args);
  EXPECT_EQ(across(), "");
  ASSERT_EQ(made.at("void_openings").size(), 1u) << made.at("void_openings").dump();
  EXPECT_EQ(made.at("void_openings")[0].at("status"), "made");
  EXPECT_FALSE(warning(made, "吹抜けの室「吹き抜け」の 2 階の床を").empty());
  EXPECT_NEAR(boards(), whole - (2 * M) * (2 * M - 60) / (M * M), 0.01);
  const auto holes = doc::floorHoles(m.document(), "second_floor");  // crossed on the 2階床伏図
  ASSERT_EQ(holes.size(), 1u);
  EXPECT_NEAR(holes[0].at[0], 2 * M, 1);
  EXPECT_NEAR(holes[0].at[3], 2 * M, 1);
  // E-4: the beam on its far edge is one from side to side (the 大梁 in the middle ends in it: it held the ends of two).
  int along = 0;
  for (const auto& p : parts("floor_beam"))
    if (std::abs((p.y0 + p.y1) / 2 - 2 * M) < 1 && p.x1 - p.x0 > p.y1 - p.y0 && p.x0 < 4 * M - 200 && p.x1 > 2 * M + 200) {
      ++along;
      EXPECT_LE(p.x0, 2 * M + 61) << p.key;
      EXPECT_GE(p.x1, 4 * M - 61) << p.key;
    }
  EXPECT_EQ(along, 1);
  EXPECT_EQ(clashes(), "");
  // Not wanted: as before.
  args["inputs"]["void_openings"] = "off";
  args["replace"] = made.at("frame");
  args["expected_revision"] = m.history().revision();
  made = ok("generate_frame", args);
  EXPECT_NE(across(), "");
  EXPECT_FALSE(made.contains("void_openings"));
  (void)over;
}

// F-2: a wall moved up to a room's marker, or past it, takes the marker along: it stood in the wall (the ceiling and its
// insulation were not found) or in the next room (both rooms were that room, 17.22 m2 twice, the made room had none).
TEST_F(Houses7, AWallMovedPastARoomsMarkerTakesTheMarkerAlong) {
  ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  const std::string wall = ok("create_wall", {{"points", {{4 * M, 0}, {4 * M, 4 * M}}}, {"thickness", 120}, {"height", 2700}}).at("ids").at(0);
  const std::string big = ok("create_room", {{"at", {2 * M, 2 * M}}, {"name", "主寝室"}}).at("id");
  const std::string small = ok("create_room", {{"at", {5 * M, 2 * M}}, {"name", "洋室"}}).at("id");
  const auto area = [&](const std::string& id) {
    for (const auto& r : m.rooms())
      if (r.id == id && r.closed && r.problem.empty()) return r.centreArea / (M * M);
    return -1.0;
  };
  const auto clear = [&](const std::string& id) {
    for (const auto& r : m.rooms())
      if (r.id == id) return r.at.X();
    return -1.0;
  };
  ASSERT_NEAR(area(small), 8, 1e-6);
  for (const double by : {M, 1.2 * M, 1.5 * M}) {  // into the wall, past it, well past it
    SCOPED_TRACE(by);
    const json done = ok("move", {{"ids", {wall}}, {"vector", {by, 0, 0}}});
    EXPECT_EQ(done.at("joined_walls").value("rooms", 0), 1) << done.dump();
    EXPECT_NEAR(area(big), 16 + 4 * by / M, 1e-6);
    EXPECT_NEAR(area(small), 8 - 4 * by / M, 1e-6);
    EXPECT_NEAR(clear(small), 5 * M + by / 2, 1);  // the middle again
    EXPECT_NEAR(clear(big), 2 * M, 1);
    ASSERT_TRUE(m.history().undo());  // one step
    EXPECT_NEAR(area(small), 8, 1e-6);
    EXPECT_NEAR(clear(small), 5 * M, 1);
  }
  // Not reached: it stays where it was put.
  EXPECT_FALSE(ok("move", {{"ids", {wall}}, {"vector", {-M, 0, 0}}}).value("joined_walls", json::object()).contains("rooms"));
  EXPECT_NEAR(clear(small), 5 * M, 1);
}

// F-3: a window put over a bearing wall's 面材 since: the frame made again keeps the sheet and its studs across the window
// (never erased by itself). It says so, and the check's advice is not only "make the frame again" (it had been).
TEST_F(Houses7, AWindowMovedOverABearingWallIsToldByTheFrame) {
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}}}, {"thickness", 120}, {"base", FL1}, {"height", FL2 - FL1}}).at("ids").at(0);
  ok("place_openings", {{"host", wall}, {"at", {2.5 * M, 0, FL1 + 1500}}, {"width", 700}, {"height", 900}, {"sill", 1000}});
  json in = inputs();
  in["opening_hosts"] = {wall};
  in["panels"] = json::array({{{"storey", 1}, {"from", {4, 0}}, {"to", {5, 0}}, {"wall", "bw1"}, {"thickness_mm", 9}}});
  EXPECT_TRUE(warning(frame(in), "の区間に開口があります").empty());
  in["panels"][0]["from"] = {2, 0}, in["panels"][0]["to"] = {3, 0};
  const json made = frame(in);
  EXPECT_NE(warning(made, "の区間に開口があります").find("bw1"), std::string::npos) << made.at("warnings").dump().substr(0, 2000);
  std::string row;
  const json checks = ok("permit_checks", {{"stages", {3}}});
  for (const auto& r : checks.at("stages").at(0).at("rows"))
    if (r.at("item") == "開口を通る柱・間柱・筋かい") row = r.at("details");
  EXPECT_NE(row.find("耐力壁の面材を留める間柱"), std::string::npos) << row;
}

// F-1: a table whose long column alone is wider than the paper (耐力壁の一覧's 条件・理由, all its walls of one long rule) was
// split by its columns and ran off the paper, because its rows broken into lines took a sheet more.
TEST(Houses7Table, AColumnWiderThanThePaperIsBrokenIntoLines) {
  std::string reason;
  for (int k = 0; k < 14; ++k) reason += "構造用合板は外周75mm以下。";
  draw::SheetSpec spec;
  spec.paper = "A3";
  for (const int columns : {4, 14}) {  // 14: too many for the whole rows on one sheet
    SCOPED_TRACE(columns);
    draw::Table t;
    t.title = "表";
    t.keyColumns = 2;
    for (int c = 0; c < columns; ++c) t.headers.push_back("列" + std::to_string(c));
    t.headers.push_back("理由");
    for (int r = 0; r < 26; ++r) {
      std::vector<std::string> row;
      for (int c = 0; c < columns; ++c) row.push_back("値の長い欄" + std::to_string(r));
      row.push_back(reason);
      t.rows.push_back(row);
    }
    const auto pages = draw::fitTable(t, spec);
    ASSERT_GE(pages.size(), 2u);
    int reasons = 0;
    for (const auto& page : pages) {
      const auto sheet = draw::tableSheet(page, spec);
      ASSERT_TRUE(sheet) << sheet.error();
      EXPECT_FALSE(sheet.value().overflows) << page.title;
      EXPECT_EQ(page.headers.front(), "列0");
      if (page.headers.back() == "理由") reasons += static_cast<int>(page.rows.size());
    }
    EXPECT_EQ(reasons, 26);  // none lost
  }
}
