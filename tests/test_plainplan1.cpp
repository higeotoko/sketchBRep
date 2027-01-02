// Lane plainplan1 (docs/lanes/plainplan1.md): the plans, the 建具表, the 展開図 and the services' drawings as usual drawings: the words
// that are the program's own off the sheets and kept in the lists, a window to the floor marked as a window, an opening without a
// fitting not in the 建具表, a wall of the 展開図 by its outline. A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "../src/core/src/InteriorRooms.h"
#include "../src/core/src/PlainWords.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionSet.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct PlainPlan : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void opening(double x, double y, json normal, double w, double h, double sill, const char* type) {
    json a = {{"at", {x, y, 1000}}, {"width", w}, {"height", h}, {"sill", sill}, {"fitting", {{"type", type}}}};
    if (!normal.is_null()) a["face_normal"] = normal;
    ok("place_openings", a);
  }
  // 居間, 玄関 and 浴室: a window and a sliding one to the floor in the 居間, a sliding door in the 玄関, a bare way through.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {4550, 1820}}, {"y_spacings", {3640}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_wall", {{"points", {{4550, 0}, {4550, 3640}}}, {"type", "interior_board"}, {"height", 2700}});
    opening(1000, 0, {0, -1, 0}, 900, 1100, 900, "sliding_double");
    opening(2900, 0, {0, -1, 0}, 1650, 2000, 0, "sliding_double");
    opening(5400, 0, {0, -1, 0}, 1240, 2100, 0, "sliding_double");
    opening(4550, 1820, nullptr, 800, 2000, 0, "none");
    living = ok("create_room", {{"at", {2000, 1800}}, {"name", "居間"}})["id"];
    hall = ok("create_room", {{"at", {5500, 1800}}, {"name", "玄関"}})["id"];
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::vector<std::string> texts(const draw::Sheet& s) {
    std::vector<std::string> out;
    for (const Item& i : s.items)
      if (i.kind == Item::Kind::Text) out.push_back(i.text);
    return out;
  }
  std::string living, hall;
};

// 掃出し窓: a window, in the schedule, on the plan, on the elevation and in the 建具表 alike; the entrance's sliding door stays a door.
TEST_F(PlainPlan, AWindowToTheFloorIsMarkedAsAWindowOnEverySheet) {
  house();
  std::string window, entrance;
  for (const auto& r : doc::openingSchedule(m.document()).rows) {
    if (std::abs(r.width - 1650) < 1) {
      window = r.mark;
      EXPECT_TRUE(r.floorWindow);
    }
    if (std::abs(r.width - 1240) < 1) {
      entrance = r.mark;
      EXPECT_FALSE(r.floorWindow);
    }
  }
  EXPECT_EQ(window.substr(0, 2), "AW");
  EXPECT_EQ(entrance.substr(0, 2), "AD");
  const auto s = set("submit");
  int on = 0;
  for (std::size_t i = 0; i < s.names.size(); ++i) {
    const bool plan = has(s.names[i], "1FL 平面図"), south = has(s.names[i], "南立面図"), table = has(s.names[i], "建具表");
    if (!plan && !south && !table) continue;
    const auto all = texts(s.sheets[i]);
    EXPECT_TRUE(std::find(all.begin(), all.end(), window) != all.end()) << s.names[i] << " " << window;
    ++on;
  }
  EXPECT_GE(on, 3);
  // A mark a person gave stays.
  for (const auto& r : doc::openingSchedule(m.document()).rows)
    if (r.mark == window) {
      ok("set_opening_mark", {{"host", r.host}, {"openings", {r.index}}, {"mark", "AD-9"}});
      break;
    }
  bool kept = false;
  for (const auto& r : doc::openingSchedule(m.document()).rows) kept = kept || (r.mark == "AD-9" && std::abs(r.width - 1650) < 1);
  EXPECT_TRUE(kept);
}

// The grid: a frame for each mark with a fitting, every frame's words inside it, nothing of the program's.
TEST_F(PlainPlan, TheGridHasAFrameForEveryFitting) {
  house();
  const auto sheets = doc::joineryElevationSheets(m.document(), "A3", false);
  ASSERT_EQ(sheets.size(), 1u);
  std::set<std::string> want;
  for (const auto& t : doc::openingSchedule(m.document()).types)
    if (t.kind != "opening") want.insert(t.mark);
  for (const auto& w : want) EXPECT_TRUE(std::count(sheets[0].marks.begin(), sheets[0].marks.end(), w)) << w;
  for (const Item& i : sheets[0].view.items)
    for (const char* no : {"未入力", "要確認", "未評価", "モデル"}) EXPECT_FALSE(has(i.text, no)) << i.text;
}

// A ceiling given as a height alone: its line over the whole wall, though a stair's own lines cross that height.
TEST_F(PlainPlan, TheCeilingIsDrawnOverAStair) {
  house();
  ok("create_stair", {{"path", {{700, 3000}, {3900, 3000}}}, {"base", 0}, {"rise", 2900}, {"width", 780}});
  double longest = 0, level = 0;
  for (const auto& s : doc::interiorDetailSheets(m.document(), "A3"))
    for (const Item& i : s.view.items)
      if (i.width == doc::interior::kFaceLine && i.points.size() == 2 && std::abs(i.points[0].Y() - i.points[1].Y()) < 1e-6) longest = std::max(longest, i.points[0].Distance(i.points[1]));
  ASSERT_GT(longest, 4000);  // the living room's long walls
  int floors = 0, ceilings = 0;
  for (const auto& s : doc::interiorDetailSheets(m.document(), "A3"))
    for (const Item& i : s.view.items) {
      if (i.width != doc::interior::kFaceLine || i.points.size() != 2 || i.points[0].Distance(i.points[1]) < longest - 1) continue;
      level = i.points[0].Y();
      const bool above = std::any_of(s.view.items.begin(), s.view.items.end(), [&](const Item& o) {
        return o.width == doc::interior::kFaceLine && o.points.size() == 2 && std::abs(o.points[0].Y() - level - 2400) < 1 && std::abs(o.points[1].Y() - level - 2400) < 1 &&
               std::abs(std::min(o.points[0].X(), o.points[1].X()) - std::min(i.points[0].X(), i.points[1].X())) < 1 && o.points[0].Distance(o.points[1]) > longest - 1;
      });
      const bool below = std::any_of(s.view.items.begin(), s.view.items.end(), [&](const Item& o) {
        return o.width == doc::interior::kFaceLine && o.points.size() == 2 && std::abs(o.points[0].Y() - level + 2400) < 1 && std::abs(o.points[1].Y() - level + 2400) < 1 &&
               std::abs(std::min(o.points[0].X(), o.points[1].X()) - std::min(i.points[0].X(), i.points[1].X())) < 1;
      });
      if (!below) {
        ++floors;
        ceilings += above;
      }
    }
  EXPECT_EQ(floors, 2);
  EXPECT_EQ(ceilings, 2);
}

// An opening whose fitting nobody chose yet: a frame of its own, 「未定」, and the set is made.
TEST_F(PlainPlan, AnOpeningOfNoFittingYetIsInTheGrid) {
  house();
  ok("place_openings", {{"at", {0, 1800, 1000}}, {"face_normal", {-1, 0, 0}}, {"width", 700}, {"height", 900}, {"sill", 1000}});
  for (const bool work : {false, true}) EXPECT_FALSE(doc::joineryElevationSheets(m.document(), "A3", work).empty());
  EXPECT_FALSE(set("submit").sheets.empty());
}

// The sheets of this lane print none of the words, and what they stood for is still told.
TEST_F(PlainPlan, NoPlanPrintsWhatIsNotAnswered) {
  house();
  for (const char* purpose : {"submit", "construction"}) {
    const auto s = set(purpose);
    std::size_t left = 0;
    for (std::size_t i = 0; i < s.names.size(); ++i) {
      if (!doc::plainSheet(s.names[i])) continue;
      left += s.sheets[i].leftOutWords.size();
      for (const auto& t : texts(s.sheets[i]))
        for (const char* no : {"未入力", "要確認", "未評価", "モデル", "e-Gov", "http"}) EXPECT_FALSE(has(t, no)) << purpose << " " << s.names[i] << ": " << t;
    }
    EXPECT_GT(left, 0u) << purpose;
    EXPECT_FALSE(s.openInputs.empty()) << purpose;
  }
  EXPECT_GT(set("submit").unfinished, 0);
}

// O1: an opening a person said has no fitting is not in the 建具表, so its mark is on no sheet of them; one a person gave stays.
TEST_F(PlainPlan, AnOpeningWithoutAFittingHasNoMarkUnlessGiven) {
  house();
  std::string host, mark;
  int index = -1;
  const auto find = [&] {
    for (const auto& r : doc::openingSchedule(m.document()).rows)
      if (std::abs(r.width - 800) < 1) {
        host = r.host;
        index = r.index;
        mark = r.mark;
      }
  };
  const auto onPlan = [&](const std::string& words) {
    const auto s = set("submit");
    for (std::size_t i = 0; i < s.names.size(); ++i)
      if (has(s.names[i], "1FL 平面図")) {
        const auto all = texts(s.sheets[i]);
        return std::find(all.begin(), all.end(), words) != all.end();
      }
    ADD_FAILURE() << "no plan";
    return false;
  };
  find();
  ASSERT_GE(index, 0);
  ok("set_opening_no_fitting", {{"host", host}, {"openings", {index}}, {"no_fitting", true}});
  find();
  EXPECT_EQ(mark, "O1");
  EXPECT_FALSE(onPlan("O1"));
  ok("set_opening_mark", {{"host", host}, {"openings", {index}}, {"mark", "O7"}});
  EXPECT_TRUE(onPlan("O7"));
}

// What most pipes are is said once; the one that is another says its own, and the one of no size says it is not decided.
TEST_F(PlainPlan, MostPipesSizesAreOneNote) {
  house();
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {5400, 3000, 0}}, {"front", {0, -1}}});  // (no services plan without one)
  for (const double y : {600.0, 1200.0, 1800.0})
    ok("set_pipe_run", {{"system", "drain"}, {"points", {{800, y, -200}, {3800, y, -260}}}, {"size", "75φ"}, {"slope", "1/50"}});
  ok("set_pipe_run", {{"system", "drain"}, {"points", {{800, 2400, -200}, {3800, 2400, -230}}}, {"size", "100φ"}, {"slope", "1/100"}});
  ok("set_pipe_run", {{"system", "drain"}, {"points", {{800, 3000, -200}, {3800, 3000, -230}}}});
  const auto s = set("submit");
  bool seen = false;
  for (std::size_t i = 0; i < s.names.size(); ++i) {
    if (!has(s.names[i], "1FL 給排水")) continue;
    seen = true;
    std::string all;
    for (const auto& t : texts(s.sheets[i])) all += t + "\n";
    EXPECT_TRUE(has(all, "特記なき管：排水管 75φ i=1/50。")) << all;
    EXPECT_FALSE(has(all, "\n75φ i=1/50\n"));
    EXPECT_TRUE(has(all, "100φ i=1/100"));
    EXPECT_TRUE(has(all, "管径 未定"));
  }
  EXPECT_TRUE(seen);
}

TEST(PlainWords, ARulesValueSaysItIsNotDecidedAndTheRestIsKept) {
  draw::View v;
  v.calculationNotes = {"階段の手すりは未入力。寸法はモデルの値。", "延焼ラインは道路の中心線から（e-Gov、2026-11-24 確認）。", "未入力：品番。"};
  Item i;
  i.kind = Item::Kind::Text;
  i.text = "排水→未入力";
  v.items.push_back(i);
  doc::plainWords(v);
  EXPECT_EQ(v.calculationNotes, (std::vector<std::string>{"階段の手すりは未定。", "延焼ラインは道路の中心線から。"}));
  EXPECT_EQ(v.items[0].text, "排水→未定");
  for (const char* kept : {"階段の手すりは未入力。", "寸法はモデルの値。", "未入力：品番。", "排水→未入力"})
    EXPECT_TRUE(std::count(v.leftOutWords.begin(), v.leftOutWords.end(), kept)) << kept;
  draw::Sheet sheet;
  sheet.leftOutWords = v.leftOutWords;
  draw::View lights;  // a legend's row with words of its own
  lights.symbols = {"brace", "light:ceiling_light|シーリングライト　1 台　品番 未入力"};
  doc::plainWords(lights);
  EXPECT_EQ(lights.symbols, (std::set<std::string>{"brace", "light:ceiling_light|シーリングライト　1 台　品番 未定"}));
  EXPECT_EQ(lights.leftOutWords, (std::vector<std::string>{"シーリングライト　1 台　品番 未入力"}));
  EXPECT_EQ(doc::unfinishedWords(sheet, nullptr, true), (std::pair<int, int>{3, 0}));
  EXPECT_EQ(doc::unfinishedWords(sheet), (std::pair<int, int>{0, 0}));
}

TEST(PlainWords, TheSheetsThatAreTheirs) {
  for (const char* yes : {"1FL 平面図", "建具表（1/2）", "2FL 展開図 1", "1FL 給排水衛生・電気設備図", "1FL 電灯・コンセント図"}) EXPECT_TRUE(doc::plainSheet(yes)) << yes;
  for (const char* no : {"配置図", "南立面図", "1FL 耐力壁配置図", "基礎伏図", "矩計図 1", "面積表", "地盤面算出表"}) EXPECT_FALSE(doc::plainSheet(no)) << no;
}

// A wall of the 展開図: no cut, no fill; the outline thick, what is beyond it off.
TEST(InteriorFace, OnlyTheOutlineIsThick) {
  draw::View v;
  const auto line = [&](draw::Pen pen, double x0, double y0, double x1, double y1) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = pen;
    i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
    v.items.push_back(i);
  };
  Item fill;
  fill.kind = Item::Kind::Fill;
  fill.pen = draw::Pen::Fill;
  fill.points = {gp_Pnt2d(-100, 0), gp_Pnt2d(0, 0), gp_Pnt2d(0, 2400)};
  v.items.push_back(fill);
  line(draw::Pen::Cut, 0, 0, 0, 2400);           // the wall's face, on the outline
  line(draw::Pen::Visible, -200, 1000, 3200, 1000);  // across the room and beyond it
  doc::interior::faceOnly(v, {gp_Pnt2d(0, 0), gp_Pnt2d(3000, 0), gp_Pnt2d(3000, 2400), gp_Pnt2d(0, 2400)}, {true, true, true, false});
  int thick = 0, thin = 0;
  for (const Item& i : v.items) {
    EXPECT_NE(i.pen, draw::Pen::Cut);
    EXPECT_NE(i.kind, Item::Kind::Fill);
    if (i.width == doc::interior::kFaceLine) {
      ++thick;
      continue;
    }
    ++thin;
    EXPECT_NEAR(i.points[0].X(), 0, 1e-6);
    EXPECT_NEAR(i.points[1].X(), 3000, 1e-6);
  }
  EXPECT_EQ(thick, 3);
  EXPECT_EQ(thin, 1);
}
}  // namespace
