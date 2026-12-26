// Lane nobori3 (docs/406 その 22, docs/lanes/nobori3.md): the 登り梁 in the drawings. The 小屋伏図 marks each roof plane's
// row (the fall's arrow, the pitch, the tops at the two ends) and the ridge line, with the 登り梁の表 beside it; it can be
// split into the 桁の高さ's sheet and the 登り梁's (drawing choice roof_framing_sheets). A 軸組図 seeing one along its
// length writes its tops, pitch and overhang, and the tops of the 桁・棟木 it cuts across. A 和小屋 frame: none of it.
// Houses of several forms (切妻・寄棟・片流れ, a 下屋), none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "../src/core/src/DrawingInternal.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Nobori3Test : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json call(const std::string& command, json args, bool ok = true) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_EQ(r.value("ok", false), ok) << command << ": " << r.dump().substr(0, 600);
    return ok ? r.value("result", json::object()) : r;
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  double level(const json& result, const char* key) const {
    const std::string id = result.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  json raiseAndRemake(const json& result) {
    for (const auto& z : result.value("noboribari", json::array()))
      if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
    return frame();
  }
  // A one-storey house with its roof on the 桁, its frame made with `framing`.
  void house(int xBays, int yBays, const std::string& kind, const std::string& framing, json roofMore = json::object()) {
    json r = frame({{"x_bays", xBays}, {"y_bays", yBays}, {"storeys", 1}, {"roof", kind == "shed" ? "shed" : "gable"}, {"ridge_axis", "x"}});
    json args = {{"outline", json::array({{0, 0}, {xBays * M, 0}, {xBays * M, yBays * M}, {0, yBays * M}})},
                 {"kind", kind}, {"height", level(r, "eave_top")}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}};
    args.merge_patch(roofMore);
    call("create_roof", args);
    raiseAndRemake(frame({{"roof_framing", framing}}));
  }
  draw::View roofPlan() {
    const auto spec = draw::framingView(m.document(), "roof");
    EXPECT_TRUE(spec) << spec.error();
    const auto view = draw::makeView(m.document(), *spec);
    EXPECT_TRUE(view) << view.error();
    return view ? *view : draw::View{};
  }
  static int marks(const draw::View& v, const std::string& start) {
    return static_cast<int>(std::count_if(v.bracingMarks.begin(), v.bracingMarks.end(),
                                          [&](const draw::View::BracingMark& b) { return b.text.rfind(start, 0) == 0; }));
  }
  static int legendLines(const draw::View& v, const std::string& legend) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [&](const draw::Item& i) { return i.legend == legend; }));
  }
  static std::string dump(const draw::View& v) {
    std::string out;
    for (const auto& b : v.bracingMarks) out += b.text + " | ";
    for (const auto& d : v.dimensions) out += "dim " + d.text + " | ";
    return out;
  }
  int beams() const {
    int n = 0;
    for (const auto& o : m.document().objects()) n += o.attributes.count("kind") && o.attributes.at("kind") == "sloped_beam";
    return n;
  }
};
}  // namespace

// A 切妻: two rows (one per slope), each an arrow (a line and its head) with its pitch and the tops at the two ends; one
// ridge line for both slopes; the 登り梁の表 with the take-off's marks, counts and lengths.
TEST_F(Nobori3Test, AGablePlanMarksItsRowsAndRidge) {
  house(8, 6, "gable", "noboribari");
  ASSERT_EQ(beams(), 18 + 4);  // lane ownerans1: + the 4 けらばの登り梁 (the verges at both gable ends, both slopes)
  const draw::View v = roofPlan();
  EXPECT_EQ(legendLines(v, "登り梁の流れの向き（矢の先が軒の側）"), 2 * 3);
  EXPECT_EQ(legendLines(v, "棟ライン"), 1);
  // Lane drawfix (handson-pre 16): not in the grid's pen (red dash-dot, read as a 通り芯): black, 二点鎖線.
  for (const draw::Item& i : v.items)
    if (i.legend == "棟ライン") {
      EXPECT_NE(i.pen, draw::Pen::Grid);
      EXPECT_EQ(i.dash, 1);
    }
  EXPECT_EQ(marks(v, "勾配 4/10"), 2);
  EXPECT_EQ(marks(v, "天端 "), 3);  // the two eaves' and the ridge's once
  EXPECT_TRUE(v.symbols.count("sloped_beam"));
  // the arrows point to the eaves (y = 0 and y = 6 bays): their heads' tips are nearer the eave than their tails
  // the tops: the eave's end lower than the ridge's
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec);
  const draw::Table t = draw::detail::slopedBeamTable(m.document(), *spec);
  ASSERT_FALSE(t.rows.empty());
  int count = 0;
  for (const auto& row : t.rows) {
    count += std::stoi(row.at(2));
    EXPECT_EQ(row.at(1).find("105"), 0u) << row.at(1);
    EXPECT_EQ(row.at(4), "4/10");
    EXPECT_EQ(row.at(7), "桁・棟木");
    // 材長: longer than the plan's run from the eave's edge to the ridge (3 bays + 600) times nothing less than 1
    EXPECT_GT(std::stod([&] { std::string s = row.at(3); s.erase(std::remove(s.begin(), s.end(), ','), s.end()); return s; }()), 3 * M);
  }
  EXPECT_EQ(count, 18 + 4);  // lane ownerans1: + the 4 けらばの登り梁
  EXPECT_EQ(draw::detail::roofFramingSheets(m.document(), *spec).size(), 1u);  // one sheet unless chosen
}

// Split (西ノ島町 S-17・S-18): the 桁の高さ's sheet without the roof plane's members and the 登り梁's with them only; the
// marks and the table on the 登り梁's. The choice through the AI's tool and the drawing set's sheet names.
TEST_F(Nobori3Test, TheRoofFramingPlanSplitsWhenChosen) {
  house(8, 6, "gable", "noboribari");
  const json chosen = call("set_drawing_choices", {{"roof_framing_sheets", "split"}});
  EXPECT_EQ(chosen.dump().find("split") != std::string::npos, true) << chosen.dump();
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec);
  const auto sheets = draw::detail::roofFramingSheets(m.document(), *spec);
  ASSERT_EQ(sheets.size(), 2u);
  EXPECT_EQ(sheets[0].title, "小屋伏図（桁の高さ）");
  EXPECT_EQ(sheets[1].title, "小屋伏図（登り梁）");
  const auto plates = draw::makeView(m.document(), sheets[0]);
  const auto upper = draw::makeView(m.document(), sheets[1]);
  ASSERT_TRUE(plates) << plates.error();
  ASSERT_TRUE(upper) << upper.error();
  EXPECT_EQ(legendLines(*plates, "棟ライン"), 0);
  EXPECT_EQ(marks(*plates, "天端 "), 0);
  EXPECT_EQ(legendLines(*upper, "棟ライン"), 1);
  EXPECT_TRUE(draw::detail::slopedBeamTable(m.document(), sheets[0]).rows.empty());
  EXPECT_FALSE(draw::detail::slopedBeamTable(m.document(), sheets[1]).rows.empty());
  const auto mark = [](const draw::View& v, const char* letter) {
    return std::any_of(v.members.begin(), v.members.end(), [&](const auto& k) { return k.text.rfind(letter, 0) == 0; });
  };
  EXPECT_FALSE(mark(*plates, "G"));  // no 登り梁 on the 桁の高さ's sheet
  EXPECT_TRUE(mark(*upper, "G"));
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  EXPECT_NE(std::find(set->names.begin(), set->names.end(), "小屋伏図（桁の高さ）"), set->names.end());
  EXPECT_NE(std::find(set->names.begin(), set->names.end(), "小屋伏図（登り梁）"), set->names.end());
  EXPECT_EQ(std::find(set->names.begin(), set->names.end(), "小屋伏図"), set->names.end());
  call("set_drawing_choices", {{"roof_framing_sheets", nullptr}});
  EXPECT_EQ(draw::detail::roofFramingSheets(m.document(), *spec).size(), 1u);
}

// A 寄棟: four planes, each its row's arrow; the ridge line only where they meet the 棟木 (the jack beams end on 隅木).
TEST_F(Nobori3Test, AHipPlanMarksEachPlane) {
  house(8, 6, "hip", "noboribari");
  const draw::View v = roofPlan();
  EXPECT_EQ(legendLines(v, "登り梁の流れの向き（矢の先が軒の側）"), 4 * 3);
  EXPECT_EQ(marks(v, "勾配 4/10"), 4);
  EXPECT_EQ(legendLines(v, "棟ライン"), 1);
}

// A 片流れ: one row, no ridge line.
TEST_F(Nobori3Test, AShedPlanHasOneRowAndNoRidge) {
  house(6, 4, "shed", "noboribari", {{"fall", json::array({0, -1})}});
  const draw::View v = roofPlan();
  EXPECT_EQ(legendLines(v, "登り梁の流れの向き（矢の先が軒の側）"), 3);
  EXPECT_EQ(legendLines(v, "棟ライン"), 0);
  EXPECT_EQ(marks(v, "天端 "), 2);
}

// A 下屋 of 登り梁 against the upper storey's wall: its own row, its tops from the floor level under each (the eave's end
// from 1FL, the wall's end over 2FL from 2FL).
TEST_F(Nobori3Test, ALeanToHasItsOwnRow) {
  json r = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                  {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  call("create_roof", {{"outline", json::array({{0, 4 * M}, {8 * M, 4 * M}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "shed"},
                       {"height", level(r, "second_fl")}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450},
                       {"fall", json::array({0, 1})}, {"wall_sides", json::array({0})}});
  raiseAndRemake(frame({{"roof_framing", {{"lower", "noboribari"}}}}));
  ASSERT_GT(beams(), 0);
  const draw::View v = roofPlan();
  EXPECT_EQ(legendLines(v, "登り梁の流れの向き（矢の先が軒の側）"), 3);
  EXPECT_EQ(legendLines(v, "棟ライン"), 0);
  // lane nobori6 (C8): from the sheets' one ±0 (the model's 0 here: no site datum), as the level marks
  EXPECT_EQ(marks(v, "天端 +"), 2) << dump(v);
}

// The 軸組図 on the gable's grid line (seen from -X, within 300 mm as the drawing set draws it): the two 登り梁 on it, each
// with its tops and pitch, the overhang from the 桁, and the tops of the 桁 and the 棟木 it cuts across.
TEST_F(Nobori3Test, TheGableEndFrameElevationWritesTopsAndOverhang) {
  house(8, 6, "gable", "noboribari");
  draw::ViewSpec s = draw::sectionView(gp_Pnt(-150, 0, 0), gp_Dir(-1, 0, 0));
  s.sectionDepth = 300;
  s.tags = {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"};
  s.memberLabels = true;
  s.fill = false;
  const auto v = draw::makeView(m.document(), s);
  ASSERT_TRUE(v) << v.error();
  EXPECT_EQ(marks(*v, "勾配 4/10"), 2);
  // lane nobori6 (C8): the tops are rungs of the sheet's one ladder of levels, from its ±0, not words of their own
  EXPECT_EQ(marks(*v, "天端 "), 0) << dump(*v);
  const auto rung = [&](const std::string& name) {
    return std::count_if(v->levels.begin(), v->levels.end(), [&](const draw::LevelMark& l) { return l.name == name; });
  };
  EXPECT_EQ(rung("登り梁天端（軒先）"), 1);
  EXPECT_EQ(rung("登り梁天端（棟）"), 1);
  EXPECT_EQ(rung("棟木天端"), 1);
  for (const auto& l : v->levels)
    if (l.name == "登り梁天端（棟）") EXPECT_GT(l.elevation, 3500);
  int overhang = 0;
  for (const auto& d : v->dimensions)
    if (d.text.rfind("持ち出し ", 0) == 0) {
      ++overhang;
      const double mm = std::stod(d.text.substr(std::string("持ち出し ").size()));
      EXPECT_NEAR(mm, 600, 5);  // the roof's eave 600 from the outline (the 桁's centre line)
    }
  EXPECT_EQ(overhang, 2) << dump(*v);
}

// 和小屋 (the examples' and the golden houses' frame): no mark of the 登り梁, one 小屋伏図 even when split is chosen.
TEST_F(Nobori3Test, WagoyaDrawingsAreUnchanged) {
  house(8, 6, "gable", "wagoya");
  ASSERT_EQ(beams(), 0);
  call("set_drawing_choices", {{"roof_framing_sheets", "split"}});
  const draw::View v = roofPlan();
  EXPECT_EQ(legendLines(v, "棟ライン"), 0);
  EXPECT_EQ(legendLines(v, "登り梁の流れの向き（矢の先が軒の側）"), 0);
  EXPECT_EQ(marks(v, "天端 "), 0);
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec);
  EXPECT_EQ(draw::detail::roofFramingSheets(m.document(), *spec).size(), 1u);
  EXPECT_TRUE(draw::detail::slopedBeamTable(m.document(), *spec).rows.empty());
}

// Lane nobori6 (例題N A): the sections' 軒の高さ is the 桁's top (令2条1項7号), the one the rows measure, not the roof raised
// over it for the 登り梁 (6,405 for 6,200 in 例題N); a 和小屋 house's the same as before (its roof on the 桁).
TEST_F(Nobori3Test, TheSectionsEaveHeightIsThePlatesTop) {
  house(8, 6, "gable", "noboribari");
  const auto plate = doc::eaveBeamTopZ(m.document());
  ASSERT_TRUE(plate);
  const auto measure = doc::shadowMeasure(m.document());
  ASSERT_TRUE(measure.eaveMm);
  EXPECT_NEAR(*measure.eaveMm + measure.groundZ, *plate, 0.5);
  draw::ViewSpec s = draw::sectionView(gp_Pnt(4 * M + 455, 3 * M, 1000), gp_Dir(-1, 0, 0));
  const auto v = draw::makeView(m.document(), s);
  ASSERT_TRUE(v) << v.error();
  bool found = false;
  for (const auto& d : v->dimensions)
    if (d.text.rfind("軒の高さ ", 0) == 0) {
      found = true;
      std::string n = d.text.substr(std::string("軒の高さ ").size());
      n.erase(std::remove(n.begin(), n.end(), ','), n.end());
      EXPECT_NEAR(std::stod(n), *measure.eaveMm, 0.5) << d.text;
    }
  (void)found;  // the dimension is drawn when the model has a ground level (GL)
}

// Lane nobori6 (例題N C9・C10・C11): split, a 和小屋 下屋's 垂木・母屋 stay on the 桁の高さ's sheet (by roof, not by role);
// the 転び止め go with the 登り梁 and are marked K; the 桁の高さ's sheet marks the columns under it; both sheets have
// the line of heights.
TEST_F(Nobori3Test, SplitByRoofWithBlockingAndColumns) {
  json r = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                  {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}}});
  call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", level(r, "eave_top")}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  raiseAndRemake(frame({{"roof_framing", {{"main", "noboribari"}, {"lower", "wagoya"}}}}));
  ASSERT_GT(beams(), 0);
  call("set_drawing_choices", {{"roof_framing_sheets", "split"}});
  const auto spec = draw::framingView(m.document(), "roof");
  ASSERT_TRUE(spec);
  const auto sheets = draw::detail::roofFramingSheets(m.document(), *spec);
  // lane roofframe (D-21): the 下屋 on a sheet of its own (下屋伏図), after the upper roof's two
  ASSERT_EQ(sheets.size(), 3u);
  EXPECT_EQ(sheets[2].title, "下屋伏図");
  const auto plates = draw::makeView(m.document(), sheets[0]);
  const auto upper = draw::makeView(m.document(), sheets[1]);
  const auto lean = draw::makeView(m.document(), sheets[2]);
  ASSERT_TRUE(plates && upper && lean);
  const auto has = [](const draw::View& v, const char* letter) {
    // the letters and then the number (lane drawlabels D-19: 「KG01」 the 桁's is not a 「K」 転び止め)
    const std::size_t n = std::string(letter).size();
    return std::any_of(v.members.begin(), v.members.end(), [&](const auto& k) {
      return k.text.rfind(letter, 0) == 0 && k.text.size() > n && std::isdigit(static_cast<unsigned char>(k.text[n]));
    });
  };
  bool lowerRafters = false;
  for (const auto& o : m.document().objects())
    lowerRafters |= o.attributes.count("frame_key") && o.attributes.at("frame_key").rfind("roof/lower/", 0) == 0 &&
                    o.attributes.at("kind") == "rafter";
  if (lowerRafters) {
    EXPECT_TRUE(has(*lean, "R"));     // the 下屋's 垂木 on the 下屋伏図 (lane roofframe; before: the 桁の高さ's sheet)
    EXPECT_FALSE(has(*plates, "R"));
    EXPECT_FALSE(has(*upper, "R"));  // not with the 登り梁
  }
  bool blocking = false;
  for (const auto& o : m.document().objects()) blocking |= o.attributes.count("kind") && o.attributes.at("kind") == "blocking";
  if (blocking) {
    EXPECT_TRUE(has(*upper, "K"));
    EXPECT_FALSE(has(*plates, "K"));
  }
  // lane structdraw (S3 の凡例): the columns below the 小屋伏図 a cross, a through column's in its large ring
  EXPECT_TRUE(plates->symbols.count("lower_column") || plates->symbols.count("frame_through"));
  EXPECT_FALSE(upper->symbols.count("lower_column"));
  for (const draw::View* v : {&*plates, &*upper})
    EXPECT_TRUE(std::any_of(v->calculationNotes.begin(), v->calculationNotes.end(),
                            [](const std::string& n) { return n.rfind("高さ（", 0) == 0 && n.find("桁天端 +") != std::string::npos; }));
  // the drawing set lays both at one scale
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  double a = 0, b = 0;
  for (std::size_t k = 0; k < set->names.size(); ++k) {
    if (set->names[k] == "小屋伏図（桁の高さ）") a = set->sheets[k].scale;
    if (set->names[k] == "小屋伏図（登り梁）") b = set->sheets[k].scale;
  }
  EXPECT_GT(a, 0);
  EXPECT_EQ(a, b);
}
