// Lane sitefix3 (docs/lanes/sitefix3.md): the construction set as the people on the site need its words: no pointer to a sheet
// that is not in it (B-1), what is left before the work in one place (B-2, B-9), the 品番 (B-10), why a sheet is not there
// (B-11), the underfloor nobody can reach (B-12), the stairs' sizes (B-13). The application's sheets stay as they were.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/StairWork.h"
#include "sbr/doc/UnderfloorReach.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct SiteWords : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json replaceable(const std::string& command, json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok(command, args);
  }
  ObjectId post(double x, double y, double z0, double z1) {
    Modeler::MemberSpec s;
    s.start = {x, y, z0}, s.end = {x, y, z1};
    s.section.width = s.section.depth = 105;
    s.role = "column";
    s.materialClass = "timber";
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  // A one-storey frame of 6 x 4 bays with a stem on x = 3 bays, and walls round it.
  std::string frame() {
    const json f = replaceable("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                                             {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}}}});
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    return f.at("frame");
  }
  std::vector<SiteFit> of(const std::string& kind) {
    std::vector<SiteFit> out;
    for (SiteFit& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(std::move(f));
    return out;
  }
  bool checked(const std::string& kind) {
    const json all = ok("check_drawing_set", {{"limit", 1}});
    for (const auto& f : all.at("model"))
      if (f.value("kind", std::string()) == kind) return f.at("severity") == "warning" && !f.at("text").get<std::string>().empty();
    return false;
  }
  // The words of the sheets of a purpose's set whose name has `name` (all of them: "").
  std::string words(const std::string& purpose, const std::string& name) {
    DrawingSetSpec spec;
    spec.paper = "A3";
    spec.purpose = purpose;
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << (set ? "" : set.error());
    std::string all;
    if (set)
      for (std::size_t i = 0; i < set->sheets.size(); ++i)
        if (has(set->names[i], name))
          for (const auto& item : set->sheets[i].items) all += item.text;
    return all;
  }
  DrawingSet set(const std::string& purpose) {
    DrawingSetSpec spec;
    spec.paper = "A3";
    spec.purpose = purpose;
    const auto made = drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << (made ? "" : made.error());
    return made ? *made : DrawingSet{};
  }
  // Two storeys with walls, rooms, two windows (one with no fitting chosen), and the stair between.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
    const json ring = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}, plan = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}};
    std::string south;
    for (const double z : {500.0, 3400.0})
      for (const auto& id : ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2600}, {"base", z}}).at("ids"))
        if (z < 1000 && m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Y() < 300) south = id;
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1500}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"height", 6000}, {"pitch", 4}, {"eave", 600}});
    ok("create_slab", {{"outline", plan}, {"top", 500}, {"thickness", 24}});
    for (const double z : {500.0, 3400.0})
      ok("create_room", {{"at", {5600, 1200}}, {"base", z}, {"name", z < 1000 ? "居間" : "寝室"}});
    ok("create_stair", {{"path", {{800, 4500}, {4400, 4500}}}, {"base", 500}, {"rise", 2900}, {"width", 900}});
  }
};
}  // namespace

// B-1: what only points goes; in a sentence the calculation is named; a sheet that is there keeps its name.
TEST(SiteWordsText, APointerToASheetLeftOutIsNotLeft) {
  const std::vector<std::string> none;
  EXPECT_EQ(withinWorkSet("N値を求められない柱 3（柱頭柱脚金物算定表）", none), "N値を求められない柱 3");
  EXPECT_EQ(withinWorkSet("N値を求められない柱（柱頭柱脚金物算定表の理由）", none), "N値を求められない柱");
  EXPECT_EQ(withinWorkSet("地盤線は「地盤面算出表」の値です。", none), "地盤線は地盤面の算定の値です。");
  EXPECT_EQ(withinWorkSet("床面積は室の表と同じ値", none), "床面積は室の面積と同じ値");
  EXPECT_EQ(withinWorkSet("居室の表示", none), "居室の表示");
  EXPECT_EQ(withinWorkSet("（柱頭柱脚金物算定表）", {"柱頭柱脚金物算定表"}), "（柱頭柱脚金物算定表）");
  EXPECT_EQ(withinWorkSet("柱頭柱脚金物算定平面図", none), "柱頭柱脚金物算定平面図");
}

// B-1, over a whole set: no word of a sheet names one of the sheets left out, but the list's own note of them.
TEST_F(SiteWords, NoSheetOfTheSetNamesOneLeftOut) {
  house();
  const DrawingSet work = set("construction");
  ASSERT_GT(work.sheets.size(), 5u);
  std::vector<std::string> gone;
  for (const std::string& name : set("all").names) {
    std::string base = name.substr(0, name.rfind("（1/") == std::string::npos ? name.size() : name.rfind("（1/"));
    if (!constructionSheet(base).in) gone.push_back(base);
  }
  ASSERT_FALSE(gone.empty());
  for (std::size_t i = 0; i < work.sheets.size(); ++i) {
    if (has(work.names[i], "図面リスト")) continue;
    for (const draw::Item& t : draw::wholeWords(work.sheets[i]))
      for (const std::string& name : gone) EXPECT_FALSE(has(t.text, name)) << work.names[i] << ": " << t.text;
  }
}

// B-2, B-9: one sheet gathers what is left, each with the sheet it is on; it is in the list; the other sheets keep their
// numbers; the other purposes have none.
TEST_F(SiteWords, WhatIsLeftBeforeTheWorkIsOnOneSheet) {
  frame();
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2400}, {"base", fl}});
  const std::string room = ok("create_room", {{"at", {1000, 1000}}, {"base", fl}, {"name", "居間"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"floor", "フローリング 12"}});
  const DrawingSet work = set("construction");
  std::size_t at = 0;
  while (at < work.names.size() && !has(work.names[at], kBeforeWorkTitle)) ++at;
  ASSERT_LT(at, work.names.size());
  EXPECT_TRUE(has(work.names[at - 1], "図面リスト"));
  EXPECT_EQ(work.numbers[at].rfind("A-01-", 0), 0u) << work.numbers[at];
  EXPECT_NE(std::find(work.numbers.begin(), work.numbers.end(), "A-02"), work.numbers.end());
  EXPECT_EQ(std::set<std::string>(work.numbers.begin(), work.numbers.end()).size(), work.numbers.size());
  const std::string left = words("construction", kBeforeWorkTitle), list = words("construction", "図面リスト");
  EXPECT_TRUE(has(left, "断面・接合未照査")) << left;
  EXPECT_TRUE(has(left, "床の下地")) << left;
  EXPECT_TRUE(has(left, "居間")) << left;
  EXPECT_TRUE(has(list, kBeforeWorkTitle));
  EXPECT_TRUE(has(list, work.numbers[at]));
  EXPECT_TRUE(has(words("construction", "基礎・土台伏図"), "一覧は「着工前に確かめる事」"));
  for (const char* purpose : {"submit", "all", "keep"}) EXPECT_FALSE(has(words(purpose, ""), kBeforeWorkTitle)) << purpose;
}

// B-10: the 建具表 of the construction set has the 品番, 未入力 when none is chosen, and no opening without its fitting's name.
TEST_F(SiteWords, TheJoineryScheduleSaysTheProductIsNotChosen) {
  house();
  EXPECT_TRUE(has(words("construction", "建具表"), "品番"));
  EXPECT_TRUE(has(words("construction", "建具表"), "未入力"));
  EXPECT_FALSE(has(words("submit", "建具表"), "品番"));
  draw::Table t{"建具表", {"符号", "種類", "建具", "幅", "防火設備"}, {{"AW9", "窓", "―", "600", "―"}, {"合計", "", "", "", ""}}, {}};
  joineryForWork(m.document(), t);
  ASSERT_EQ(t.headers[4], "品番");
  EXPECT_EQ(t.rows[0], (std::vector<std::string>{"AW9", "窓", "未入力", "600", "未入力", "―"}));
  EXPECT_EQ(t.rows[1][4], "―");
}

// B-11: the list says why there is no 電灯・コンセント図; with a light placed it does not.
TEST_F(SiteWords, TheListSaysWhyASheetIsNotThere) {
  house();
  EXPECT_TRUE(has(words("construction", "図面リスト"), "電灯・コンセント図＝照明・スイッチ・コンセントが未入力"));
  EXPECT_FALSE(has(words("submit", ""), "電灯・コンセント図"));
  ok("place_device", {{"kind", "ceiling_light"}, {"position", {5600, 1200, 500}}});
  EXPECT_FALSE(has(words("construction", "図面リスト"), "照明・スイッチ・コンセントが未入力"));
}

// B-12: the stem without a 人通口 leaves the side without the 床下点検口 closed off; with one, it is reached.
TEST_F(SiteWords, AnUnderfloorWithNoWayInIsTold) {
  const std::string id = frame();
  const auto with = [&](const json& passages) {
    json args = {{"inputs", {{"frame", id}, {"passages_auto", false}, {"passages", passages}}}};
    for (const auto& o : m.document().objects())
      if (o.attributes.count("foundation_plan")) args["replace"] = o.id;
    replaceable("generate_foundation", args);
  };
  with(json::array());
  EXPECT_EQ(underfloorReach(m.document()).parts.size(), 2u);
  EXPECT_EQ(of("underfloor_no_hatch").size(), 1u);
  ok("place_device", {{"kind", "floor_hatch"}, {"position", {1.5 * M, 2 * M, fl}}});
  EXPECT_TRUE(of("underfloor_no_hatch").empty());
  ASSERT_EQ(of("underfloor_unreached").size(), 1u);
  EXPECT_TRUE(checked("underfloor_unreached"));
  EXPECT_TRUE(has(words("construction", "基礎・土台伏図"), "床下"));
  with(json::array({{{"at", {3 * M, 2.5 * M}}, {"width", 600}}}));
  EXPECT_EQ(underfloorReach(m.document()).parts.size(), 1u);
  EXPECT_TRUE(of("underfloor_unreached").empty());
}

// B-13: the sizes of a straight stair, and of one with winders, on the 平面詳細図 and beside the cut stair.
TEST_F(SiteWords, AStairsSizesAreOnTheDetailDrawings) {
  house();
  ObjectId stair;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "stair") stair = o.id;
  ASSERT_FALSE(stair.empty());
  const auto spec = stairInWorld(m.document(), *m.document().find(stair));
  ASSERT_TRUE(spec);
  const auto flights = stairFlights(*spec);
  ASSERT_EQ(flights.size(), 1u);
  EXPECT_NEAR(flights[0].length, flights[0].going * flights[0].treads, 0.5);
  EXPECT_NEAR(flights[0].along.X(), 1, 1e-6);
  const std::string plan = words("construction", "1FL 平面詳細図");
  EXPECT_TRUE(has(plan, flightWords(flights[0]))) << flightWords(flights[0]) << "\n" << plan;
  EXPECT_TRUE(has(plan, riserWords(*spec))) << plan;
  EXPECT_FALSE(has(words("submit", ""), flightWords(flights[0])));
}
