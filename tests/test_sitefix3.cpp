// Lane sitefix3 (docs/lanes/sitefix3.md): the construction set as the people on the site need its words: no pointer to a sheet
// that is not in it (B-1), what is left before the work in one place (B-2, B-9), the 品番 (B-10), why a sheet is not there
// (B-11), the underfloor nobody can reach (B-12), the stairs' sizes (B-13). The application's sheets stay as they were.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/StairWork.h"
#include "sbr/doc/SubmissionSet.h"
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
    std::string south;  // the wall of 1FL along y = 0
    const auto southOf = [&](const json& id) {
      const Bnd_Box box = m.document().worldBounds(*m.document().find(id.get<std::string>()));
      return box.CornerMax().Y() < 400 && box.CornerMax().X() - box.CornerMin().X() > 3000;
    };
    for (const double z : {500.0, 3400.0}) {
      const json walls = ok("create_wall", {{"points", ring}, {"type", "exterior_siding"}, {"height", 2600}, {"base", z}});
      for (const auto& id : walls.at("ids"))
        if (z < 1000 && southOf(id)) south = id;
    }
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1500}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"height", 6000}, {"pitch", 4}, {"eave", 600}});
    ok("create_slab", {{"outline", plan}, {"top", 500}, {"thickness", 24}});
    for (const double z : {500.0, 3400.0})
      ok("create_room", {{"at", {5600, 1200}}, {"base", z}, {"name", z < 1000 ? "居間" : "寝室"}});
    ok("create_stair", {{"path", {{800, 2700}, {4400, 2700}}}, {"base", 500}, {"rise", 2900}, {"width", 900}});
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
  EXPECT_EQ(withinWorkSet("最大 88.8（構造詳細図（柱の小径・有効細長比）による）", none), "最大 88.8");
  draw::Table t{"仕様表", {"事項", "内容", "詳しくは"}, {{"柱", "105 角", "構造詳細図（柱の小径・有効細長比）"}, {"壁", "筋かい", "壁量計算表・耐力壁配置図"}}, {}};
  withinWorkSet(t, {"耐力壁配置図（1階）"});
  EXPECT_EQ(t.rows[0][2], "―");
  EXPECT_EQ(t.rows[1][2], "耐力壁配置図");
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
  for (const auto& f : checkDrawingSetContents(m.document(), work)) EXPECT_FALSE(f.kind == "sheet_reference_missing" && !constructionSheet(f.other).in) << f.text;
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
  EXPECT_TRUE(has(list, "着工前に確かめる事"));  // (lane plainframe1 (10): the 基礎伏図 has no open words, and so no line of where their list is)
  for (const char* purpose : {"submit", "all", "keep"}) EXPECT_FALSE(has(words(purpose, ""), kBeforeWorkTitle)) << purpose;
}

// B-10: the 品番 of the 建具表, not chosen, is in 「着工前に確かめる事」 (lane plainplan1: the sheet does not print 未入力), and no opening without its fitting's name.
TEST_F(SiteWords, TheJoineryScheduleSaysTheProductIsNotChosen) {
  house();
  EXPECT_TRUE(has(words("construction", kBeforeWorkTitle), "品番"));
  EXPECT_FALSE(has(words("construction", "建具表"), "未入力"));
  EXPECT_FALSE(has(words("submit", "建具表"), "品番"));
  draw::Table t{"建具表", {"符号", "種類", "建具", "幅", "防火設備"}, {{"AW9", "窓", "―", "600", "―"}, {"合計", "", "", "", ""}}, {}};
  joineryForWork(m.document(), t);
  ASSERT_EQ(t.headers[4], "品番");
  EXPECT_EQ(t.rows[0], (std::vector<std::string>{"AW9", "窓", "未入力", "600", "未入力", "―", "―", "―", "―"}));
  EXPECT_EQ(t.headers[7], "材質・仕上げ・金物・網戸");  // lane refcompare5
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
  EXPECT_TRUE(has(words("construction", kBeforeWorkTitle), "床下"));  // lane plainframe1 (10): the list has it, not the 基礎伏図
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
  EXPECT_TRUE(has(words("construction", "A-A 断面詳細図"), riserWords(*spec)));
  EXPECT_FALSE(has(words("submit", ""), flightWords(flights[0])));
}

// The rows of 「着工前に確かめる事」: a table's columns open in the same rows are one line; what a word means and a room's line
// on a drawing are none.
TEST(SiteWordsText, TheRowsOfWhatIsLeftAreShort) {
  const Document empty;
  const draw::Table finishes{"仕上げ表（1/2）", {"室名", "床", "床の下地", "巾木"}, {{"居間", "畳", "未入力", "未入力"}, {"台所", "板", "未入力", "未入力"}}, {}};
  const draw::Table spec{"仕様表", {"区分", "項目", "内容", "状態"}, {{"基礎", "凍結深度との比較", "未入力", "未入力"}}, {}};
  draw::Sheet sheet;
  sheet.scale = 1;
  double y = 200;
  for (const char* text : {"注1　計画高：未入力", "注2　要確認（このままでは納まりません）：戸の下。", "居間 CH=2,400 床 未入力", "未入力：値をまだ入れていない。",
                           "注3　未入力（有るか無いかが決まっていません）：門扉・塀。", "注4　人通口の端は通り芯から。",
                           "注5　要確認（このままでは納まりません）：人通口（F 通り）の中に", "　　　1 本あり。"}) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text;
    i.text = text, i.height = 2.5, i.points = {gp_Pnt2d(10, y -= 10)};
    sheet.items.push_back(i);
  }
  WorkPaper a, b;
  a.number = "A-11", a.name = "仕上げ表", a.tables = {&finishes, &spec};
  b.number = "A-09", b.name = "外構図", b.sheet = &sheet;
  const draw::Table t = beforeWorkTable({a, b}, {{"bolt_in_passage", "人通口（F 通り）の中に 1 本あり"}});
  using Row = std::vector<std::string>;
  EXPECT_EQ(t.rows, (std::vector<Row>{{"要確認", "人通口（F 通り）の中に 1 本あり", "―", "A-09"},
                                      {"要確認", "戸の下", "外構図", "A-09"},  // lane houses3: only SiteFit's own short words are left out
                                      {"未入力", "仕上げ表の「床の下地・巾木」", "居間・台所", "A-11"},
                                      {"未入力", "仕様表の「内容」", "凍結深度との比較", "A-11"},
                                      {"未入力", "計画高", "外構図", "A-09"},
                                      {"未入力", "有るか無いかが決まっていない物", "門扉・塀", "A-09"}}));
}

// Lane jointdraw1: one decision is one row, though the plans and the details say it in their own words; a value drawn by the usual
// example is open where the hardware's list says so, not on every sheet that draws it.
TEST(SiteWordsText, OneDecisionIsOneRow) {
  draw::Sheet sheet;
  sheet.scale = 1;
  double y = 200;
  for (const char* text : {"注1　継手から 200 の所に M12 がある側の材が上木。継手の形は 未入力。", "注2　継手の形・上木と下木の別は 未入力。",
                           "注3　未入力：継手の形・仕口の形・梁端の金物の高さの位置（構造の仕様「継手・仕口の構造方法」）。", "捨てコンクリート 厚さ 未入力", "防湿シート 未入力",
                           "注4　基礎の下（地業）：砕石など 未入力、捨てコンクリート 未入力。", "埋込み 250（未入力のため標準の例）"}) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text;
    i.text = text, i.height = 2.5, i.points = {gp_Pnt2d(10, y -= 10)};
    sheet.items.push_back(i);
  }
  EXPECT_EQ(unfinishedWords(sheet), (std::pair<int, int>{6, 0}));
  WorkPaper paper;
  paper.number = "S-1", paper.name = "図", paper.sheet = &sheet;
  using Row = std::vector<std::string>;
  EXPECT_EQ(beforeWorkTable({paper}, {}).rows,
            (std::vector<Row>{{"未入力", "継手・仕口の形（構造の仕様「継手・仕口の構造方法」）", "上木と下木の別・梁端の金物の高さの位置", "S-1"},
                              {"未入力", "基礎の下（地業）", "砕石など・捨てコンクリート・防湿シート", "S-1"}}));
}

// Lane drawreview5: a table's note broken into lines on its sheet is one: no row cut in the middle, none said twice.
TEST(SiteWordsText, ATablesNoteInTwoLinesIsOneRowEach) {
  const draw::Table members{"部材符号表", {"符号", "名称"}, {{"S01", "間柱"}},
                            {"要確認（このままでは納まりません）：間柱 2 本（Y1 通り）の下端が届いていない（符号表の長さで刻むと短",
                             "い）／間柱 3 本（Y7 通り）の上端が届いていない。", "伏図の符号の後の数は梁せい（mm）です。"}};
  WorkPaper paper;
  paper.number = "S-27", paper.name = "部材符号表", paper.tables = {&members};
  const draw::Table t = beforeWorkTable({paper}, {{"stud_short", "間柱 2 本（Y1 通り）の下端が届いていない（符号表の長さで刻むと短い）"},
                                                  {"stud_short", "間柱 3 本（Y7 通り）の上端が届いていない"}});
  using Row = std::vector<std::string>;
  EXPECT_EQ(t.rows, (std::vector<Row>{{"要確認", "間柱 2 本（Y1 通り）の下端が届いていない（符号表の長さで刻むと短い）", "―", "S-27"},
                                      {"要確認", "間柱 3 本（Y7 通り）の上端が届いていない", "―", "S-27"}}));
}

// C-2, C-3, C-5 on a framed house with a hipped roof whose grid goes on two lines past it.
struct SiteDrawing : testing::Test {
  static constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;
  static inline std::unique_ptr<Modeler> m;
  static inline std::map<std::string, DrawingSet> made;
  static void SetUpTestSuite() {
    m = std::make_unique<Modeler>();
    api::CommandApi api{*m};
    const auto ok = [&](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
      return r.value("result", json::object());
    };
    const json outline = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    // a passage as wide as the opening at its end
    ok("create_wall", {{"points", json::array({{2 * M, 0}, {2 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{2 * M, 2 * M}, {3 * M, 2 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("place_openings", {{"at", {2.5 * M, 2 * M, FL1 + 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    ok("create_room", {{"at", {2.5 * M, M}}, {"base", FL1}, {"name", "廊下"}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "hip"}, {"height", PLATE}, {"pitch", 4}, {"eave", 600}});
    ok("create_room", {{"at", {4.5 * M, 2 * M}}, {"base", FL1}, {"name", "居間"}});
    json args = {{"from_walls", true}};
    args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
    args["preview"] = false;
    const json frame = ok("generate_frame", args);
    ok("generate_foundation", {{"inputs", {{"frame", frame.value("frame", std::string())}}}, {"preview", false}, {"expected_revision", m->history().revision()}});
  }
  static void TearDownTestSuite() { made.clear(), m.reset(); }
  static const draw::Sheet* sheet(const std::string& purpose, const std::string& name) {
    if (!made.count(purpose)) {
      DrawingSetSpec spec;
      spec.paper = "A3";
      spec.purpose = purpose;
      const auto drawn = drawingSet(m->document(), spec);
      EXPECT_TRUE(drawn) << (drawn ? "" : drawn.error());
      made[purpose] = drawn ? *drawn : DrawingSet{};
    }
    const DrawingSet& set = made[purpose];
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (has(set.names[i], name)) return &set.sheets[i];
    ADD_FAILURE() << purpose << ": no " << name;
    return nullptr;
  }
  static bool word(const draw::Sheet& s, const std::string& text) {
    return std::any_of(s.items.begin(), s.items.end(), [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == text; });
  }
};

// C-2: the 伏図 of the construction set has its own length, not that of the grid past the house; the usual one as it was.
TEST_F(SiteDrawing, AFramingPlanHasNoGridLinePastTheBuilding) {
  const draw::Sheet* work = sheet("construction", "基礎伏図");
  const draw::Sheet* usual = sheet("all", "基礎伏図");
  ASSERT_TRUE(work && usual);
  EXPECT_TRUE(word(*work, "5,460"));
  EXPECT_FALSE(word(*work, "7,280"));
  EXPECT_FALSE(word(*work, "X9"));
  EXPECT_TRUE(word(*work, "X7"));
  EXPECT_TRUE(word(*usual, "X9"));
}

// C-3: every mark of a 軸組図 is on something the drawing has (a rafter running away from the line: on the part seen).
TEST_F(SiteDrawing, EveryMarkOfAnElevationIsOnItsMember) {
  gp_Dir west(-1, 0, 0);
  draw::ViewSpec s = draw::sectionView(gp_Pnt(-150, 0, 0), west);
  s.sectionDepth = 300;
  s.tags = {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"};
  s.memberLabels = true;
  s.fill = false;
  const auto off = [&](bool work) {
    s.workInFull = work;
    const auto v = draw::makeView(m->document(), s);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    int away = 0, rafters = 0;
    if (!v) return std::pair{away, rafters};
    for (const auto& mark : v->members) {
      if (mark.role != "rafter" || mark.body.empty()) continue;
      const auto [left, right] = std::minmax_element(mark.body.begin(), mark.body.end(), [](const auto& a, const auto& b) { return a.X() < b.X(); });
      if (right->X() - left->X() > 100.0) continue;  // running along the drawing: seen whole
      ++rafters;
      double y1 = -1e300;  // the highest line drawn within the rafter's width
      for (const draw::Item& i : v->items)
        if (i.pen == draw::Pen::Cut || i.pen == draw::Pen::Visible)
          for (const gp_Pnt2d& p : i.points)
            if (std::abs(p.X() - mark.at.X()) < 40.0) y1 = std::max(y1, p.Y());
      if (mark.at.Y() > y1 + 5.0) ++away;
    }
    return std::pair{away, rafters};
  };
  // Lane plainframe1 (8): a rafter running away from the line is not on the 軸組図 at all, on either set (before: its mark on
  // the part seen on the construction set, beside it on the application's).
  for (const bool work : {true, false}) {
    const auto [away, rafters] = off(work);
    EXPECT_EQ(rafters, 0);
    EXPECT_EQ(away, 0);
  }
}

// C-4: the construction set's 柱頭柱脚金物算定平面図 has the 金物 and the columns' numbers, not the walls', the rooms' or the
// 四分割's words; the application's has them.
TEST_F(SiteWords, TheJointsPlanHasTheJointsOnly) {
  json braces = json::array(), walls = json::array();
  for (const int storey : {1, 2})
    for (const auto& [a, b] : std::vector<std::pair<std::array<int, 2>, std::array<int, 2>>>{{{0, 0}, {1, 0}}, {{5, 4}, {6, 4}}, {{0, 0}, {0, 1}}, {{6, 3}, {6, 4}}}) {
      braces.push_back({{"storey", storey}, {"from", a}, {"to", b}});
      walls.push_back({{"id", "w" + std::to_string(walls.size())}, {"floor", std::to_string(storey)}, {"direction", a[1] == b[1] ? "X" : "Y"},
                       {"spec", "brace_45x90"}, {"start", {a[0] * M, a[1] * M}}, {"end", {b[0] * M, b[1] * M}}, {"height_mm", 2700}, {"verified", true}});
    }
  const std::string id = replaceable("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"braces", braces}}}}).at("levels").at("first_fl");
  for (const auto& l : m.levels())
    if (l.id == id) fl = l.elevation;
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", fl}});
  ok("create_room", {{"at", {3 * M, 2 * M}}, {"base", fl}, {"name", "居間"}});
  json floors = json::array();
  for (const char* f : {"1", "2"})
    floors.push_back({{"id", f}, {"name", std::string(f) + "階"}, {"area_m2", 19.87}, {"weight_kn", 30}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                      {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}});
  ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                          {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", floors}, {"walls", walls}}}});
  draw::ViewSpec s = draw::planView(fl + 1100);
  s.bracingFloor = "1";
  s.columnJoints = true;
  s.paperScale = 100;
  const auto said = [&](bool work) {
    s.workInFull = work;
    const auto v = draw::makeView(m.document(), s);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    std::string all;
    if (!v) return all;
    for (const auto& mark : v->bracingMarks) all += mark.text + "|";
    for (const auto& note : v->calculationNotes) all += note + "|";
    for (const auto& i : v->items) all += i.text + "|";
    return all;
  };
  const std::string work = said(true), usual = said(false);
  // Lane plainframe1 (4): the marks only on every set (before: the application's had the rooms and the side parts' values, the
  // construction set a line of where they are).
  for (const auto* all : {&work, &usual}) {
    for (const char* word : {"居間", "側端", "四分割"}) EXPECT_FALSE(has(*all, word)) << word << "\n" << *all;
    EXPECT_TRUE(has(*all, "(い)")) << *all;
  }
}

// C-5: the room's width is not written again beside an opening as wide as the room.
TEST_F(SiteDrawing, TheSameSizeIsNotWrittenTwice) {
  const draw::Sheet* plan = sheet("construction", "1FL 平面詳細図");
  ASSERT_TRUE(plan);
  int times = 0;
  for (const draw::Item& i : plan->items) times += i.kind == draw::Item::Kind::Text && i.text == "780" ? 1 : 0;
  EXPECT_EQ(times, 1);
}
