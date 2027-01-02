// Lane workset2 (docs/lanes/workset2.md): the construction sets of the examples F, J, K and N read as a carpenter and the site's
// manager would: what could not be built as drawn is found and told (SiteFitFraming.cpp), and what they had to ask is written.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkHeights.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct Workset2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void open(const std::string& name) {
    const Status s = loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr");
    ASSERT_TRUE(s) << s.message();
  }
  ObjectId member(const char* role, const gp_Pnt& a, const gp_Pnt& b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b;
    s.section.width = width, s.section.depth = depth;
    s.role = role;
    s.materialClass = "timber";
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  std::vector<SiteFit> of(const std::string& kind) const {
    std::vector<SiteFit> out;
    for (SiteFit& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(std::move(f));
    return out;
  }
  std::string text(const std::string& kind) const {
    std::string out;
    for (const SiteFit& f : of(kind)) out += f.text + "\n";
    return out;
  }
  std::string notes(const std::string& preset, const std::string& zone = {}) const {
    auto spec = *draw::framingView(m.document(), preset, "", false, {});
    spec.paperScale = 50;
    spec.workInFull = true;
    spec.roofZone = zone;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    std::string out;
    if (v)
      for (const std::string& n : v->calculationNotes) out += n + "\n";
    return out;
  }
};
}  // namespace

// A post cut to a deeper beam's end, under a beam that runs on over it.
TEST_F(Workset2, APostThatDoesNotReachTheBeamRunningOnIsTold) {
  member("rim_beam", {0, 0, 3000}, {4000, 0, 3000}, 105, 240);          // its underside at 2,880
  member("floor_beam", {1000, 0, 2985}, {1000, 3000, 2985}, 105, 270);  // its underside at 2,850, ending on the line
  member("column", {1000, 0, 0}, {1000, 0, 2850}, 105, 105);
  member("column", {3000, 0, 0}, {3000, 0, 2880}, 105, 105);  // this one takes the beam
  ASSERT_EQ(of("column_short").size(), 1u);
  EXPECT_TRUE(has(text("column_short"), "柱 1 本") && has(text("column_short"), "胴差の下端に 30 mm")) << text("column_short");
  EXPECT_TRUE(of("column_short").front().elsewhere);
}
TEST_F(Workset2, APostUnderABeamThatRunsOnIsNotTold) {
  member("rim_beam", {0, 0, 3000}, {4000, 0, 3000}, 105, 240);
  member("floor_beam", {1000, 0, 2985}, {1000, 3000, 2985}, 105, 270);
  member("column", {1000, 0, 0}, {1000, 0, 2880}, 105, 105);
  EXPECT_TRUE(of("column_short").empty()) << text("column_short");
}

TEST_F(Workset2, AStudWithNothingOverItIsTold) {
  member("sill", {0, 0, 60}, {3000, 0, 60}, 105, 105);
  member("stud", {500, 0, 120}, {500, 0, 2700}, 30, 105);
  member("stud", {1500, 0, 120}, {1500, 0, 2700}, 30, 105);
  member("roof_beam", {1500, -500, 2820}, {1500, 500, 2820}, 105, 240);  // over the second one
  ASSERT_EQ(of("stud_no_top").size(), 1u);
  EXPECT_TRUE(has(text("stud_no_top"), "間柱 1 本")) << text("stud_no_top");
  member("eave_beam", {0, 0, 2820}, {3000, 0, 2820}, 105, 240);
  EXPECT_TRUE(of("stud_no_top").empty()) << text("stud_no_top");
}

TEST_F(Workset2, ALintelWithNothingUnderItsEndIsTold) {
  member("column", {0, 0, 0}, {0, 0, 2800}, 105, 105);
  member("lintel", {52, 0, 2050}, {900, 0, 2050}, 45, 105);
  ASSERT_EQ(of("opening_no_post").size(), 1u);
  EXPECT_TRUE(has(text("opening_no_post"), "まぐさ 1 本")) << text("opening_no_post");
  member("stud", {915, 0, 0}, {915, 0, 2050}, 30, 105);
  EXPECT_TRUE(of("opening_no_post").empty()) << text("opening_no_post");
}

TEST_F(Workset2, AShortBeamOnTheSideOfAThroughColumnIsTold) {
  member("through_column", {0, 0, 0}, {0, 0, 5900}, 120, 120);
  member("eave_beam", {-450, 0, 5600}, {0, 0, 5600}, 105, 180);
  ASSERT_EQ(of("stub_beam").size(), 1u);
  EXPECT_TRUE(has(text("stub_beam"), "桁 1 本") && has(text("stub_beam"), "450 mm")) << text("stub_beam");
  std::string plan;
  for (const std::string& n : siteFitNotes(siteFits(m.document()), "小屋伏図")) plan += n + "\n";
  EXPECT_TRUE(has(plan, "持ち出す短い桁")) << plan;
  member("column", {-450, 0, 3000}, {-450, 0, 5510}, 105, 105);
  EXPECT_TRUE(of("stub_beam").empty()) << text("stub_beam");
}

TEST_F(Workset2, ARafterWithASupportLeftOutIsTold) {
  for (const double y : {0.0, 910.0, 1820.0, 2730.0, 3640.0}) {
    const double z = 3000 + 0.4 * y;
    member(y == 0 ? "eave_beam" : y == 3640 ? "ridge" : "purlin", {y == 1820 ? 1500.0 : -500.0, y, z - 60}, {3000, y, z - 60}, 105, 120);
  }
  const double up = 22.5 * std::sqrt(1.16);  // the rafter's axis over its underside
  for (const double x : {0.0, 455.0, 910.0, 2000.0, 2455.0}) member("rafter", {x, 0, 3000 + up}, {x, 3640, 3000 + 1456 + up}, 45, 45);
  ASSERT_EQ(of("rafter_span").size(), 1u) << text("rafter_span");
  EXPECT_TRUE(has(text("rafter_span"), "垂木 3 本") && has(text("rafter_span"), "1820 mm")) << text("rafter_span");
}

TEST_F(Workset2, ARoofBeamHigherThanItsReceiverIsTold) {
  member("rim_beam", {0, 0, 3000}, {0, 4000, 3000}, 105, 240);   // top 3,120
  member("roof_beam", {52, 1000, 3040}, {1820, 1000, 3040}, 105, 240);  // top 3,160
  member("roof_beam", {52, 2000, 3000}, {1820, 2000, 3000}, 105, 240);
  ASSERT_EQ(of("beam_over_receiver").size(), 1u);
  EXPECT_TRUE(has(text("beam_over_receiver"), "小屋梁 1 本") && has(text("beam_over_receiver"), "40 mm 高い")) << text("beam_over_receiver");
}

TEST_F(Workset2, ACeilingHatchUnderABeamIsTold) {
  member("roof_beam", {0, 1000, 2920}, {4000, 1000, 2920}, 105, 240);  // its underside 100 over the ceiling
  ASSERT_TRUE(m.placeDevice("ceiling_hatch", gp_Pnt(1000, 1000, 2700), gp_Dir(0, 0, -1), "450×450"));
  ASSERT_EQ(of("ceiling_hatch_beam").size(), 1u);
  EXPECT_TRUE(has(text("ceiling_hatch_beam"), "小屋梁") && has(text("ceiling_hatch_beam"), "100 mm")) << text("ceiling_hatch_beam");
  Modeler clear;
  Modeler::MemberSpec s;
  s.start = {0, 1000, 2920}, s.end = {4000, 1000, 2920};
  s.section.width = 105, s.section.depth = 240;
  s.role = "roof_beam";
  ASSERT_TRUE(clear.createMember(s));
  ASSERT_TRUE(clear.placeDevice("ceiling_hatch", gp_Pnt(1000, 1455, 2700), gp_Dir(0, 0, -1), "450×450"));
  for (const SiteFit& f : siteFits(clear.document())) EXPECT_NE(f.kind, "ceiling_hatch_beam") << f.text;
}

// The examples as they are saved: each found where the readers found it, and on the sheet it belongs to.
TEST_F(Workset2, TheExamplesPlacesAreFound) {
  open("n");
  EXPECT_TRUE(has(text("column_short"), "柱 6 本")) << text("column_short");
  EXPECT_TRUE(of("stub_beam").empty()) << text("stub_beam");  // (lane frameends1: its 桁 run on under the verges as one timber; the test above has one)
  EXPECT_TRUE(has(text("beam_over_receiver"), "40 mm")) << text("beam_over_receiver");
  EXPECT_FALSE(of("stair_edge_open").empty());
  EXPECT_EQ(of("tatami_thickness").size(), 1u) << text("tatami_thickness");
  EXPECT_EQ(of("ceiling_at_beams").size(), 1u);
  EXPECT_EQ(of("insulation_no_layer").size(), 1u) << text("insulation_no_layer");
  EXPECT_TRUE(of("stud_no_top").empty()) << text("stud_no_top");
  const auto on = [&](const std::string& sheet) {
    std::string all;
    for (const std::string& n : siteFitNotes(siteFits(m.document()), sheet)) all += n + "\n";
    return all;
  };
  EXPECT_TRUE(has(on("2階床伏図"), "通る胴差の下端に")) << on("2階床伏図");
  EXPECT_FALSE(has(on("小屋伏図"), "持ち出す短い桁")) << on("小屋伏図");
  EXPECT_TRUE(has(on("2FL 平面詳細図"), "手すりも腰壁も")) << on("2FL 平面詳細図");
  static const std::set<std::string> kNew = {"column_short", "stub_beam", "beam_over_receiver", "stair_edge_open", "tatami_thickness", "ceiling_at_beams", "insulation_no_layer"};
  for (const SiteFit& f : siteFits(m.document()))
    if (kNew.count(f.kind)) EXPECT_FALSE(siteFitTitle(m.document(), f).rfind("納まらない所", 0) == 0) << f.kind;
}
TEST_F(Workset2, TheInnerStudsOfTheOneStoreyHouseAreFound) {
  open("j");
  EXPECT_FALSE(of("stud_no_top").empty());
  EXPECT_FALSE(of("ceiling_hatch_beam").empty());
  EXPECT_TRUE(of("stair_edge_open").empty() && of("tatami_thickness").empty() && of("column_short").empty()) << text("column_short");
}

// The 母屋 goes on past the end of a ridge that stops short (例題K, its frame made again): no rafter is left with a long span.
TEST_F(Workset2, ThePurlinGoesOnPastTheRidgesEnd) {
  open("k");
  // (The example was saved again with its frame made anew, lane examplefix5: right as it is, and the same made once more.)
  EXPECT_TRUE(of("rafter_span").empty()) << text("rafter_span");
  const auto count = [&](const char* kind) {
    int n = 0;
    for (const Object& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == kind) ++n;
    return n;
  };
  const int ridges = count("ridge"), purlins = count("purlin");
  std::string id;
  for (const Object& o : m.document().objects())
    if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) id = o.id;
  ok("generate_frame", {{"replace", id}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(count("ridge"), ridges);
  EXPECT_EQ(count("purlin"), purlins);
  EXPECT_TRUE(of("rafter_span").empty()) << text("rafter_span");
}

// What was asked for and is written now.
TEST_F(Workset2, TheHeightsOfTheLowerRoofAreWritten) {
  open("f");
  const std::string lower = notes("roof", "lower");
  EXPECT_TRUE(has(lower, "垂木掛け ")) << lower;
  EXPECT_TRUE(has(lower, "垂木の割付（芯の位置）：") && has(lower, " から @")) << lower;
  std::string rows;
  for (const auto& r : heightTable(m.document()).rows) rows += r.front() + "\n";
  EXPECT_TRUE(has(rows, "下屋の桁の上端") && has(rows, "下屋の垂木掛けの上端") && has(rows, "棟木の上端") && has(rows, "の下端")) << rows;
  EXPECT_TRUE(has(absentEavesNote(m.document()), "雨押え")) << absentEavesNote(m.document());
}
TEST_F(Workset2, TheHipsHeightsAndNoGasWhereThereIsNone) {
  open("j");
  const std::string roof = notes("roof");
  EXPECT_TRUE(has(roof, "斜めの材の上端") && has(roof, "隅木")) << roof;
  const std::string base = notes("foundation");
  EXPECT_FALSE(pipeSleeveTable(m.document()).rows.empty());  // (told in the table of the sleeves since lane elevparts1)
  EXPECT_FALSE(has(base, "ガス")) << base;
  EXPECT_FALSE(has(absentEavesNote(m.document()), "雨押え"));
}

// A void is crossed on its own storey's 平面詳細図 and told on the one under it.
TEST_F(Workset2, TheVoidIsOnBothDetailPlans) {
  open("k");
  const auto sheets = [&](double floor, const char* title) {
    draw::ViewSpec plan = draw::planView(floor + 1100);
    plan.depth = 1500;
    plan.excludeTags = planExcludedTags();
    int told = 0, crossed = 0;
    for (const auto& s : planDetailSheets(m.document(), plan, title, 50, "A3"))
      for (const auto& i : s.view.items) {
        if (i.kind == draw::Item::Kind::Text && i.text == "上部吹抜け") ++told;
        if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Hidden && i.points.size() == 2 && std::abs(i.points[0].X() - i.points[1].X()) > 2000 &&
            std::abs(i.points[0].Y() - i.points[1].Y()) > 2000)
          ++crossed;
      }
    return std::pair{told, crossed};
  };
  double first = 0, second = 0;
  for (const auto& l : m.levels()) {
    if (floorLevelStorey(l.name) == 1) first = l.elevation;
    if (floorLevelStorey(l.name) == 2) second = l.elevation;
  }
  EXPECT_EQ(sheets(first, "1FL 平面詳細図"), (std::pair{1, 0}));
  EXPECT_EQ(sheets(second, "2FL 平面詳細図"), (std::pair{0, 2}));
}

// A beam across the line a framing plan is parted at has its mark on both parts (例題K's 2階床伏図).
TEST_F(Workset2, ABeamOverThePartsLineHasItsMarkOnBoth) {
  open("k");
  auto spec = *draw::framingView(m.document(), "second_floor", "", true, {});
  spec.paperScale = 50;
  spec.workInFull = true;
  const auto marks = [&](double v0, double v1) {
    spec.window = std::array<double, 4>{-2000, v0, 12000, v1};
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    std::map<std::string, int> out;
    if (v)
      for (const auto& k : v->parts) ++out[k.text.substr(0, k.text.find(' '))];  // (a row of the same: 「… 2本」)
    return out;
  };
  const double line = 4300;
  spec.window.reset();
  const auto whole = draw::makeView(m.document(), spec);
  ASSERT_TRUE(whole);
  std::set<std::string> across;
  for (const auto& k : whole->parts) {  // lane plainframe1: the 部材符号表's marks
    double v0 = 1e300, v1 = -1e300;
    for (const auto& p : k.body) v0 = std::min(v0, p.Y()), v1 = std::max(v1, p.Y());
    if ((k.role == "floor_beam" || k.role == "rim_beam") && v0 < line - 1000 && v1 > line + 1000) across.insert(k.text.substr(0, k.text.find(' ')));
  }
  ASSERT_FALSE(across.empty());
  const auto low = marks(-3000, line), high = marks(line, 14000);
  for (const std::string& t : across) EXPECT_TRUE(low.count(t) && high.count(t)) << t << " " << low.count(t) << high.count(t);
}

// A room with its unit bath and as much again beside it is drawn; the ends of a wall under a sloped ceiling have their heights.
TEST_F(Workset2, TheWashroomWithTheBathInItAndTheSlopedWallsAreDrawn) {
  open("n");
  std::set<std::string> dims;
  std::string words;
  for (const InteriorDetailSheet& s : interiorDetailSheets(m.document(), "A3")) {
    for (const auto& d : s.view.dimensions) dims.insert(d.text);
    for (const auto& i : s.view.items)
      if (i.kind == draw::Item::Kind::Text) words += i.text + "\n";
    for (const auto& n : s.view.calculationNotes) words += n + "\n";
  }
  EXPECT_TRUE(dims.count("CH=4,077") && dims.count("CH=2,673"));
  EXPECT_FALSE(dims.count("平均CH=3,375"));
  EXPECT_FALSE(has(words, "ユニットバスの室は描いていません")) << words.substr(0, 300);
  const draw::Table finish = scheduleTable(m.document(), 3);
  bool range = false;
  for (const auto& n : finish.notes) range |= has(n, "低い所 2673〜高い所 4077");
  EXPECT_TRUE(range);
}
