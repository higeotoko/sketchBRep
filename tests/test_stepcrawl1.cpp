// Lane stepcrawl1 (docs/lanes/stepcrawl1.md): the 人通口 in the wall between two underfloors of different depths: where it goes in and
// where not, its concrete and its bars against sums by hand, the same answer everywhere, whether a person gets through. Every size
// here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/UnderfloorReach.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct StepCrawl1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string frame, plan;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  // 6 x 4 bays, one storey; `inner`: sills inside, in bays.
  void house(json foundation, std::vector<std::array<int, 4>> inner = {{4, 0, 4, 4}}) {
    json sills = json::array();
    for (const auto& s : inner) sills.push_back({{"from", {s[0], s[1]}}, {"to", {s[2], s[3]}}});
    json in = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}};
    if (!sills.empty()) in["interior_sills"] = sills;
    const json f = ok("generate_frame", {{"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = f.at("frame");
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    foundation["frame"] = frame;
    foundation["passages_auto"] = false;
    plan = ok("generate_foundation", {{"inputs", foundation}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  json again(json inputs) {
    return run("generate_foundation", {{"replace", plan}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  void dig(json inputs) {
    const json r = again(inputs);
    ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 1500);
  }
  static json zone(double x0, double y0, double x1, double y1, double depth, double slope) {
    return {{"outline", json::array({{x0 * M, y0 * M}, {x1 * M, y0 * M}, {x1 * M, y1 * M}, {x0 * M, y1 * M}})}, {"depth", depth}, {"slope", slope}};
  }
  json work() { return ok("check_foundation").at("plans").at(0).at("deep_work"); }
  static json bar(const json& work, const std::string& part, int zone = 1) {
    for (const auto& b : work.at("bars"))
      if (b.at("part") == part && b.at("zone") == zone) return b;
    return json{{"count", -1}, {"bar", "no row"}, {"how", ""}};
  }
  static json passage(double x, double y, double width, double height, double sill = 0, json reinforcement = json()) {
    json p = {{"at", {x * M, y * M}}, {"from", "step"}, {"width", width}, {"height", height}, {"sill", sill}};
    if (!reinforcement.is_null()) p["reinforcement"] = reinforcement;
    return p;
  }
  json made() { return ok("check_foundation").at("plans").at(0).value("step_passages", json::array()); }
  double volume(const std::string& kind) { return ok("check_foundation").at("plans").at(0).at("quantities").at(kind).at("volume_m3"); }
  std::string drawn(const draw::View& v) const {
    std::string out;
    for (const auto& i : v.items) out += i.text + "\n";
    for (const auto& b : v.bracingMarks) out += b.text + "\n";
    for (const auto& n : v.calculationNotes) out += n + "\n";
    return out;
  }
  std::vector<SiteFit> fits(const std::string& kind) const {
    std::vector<SiteFit> out;
    for (auto& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(f);
    return out;
  }
};
}  // namespace

// Its concrete is taken out of the stem's own shape; the plan as it was comes back in one step.
TEST_F(StepCrawl1, OneIsOpened) {
  for (const bool mat : {true, false}) {
    SCOPED_TRACE(mat);
    m.newDocument();
    house({{"type", mat ? "mat" : "strip"}});
    dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}});
    EXPECT_TRUE(made().empty());
    const double stem = volume("foundation_stem");
    const auto steps = m.history().undoCount();
    dig({{"passages", json::array({passage(4, 2, 600, 300, 50)})}});
    EXPECT_EQ(m.history().undoCount(), steps + 1);
    const json p = made().at(0);
    EXPECT_EQ(p.at("status"), "made") << p.dump();
    EXPECT_EQ(p.at("passable"), true);
    EXPECT_NEAR(p.at("concrete_less_m3").get<double>(), 0.6 * 0.3 * 0.15, 1e-6);
    EXPECT_NEAR(stem - volume("foundation_stem"), 0.6 * 0.3 * 0.15, 1e-6);
    EXPECT_NEAR(p.at("form_less_m2").get<double>(), 0.36, 1e-6);
    EXPECT_NEAR(p.at("form_more_m2").get<double>(), (2 * 0.3 + 0.6) * 0.15, 1e-6);
    const auto deep = deepFoundations(m.document()).at(0);
    EXPECT_NEAR(p.at("z0").get<double>(), deep.baseZ + deep.depth + 50, 1e-6);
    EXPECT_EQ(p.at("zones").at(0).get<int>() + p.at("zones").at(1).get<int>(), 1);  // the place and the usual underfloor
    // The guide for a stem without a step is not laid on it.
    const json guide = ok("check_foundation").at("plans").at(0).at("passage_checks").at(0);
    EXPECT_EQ(guide.at("status"), "undecided") << guide.dump();
    EXPECT_EQ(guide.at("items").size(), 1u);
    const auto under = underfloorReach(m.document());
    EXPECT_EQ(under.parts.size(), 1u);  // one underfloor now
    ASSERT_EQ(under.ways.size(), 1u);
    EXPECT_EQ(under.ways[0].by, "passage");
    EXPECT_TRUE(under.ways[0].passable);
    ok("undo");
    EXPECT_TRUE(made().empty());
    EXPECT_NEAR(volume("foundation_stem"), stem, 1e-9);
    EXPECT_EQ(underfloorReach(m.document()).parts.size(), 2u);
    ASSERT_EQ(underfloorReach(m.document()).ways.size(), 1u);
    EXPECT_EQ(underfloorReach(m.document()).ways[0].by, "none");
  }
}

// What does not go in is refused, with why and the size that does; nothing of the model moves.
TEST_F(StepCrawl1, WhatDoesNotFitIsRefused) {
  house({{"type", "mat"}}, {{2, 0, 2, 4}, {4, 0, 4, 4}, {4, 2, 6, 2}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}});
  const auto revision = m.history().revision();
  const auto refused = [&](const json& p, const std::string& words) {
    const json r = again({{"passages", json::array({p})}});
    EXPECT_FALSE(r.value("ok", true)) << p.dump();
    EXPECT_TRUE(has(r.dump(), words)) << words << "\n" << r.dump();
  };
  refused(passage(4, 1, 600, 400), "400 未満");                  // the stem's top
  refused(passage(4, 1, 600, 350, 60), "下端 60 のままなら 340 未満");
  refused(passage(4, 1, 2000, 300), "入る幅は");                  // between the outer wall and the stem that ends there
  refused(passage(4, 1.7, 600, 300), "ずらした");                 // too near the corner
  refused(passage(4, 2, 600, 300), "交差する所");
  refused(passage(2, 1, 600, 300), "段差がありません");
  refused(passage(6, 1, 600, 300), "外周");
  refused(passage(5, 1, 600, 300), "立上りがありません");
  refused(passage(4, 1, 600, 300, -10), "0 以上");
  json bare = passage(4, 1, 600, 300);
  bare.erase("height");
  refused(bare, "決まった寸法は無い");
  json usual = passage(2, 1, 600, 300);
  usual["from"] = "bottom";
  refused(usual, "だけの項目");
  EXPECT_EQ(m.history().revision(), revision);
  // The size told does go in.
  EXPECT_TRUE(again({{"passages", json::array({passage(4, 1, 600, 339, 60)})}}).value("ok", false));
}

// The bars by hand: those the opening cuts, and those round it only as given.
TEST_F(StepCrawl1, TheBarsByHand) {
  house({{"type", "mat"}, {"rebar", {{"vertical", {{"bar", "D10"}, {"pitch", 250}}}, {"cover_stem", 40}}}});
  const json wall = {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"pitch", 200}}}, {"layers", 1}};
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}, {"deep_work", {{"wall", wall}, {"anchorage", 40}}}});
  EXPECT_EQ(bar(work(), "段差の壁の縦筋").at("count"), 58);
  dig({{"passages", json::array({passage(4, 2, 600, 300)})}});
  json w = work();
  // 3640 in 19 spaces of 191.6: at 1533, 1724, 1916, 2107, within 1520 to 2120: 4 bars.
  EXPECT_EQ(bar(w, "段差の壁の縦筋").at("count"), 54) << w.dump();
  const json cut = bar(w, "段差の壁の縦筋（人通口 1 で切れる物）");
  EXPECT_EQ(cut.at("count"), 4);
  EXPECT_EQ(cut.at("each_mm"), 520 + 600 - 40);  // the anchorage below, the step, the cover at the opening's edge
  EXPECT_EQ(cut.at("passage"), 1);
  EXPECT_TRUE(has(cut.at("how"), "要確認"));
  EXPECT_NEAR(bar(w, "段差の壁の横筋").at("total_m").get<double>(), 4 * 10.92 - (0.6 + 0.08), 0.051);  // the one at the step's top, in the cover
  // The stem's own: 15 spaces of 242.7: 1699 and 1941.
  const json own = made().at(0).at("stem_bars_cut");
  EXPECT_EQ(own.at("count"), 2) << own.dump();
  EXPECT_EQ(own.at("each_mm"), 340);
  // Nothing given round it: no number, and nothing that sounds like enough.
  EXPECT_TRUE(bar(w, "人通口 1 の補強筋").at("count").is_null()) << w.dump();
  EXPECT_TRUE(has(bar(w, "人通口 1 の補強筋").at("how"), "未入力"));
  EXPECT_FALSE(has(w.dump(), "足りています"));
  // Bars without their numbers: still none.
  dig({{"passages", json::array({passage(4, 2, 600, 300, 0, {{"bar", "D13"}, {"extend", 500}, {"diagonal", "D10"}, {"anchorage", 400}})})}});
  w = work();
  for (const char* part : {"人通口 1 の上の横筋", "人通口 1 の下の横筋", "人通口 1 の斜め筋", "人通口 1 の脇の縦筋"}) {
    EXPECT_TRUE(bar(w, part).at("count").is_null()) << part;
    EXPECT_TRUE(has(bar(w, part).at("how"), "未入力")) << part;
  }
  dig({{"passages", json::array({passage(4, 2, 600, 300, 0, {{"bar", "D13"}, {"extend", 500}, {"diagonal", "D10"}, {"anchorage", 400}, {"over", 1}, {"under", 2}, {"corner", 4},
                                                              {"side", {{"bar", "D13"}, {"count", 1}}}})})}});
  w = work();
  const auto sum = [&](const char* part, int n, double each) {
    const json b = bar(w, part);
    EXPECT_EQ(b.at("count"), n) << part;
    EXPECT_EQ(b.at("each_mm"), each) << part;
    EXPECT_NEAR(b.at("total_m").get<double>(), n * each / 1000, 0.051) << part;
  };
  sum("人通口 1 の上の横筋", 1, 1600);
  sum("人通口 1 の下の横筋", 2, 1600);
  sum("人通口 1 の斜め筋", 4, 800);
  sum("人通口 1 の脇の縦筋", 2, 300 + 2 * 520);
  EXPECT_FALSE(again({{"passages", json::array({passage(4, 2, 600, 300, 0, {{"over", 1.5}})})}}).value("ok", true));
}

// Between two places dug down the hole goes on down into the wall of the step.
TEST_F(StepCrawl1, BetweenTwoPlacesDugDown) {
  house({{"type", "mat"}}, {{2, 0, 2, 4}, {4, 0, 4, 4}});
  dig({{"deep_zones", json::array({zone(0, 0, 2, 4, 300, 300), zone(2, 0, 4, 4, 600, 600)})},
       {"deep_work", {{"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"pitch", 200}}}, {"layers", 2}}}}}});
  const double stem = volume("foundation_stem"), step = volume("foundation_step");
  dig({{"passages", json::array({passage(2, 2, 600, 600, 50)})}});
  const json p = made().at(0);
  EXPECT_NEAR(p.at("concrete_less_m3").get<double>(), 0.6 * 0.6 * 0.15, 1e-6);
  EXPECT_NEAR(stem - volume("foundation_stem"), 0.6 * 0.35 * 0.15, 1e-6);
  EXPECT_NEAR(step - volume("foundation_step"), 0.6 * 0.25 * 0.15, 1e-6);
  EXPECT_EQ(p.at("wall_mm"), 150);
  const json w = work();
  const json cut = bar(w, "段差の壁の縦筋（人通口 1 で切れる物）", 2);
  EXPECT_EQ(cut.at("count"), 8) << w.dump();  // 4 places, two rows; from the lower floor up to the opening, 350
  EXPECT_EQ(cut.at("each_mm"), 350);
  EXPECT_EQ(bar(w, "段差の壁の縦筋（人通口 1 で切れる物）", 1).at("count"), -1);
  // Rows at 0, 200, 400 and 600 over the lower floor; 400 and 600 meet the opening (350 to 950).
  EXPECT_NEAR(bar(w, "段差の壁の横筋", 2).at("total_m").get<double>(), 2 * (4 * 10.92 - 2 * 0.6), 0.051);
  EXPECT_FALSE(again({{"passages", json::array({passage(2, 2, 600, 700)})}}).value("ok", true));  // 300 + 400 is the stem's top
}

// The dug place moves: its 人通口 goes along; where it no longer goes in it is told, kept among the inputs, and comes back.
TEST_F(StepCrawl1, WhenThePlaceMoves) {
  house({{"type", "mat"}}, {{3, 0, 3, 4}, {4, 0, 4, 4}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}, {"passages", json::array({passage(4, 2, 600, 300)})}});
  json r = again({{"deep_zones", json::array({zone(3, 0, 6, 4, 600, 600)})}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_TRUE(has(r.at("result").at("warnings").dump(), "一緒に")) << r.at("result").at("warnings").dump();
  json p = made().at(0);
  EXPECT_EQ(p.at("status"), "made") << p.dump();
  EXPECT_NEAR(p.at("at")[0].get<double>(), 3 * M, 1e-6);
  EXPECT_EQ(p.at("moved_from")[0], 4 * M);
  dig(json::object());  // again as it is: nothing moved
  EXPECT_FALSE(made().at(0).contains("moved_from"));
  // Off the stems: open concrete there.
  r = again({{"deep_zones", json::array({zone(5, 0, 6, 4, 600, 600)})}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_TRUE(has(r.at("result").at("warnings").dump(), "合わなくなった"));
  p = made().at(0);
  EXPECT_EQ(p.at("status"), "off");
  EXPECT_FALSE(p.at("why").get<std::string>().empty());
  EXPECT_EQ(fits("step_passage").size(), 1u);
  EXPECT_EQ(ok("check_foundation").at("plans").at(0).at("inputs").at("passages").size(), 1u);
  r = again({{"deep_zones", nullptr}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_EQ(made().at(0).at("status"), "off");
  dig({{"passages", nullptr}});
  EXPECT_TRUE(made().empty());
  EXPECT_TRUE(fits("step_passage").empty());
}

// Over a step without a stem a person goes when there is height left.
TEST_F(StepCrawl1, OverAnOpenStep) {
  house({{"type", "mat"}}, {});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}});
  auto under = underfloorReach(m.document());
  ASSERT_EQ(under.ways.size(), 1u);
  EXPECT_EQ(under.ways[0].by, "open");
  EXPECT_NEAR(under.ways[0].clear, 400, 1);  // up to the stems' top
  EXPECT_TRUE(under.ways[0].passable);
  EXPECT_EQ(under.parts.size(), 1u);
  dig({{"stem_height", 300}});
  under = underfloorReach(m.document());
  EXPECT_EQ(under.parts.size(), 2u);
  EXPECT_FALSE(under.ways.at(0).passable);
  EXPECT_TRUE(has(under.ways.at(0).words, "義務とは限らない"));
}

// The boards of the floor let down in the opening: made, but nobody gets through, and the height left is the same everywhere.
TEST_F(StepCrawl1, TheBoardsInTheWay) {
  house({{"type", "mat"}});
  const auto line = [](std::vector<std::array<double, 2>> p) {
    json out = json::array();
    for (const auto& q : p) out.push_back({q[0] * M, q[1] * M});
    return out;
  };
  ok("create_wall", {{"points", line({{0, 0}, {6, 0}, {6, 4}, {0, 4}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", fl}});
  ok("create_wall", {{"points", line({{4, 0}, {4, 4}})}, {"thickness", 120}, {"height", 2700}, {"base", fl}});
  ok("create_slab", {{"outline", line({{0, 0}, {6, 0}, {6, 4}, {0, 4}})}, {"top", fl}, {"thickness", 24}});
  const std::string low = ok("create_room", {{"at", {5 * M, 2 * M}}, {"base", fl}, {"name", "LOW"}}).at("id");
  ok("lower_floor", {{"room", low}, {"drop", 150}, {"dig", true}});
  dig({{"passages", json::array({passage(4, 2, 600, 300)})}});
  EXPECT_EQ(made().at(0).at("passable"), true) << made().dump();
  EXPECT_TRUE(fits("step_passage").empty());
  EXPECT_EQ(underfloorReach(m.document()).parts.size(), 1u);
  const json r = ok("lower_floor", {{"room", low}, {"drop", 400}, {"dig", true}});
  const json p = made().at(0);
  EXPECT_EQ(p.at("status"), "made") << p.dump();
  EXPECT_EQ(p.at("passable"), false) << p.dump();
  ASSERT_EQ(fits("step_passage").size(), 1u);
  const std::string left = "残る高さは " + std::to_string(p.at("clear_mm").get<int>()) + " mm";
  EXPECT_TRUE(has(p.at("text"), left)) << p.dump();
  EXPECT_TRUE(has(fits("step_passage")[0].text, left)) << fits("step_passage")[0].text;
  EXPECT_EQ(underfloorReach(m.document()).parts.size(), 2u);
  EXPECT_EQ(underfloorReach(m.document()).overLowered, 0);
  const auto detail = stepPassageDetailView(m.document());
  ASSERT_TRUE(detail.has_value());
  EXPECT_TRUE(has(drawn(*detail), left)) << drawn(*detail);
  const auto table = stepPassageTable(m.document());
  ASSERT_EQ(table.rows.size(), 1u);
  EXPECT_TRUE(has(table.rows[0][3], left));
}

// The plan, the section, its own detail, the tables in the sets.
TEST_F(StepCrawl1, OnTheSheets) {
  house({{"type", "mat"}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})}, {"passages", json::array({passage(4, 2, 600, 300, 20)})}});
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::Plan;
  spec.framingPreset = "foundation";
  spec.paperScale = 50;
  spec.workInFull = true;
  spec.frame = gp_Ax3(gp_Pnt(0, 0, fl - 100), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
  const auto plan = draw::makeView(m.document(), spec);
  ASSERT_TRUE(bool(plan));
  EXPECT_TRUE(has(drawn(*plan), "段差の人通口 W600×H300")) << drawn(*plan);
  const auto section = foundationStepDetailView(m.document(), true);
  ASSERT_TRUE(section.has_value());
  EXPECT_TRUE(has(drawn(*section), "幅 600・高さ 300、下端はふだんの底盤の上端から 20")) << drawn(*section);
  const auto detail = stepPassageDetailView(m.document());
  ASSERT_TRUE(detail.has_value());
  EXPECT_TRUE(has(drawn(*detail), "開口の補強筋は 未入力"));
  EXPECT_TRUE(has(drawn(*detail), "未評価"));
  for (const std::string purpose : {std::string("submit"), std::string(kConstructionPurpose)}) {
    DrawingSetSpec set;
    set.purpose = purpose;
    const auto all = drawingSet(m.document(), set);
    ASSERT_TRUE(bool(all));
    bool own = false, table = false;
    for (std::size_t k = 0; k < all->names.size(); ++k) {
      own = own || has(all->names[k], "段差の人通口）"), table = table || has(all->names[k], "基礎の段差の人通口の表");
      if (has(all->names[k], "段差の人通口") && purpose == kConstructionPurpose) EXPECT_EQ(all->numbers[k].rfind("S-", 0), 0u) << all->numbers[k];
    }
    EXPECT_TRUE(own) << purpose;
    EXPECT_TRUE(table) << purpose;
  }
}

// The light findings of digdetail1: one row or two not given: no number of bars; half of the digging given: said; one slab, one count.
TEST_F(StepCrawl1, TheLightFindings) {
  house({{"type", "mat"}, {"rebar", {{"slab", {{"bar", "D13"}, {"pitch", 200}, {"both_ways", true}}}, {"cover_base", 60}}}}, {{4, 0, 4, 4}, {5, 0, 5, 4}});
  dig({{"deep_zones", json::array({zone(4, 0, 6, 4, 600, 600)})},
       {"deep_work", {{"wall", {{"vertical", {{"bar", "D13"}, {"pitch", 200}}}, {"horizontal", {{"bar", "D10"}, {"pitch", 200}}}}}}}});
  json w = work();
  for (const char* part : {"段差の壁の縦筋", "段差の壁の横筋"}) {
    const json b = bar(w, part);
    EXPECT_TRUE(b.at("count").is_null()) << b.dump();
    EXPECT_TRUE(has(b.at("how"), "列（シングル・ダブル）")) << b.dump();
    EXPECT_GT(b.at("count_per_layer").get<int>(), 0);
  }
  const json longBars = bar(w, "掘り下げた耐圧盤・長い向き"), shortBars = bar(w, "掘り下げた耐圧盤・短い向き");
  dig({{"deep_zones", json::array({zone(4, 0, 5, 4, 600, 600), zone(5, 0, 6, 4, 600, 600)})}});
  w = work();
  EXPECT_EQ(bar(w, "掘り下げた耐圧盤・長い向き").at("count"), longBars.at("count")) << w.dump();
  EXPECT_EQ(bar(w, "掘り下げた耐圧盤・短い向き").at("total_m"), shortBars.at("total_m"));
  EXPECT_EQ(bar(w, "掘り下げた耐圧盤・長い向き", 2).at("count"), -1);
  EXPECT_TRUE(bar(w, "掘り下げた耐圧盤", 2).at("count").is_null());
  dig({{"deep_zones", json::array({zone(4, 0, 5, 4, 600, 600), zone(5, 0, 6, 4, 500, 500)})}});  // not one slab
  EXPECT_GT(bar(work(), "掘り下げた耐圧盤・長い向き", 2).at("count").get<int>(), 0);
  // The two givens of the digging.
  dig({{"deep_work", {{"work_space_mm", 300}}}});
  json e = work().at("earth");
  EXPECT_EQ(e.at("status"), "一部未入力") << e.dump();
  EXPECT_EQ(e.at("missing"), "法の勾配");
  std::string table;
  for (const auto& r : deepEarthTable(m.document()).rows)
    for (const auto& c : r) table += c + "|";
  EXPECT_TRUE(has(table, "（仮）")) << table;
  dig({{"deep_work", {{"work_space_mm", nullptr}, {"bank", 0.5}}}});
  EXPECT_EQ(work().at("earth").at("missing"), "余掘りの幅");
  dig({{"deep_work", {{"work_space_mm", 0}}}});
  EXPECT_EQ(work().at("earth").at("status"), "計算");
}

// A house that is not dug down has none of it.
TEST_F(StepCrawl1, NothingWithoutAStep) {
  house({{"type", "mat"}});
  EXPECT_FALSE(ok("check_foundation").at("plans").at(0).contains("step_passages"));
  EXPECT_FALSE(stepPassageDetailView(m.document()).has_value());
  EXPECT_TRUE(stepPassageTable(m.document()).rows.empty());
  EXPECT_TRUE(underfloorReach(m.document()).ways.empty());
  const json r = again({{"passages", json::array({passage(4, 2, 600, 300)})}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_TRUE(has(r.dump(), "段差がありません"));
}
