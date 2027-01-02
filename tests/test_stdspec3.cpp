// Lane stdspec3 (docs/lanes/stdspec3.md): a standard's mark is of the places it was put in, not of what a person typed in the others.
#include <gtest/gtest.h>

#include <algorithm>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"
#include "sbr/doc/WoodJoints.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct StdSpec3 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json f;
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void foundation(json inputs) {
    const json sill = {{"from", {3, 0}}, {"to", {3, 4}}};
    f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({sill})}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs["frame"] = f.at("frame");
    ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::string plan() const {
    for (const auto& o : m.document().objects())
      if (o.attributes.count("foundation_plan")) return o.id;
    return {};
  }
  json inputs() const { return json::parse(m.document().find(plan())->attributes.at("foundation_plan")).at("inputs"); }
  void change(const json& in) { ok("generate_foundation", {{"replace", plan()}, {"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}}); }
  // Two 人通口: a person's own 500 in the first, the second's empty.
  void passages() {
    foundation({{"type", "mat"}, {"passages", json::array({{{"at", {3 * M, 0.5 * M}}, {"reinforcement", {{"bar", "D13"}, {"extend", 500}}}},
                                                           {{"at", {3 * M, 2.5 * M}}, {"reinforcement", {{"bar", "D13"}}}}})}});
  }
  void put(std::size_t i, const char* key, const json& value) {
    json at = inputs().at("passages");
    at.at(i)["reinforcement"][key] = value;
    change({{"passages", at}});
  }
  std::vector<doc::StandardMark> marks(const std::string& field) const {
    std::vector<doc::StandardMark> out;
    for (doc::StandardMark& k : doc::standardMarks(m.document()))
      if (k.field == field) out.push_back(std::move(k));
    return out;
  }
  std::string mark(const std::string& field) const {
    const auto all = marks(field);
    return all.size() == 1 ? all[0].value : all.empty() ? std::string() : "several";
  }
  std::string note(const std::string& words) const {
    draw::Table t;
    t.rows = {{words}};
    doc::noteStandardValues(m.document(), t);
    return t.notes.empty() ? std::string() : t.notes[0];
  }
  json kept() const { return json::parse(m.document().settings().projectOutline).at("standard_specs").at("fields"); }
  void keep(const json& fields) { ASSERT_TRUE(m.setProjectOutlineData("standard_specs", json{{"fields", fields}}.dump(), "", "", "test")); }
};
constexpr char kExtend[] = "foundation_passage.extend";
}  // namespace

TEST_F(StdSpec3, ThePersonsPassageIsNotTheStandards) {
  passages();
  ASSERT_TRUE(doc::applyStandards(m, {{kExtend, "passage-extend-hgm"}}));
  EXPECT_EQ(inputs().at("passages").at(0).at("reinforcement").at("extend"), 500);
  EXPECT_EQ(inputs().at("passages").at(1).at("reinforcement").at("extend"), 520);
  EXPECT_EQ(mark(kExtend), "520");
  EXPECT_EQ(note("開口の両側へ 500"), "");  // the drawing of the person's own
  EXPECT_TRUE(has(note("開口の両側へ 520"), "2 か所のうち 1 か所")) << note("開口の両側へ 520");
  const json in = ok("standard_specs").at("standards_in");
  ASSERT_EQ(in.size(), 1u);
  EXPECT_EQ(in[0].at("value"), "520");
  EXPECT_EQ(in[0].at("places"), 1);
  EXPECT_EQ(in[0].at("of"), 2);
}

TEST_F(StdSpec3, OnlyThePlaceTypedOverLosesItsMark) {
  passages();
  json at = inputs().at("passages");
  at[0]["reinforcement"].erase("extend");
  change({{"passages", at}});
  ASSERT_TRUE(doc::applyStandards(m, {{kExtend, "passage-extend-hgm"}}));
  EXPECT_FALSE(has(note("開口の両側へ 520"), "か所のうち"));  // every one
  put(0, "extend", 700);
  EXPECT_EQ(mark(kExtend), "520");
  EXPECT_EQ(note("開口の両側へ 700"), "");
  put(0, "extend", 520);  // the same figure, now a person's: it stays theirs
  EXPECT_TRUE(has(note("開口の両側へ 520"), "2 か所のうち 1 か所"));
  put(1, "extend", 600);
  EXPECT_TRUE(marks(kExtend).empty());
  m.history().undo();
  EXPECT_EQ(mark(kExtend), "520");
}

TEST_F(StdSpec3, APassageAddedOrMovedLeavesTheOthersMark) {
  passages();
  ASSERT_TRUE(doc::applyStandards(m, {{kExtend, "passage-extend-hgm"}}));
  json at = inputs().at("passages");
  at.push_back({{"at", {3 * M, 1.5 * M}}, {"reinforcement", {{"bar", "D16"}}}});
  change({{"passages", at}});
  EXPECT_EQ(mark(kExtend), "520");  // (one of them empty: the input is empty, the mark is not gone)
  ASSERT_TRUE(doc::applyStandards(m, {{kExtend, "passage-extend-hgm"}}));
  EXPECT_EQ(mark(kExtend), "520・640");
  EXPECT_FALSE(has(note("開口の両側へ 520"), "要確認")) << note("開口の両側へ 520");
  EXPECT_TRUE(has(note("開口の両側へ 520"), "3 か所のうち 2 か所"));
  at = inputs().at("passages");
  at[1]["at"] = {3 * M, 2.6 * M};
  change({{"passages", at}});
  EXPECT_EQ(mark(kExtend), "520・640");  // moved: the same one
  at.erase(at.begin() + 1);
  change({{"passages", at}});
  EXPECT_EQ(mark(kExtend), "640");  // the person's 500 did not become it
}

TEST_F(StdSpec3, ThePersonsOtherBarDoesNotAskTheStandardsAgain) {
  passages();
  ASSERT_TRUE(doc::applyStandards(m, {{kExtend, "passage-extend-hgm"}}));
  put(0, "bar", "D16");  // the person's own place
  EXPECT_FALSE(has(note("開口の両側へ 520"), "要確認")) << note("開口の両側へ 520");
  put(1, "bar", "D16");
  EXPECT_TRUE(has(note("開口の両側へ 520"), "要確認")) << note("開口の両側へ 520");
}

TEST_F(StdSpec3, TwoFoundationsAreTwoPlaces) {
  foundation({{"type", "mat"}, {"rebar", {{"cover_stem", 50}}}});
  // A second as a copied foundation has it, its cover from the standard.
  doc::Object second = *m.document().find(plan());
  second.id = "second-foundation";
  json manifest = json::parse(second.attributes.at("foundation_plan"));
  manifest["inputs"]["rebar"] = {{"cover_stem", 40}};
  second.attributes["foundation_plan"] = manifest.dump();
  m.document().insert(std::move(second));
  keep({{"foundation_rebar.cover_stem", {{"value", "40"}, {"row", "cover-stem-hgm"}, {"source", "本 1"}, {"at", "1 頁"}, {"url", "https://example.com/"}, {"standing", "association"}, {"when", ""},
         {"places", {{"second-foundation", {{"value", "40"}, {"row", "cover-stem-hgm"}, {"source", "本 1"}, {"at", "1 頁"}, {"url", "https://example.com/"}, {"standing", "association"}, {"when", ""}}}}}}}});
  EXPECT_EQ(mark("foundation_rebar.cover_stem"), "40");
  EXPECT_EQ(note("立上り 50 mm"), "");
  EXPECT_TRUE(has(note("立上り 40 mm"), "2 か所のうち 1 か所")) << note("立上り 40 mm");
}

// A file from before: the mark said 「520・500」 of both.
TEST_F(StdSpec3, AMixedMarkFromBeforeIsOfTheRowsOwnFigureOnly) {
  passages();
  ASSERT_TRUE(doc::applyStandards(m, {{kExtend, "passage-extend-hgm"}}));
  json was = {{kExtend, {{"value", "500・520"}, {"row", "passage-extend-hgm"}, {"source", "本 1"}, {"at", "7 頁"}, {"url", "https://example.com/"}, {"standing", "association"}, {"when", ""}, {"bars", "13"}}}};
  keep(was);
  EXPECT_EQ(mark(kExtend), "520");
  EXPECT_EQ(note("開口の両側へ 500"), "");
  was[kExtend]["row"] = "a-row-no-longer-there";  // nothing tells which is the standard's: none is said to be
  keep(was);
  EXPECT_TRUE(marks(kExtend).empty());
  was[kExtend]["value"] = "520";  // (a value typed over since)
  keep(was);
  EXPECT_TRUE(marks(kExtend).empty());
}

// 資料 of the specifications: written with a standard's value, and not the paper of what a person gives after.
TEST_F(StdSpec3, TheSpecificationsPaperIsOfTheStandardsItems) {
  const auto row = std::find_if(doc::standardSpecs().rows.begin(), doc::standardSpecs().rows.end(), [](const doc::StandardRow& r) {
    return r.into.rfind("structural_specs.", 0) == 0 && r.when.empty() && r.standing != "law_minimum";
  });
  ASSERT_NE(row, doc::standardSpecs().rows.end());
  ASSERT_TRUE(doc::applyStandards(m, {{row->into, row->id}}));
  const auto paper = [&] {
    for (const std::string& n : doc::structuralSpecTable(m.document()).notes)
      if (has(n, "資料：")) return n;
    return std::string();
  };
  EXPECT_FALSE(has(paper(), "人が入れた")) << paper();
  doc::StructuralSpecs specs = doc::structuralSpecsOf(m.document());
  specs.wallBase = "架空の下地";
  ASSERT_TRUE(m.setStructuralSpecs(specs));
  EXPECT_TRUE(has(paper(), "人が入れた")) << paper();
}

// Of three 人通口 the bar of one is changed: it alone is asked about and put in again. Beside it the standard's own that still fits, and the
// figure a person typed, which is the same as the standard's, stay.
TEST_F(StdSpec3, OnlyThePlaceWhoseConditionIsGoneIsPutInAgain) {
  const std::string extend = "foundation_passage.extend";
  foundation({{"type", "mat"}, {"passages", json::array({{{"at", {3 * M, 0.5 * M}}, {"reinforcement", {{"bar", "D13"}}}}, {{"at", {3 * M, 2 * M}}, {"reinforcement", {{"bar", "D13"}}}},
                                                         {{"at", {3 * M, 3.5 * M}}, {"reinforcement", {{"bar", "D13"}, {"extend", 520}}}}})}});
  ASSERT_TRUE(doc::applyStandards(m, {{extend, "passage-extend-hgm"}}));
  const auto lengths = [&] {
    std::vector<double> out;
    const json at = inputs().at("passages");
    for (const json& p : at) out.push_back(p.at("reinforcement").at("extend").get<double>());
    return out;
  };
  ASSERT_EQ(lengths(), (std::vector<double>{520, 520, 520}));
  EXPECT_TRUE(ok("standard_specs").at("again").empty());
  json at = inputs().at("passages");
  at[0]["reinforcement"]["bar"] = "D16", at[2]["reinforcement"]["bar"] = "D16";  // the person's too: their own length is not the standard's to ask about
  change({{"passages", at}});
  const json again = ok("standard_specs").at("again");
  ASSERT_EQ(again.size(), 1u) << again.dump();
  EXPECT_EQ(again[0].at("now"), "520");
  EXPECT_EQ(again[0].at("where")[0], "3 か所のうち 1 か所") << again.dump();
  ASSERT_EQ(again[0].at("where").size(), 2u) << again.dump();
  draw::Table t;  // the drawings tell the two apart
  t.rows = {{"人通口の横筋", "D13", "開口の両側へ 520"}};
  doc::noteStandardValues(m.document(), t);
  ASSERT_EQ(t.notes.size(), 1u);
  EXPECT_TRUE(has(t.notes[0], "標準の仕様による値：") && has(t.notes[0], "要確認：")) << t.notes[0];
  const auto steps = m.history().undoCount();
  ok("apply_standard_specs", {{"items", json::array({{{"field", extend}, {"row", "passage-extend-hgm"}, {"replace", true}}})}, {"left", false}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(lengths(), (std::vector<double>{640, 520, 520}));
  EXPECT_TRUE(doc::standardMarkProblems(m.document()).empty());
  const auto now = doc::standardMarks(m.document());
  const auto mark = std::find_if(now.begin(), now.end(), [&](const doc::StandardMark& k) { return k.field == extend; });
  ASSERT_NE(mark, now.end());
  EXPECT_EQ(mark->places, 2);
  EXPECT_EQ(mark->of, 3);
  m.history().undo();
  EXPECT_EQ(lengths(), (std::vector<double>{520, 520, 520}));
  EXPECT_EQ(doc::standardMarkProblems(m.document()).size(), 1u);
}

// Two foundations of another strength each: the row has to fit the one whose condition is gone, not both.
TEST_F(StdSpec3, APlanIsPutInAgainByItsOwnStrength) {
  foundation({{"type", "mat"}, {"rebar", {{"top", {{"bar", "D13"}}}, {"grade", "SD295"}, {"concrete_fc", 24}, {"lap", 40}}}});
  doc::Object second = *m.document().find(plan());  // as a copied foundation has it
  const std::string first = plan();
  second.id = "second-foundation";
  m.document().insert(std::move(second));
  ASSERT_EQ(plan(), first);
  const json put = {{"value", "40"}, {"row", "lap-hgm"}, {"source", "本 1"}, {"at", "1 頁"}, {"url", "https://example.com/"}, {"standing", "association"}};
  json whole = put;
  whole["places"] = {{first, put}, {"second-foundation", put}};
  keep({{"foundation_rebar.lap", whole}});
  EXPECT_TRUE(doc::standardMarkProblems(m.document()).empty());
  json now = inputs().at("rebar");
  now["grade"] = "SD345", now["concrete_fc"] = 21;
  change({{"rebar", now}});
  const auto again = doc::standardAgain(m.document());
  ASSERT_EQ(again.size(), 1u);
  EXPECT_EQ(again[0].where, (std::vector<std::string>{"2 か所のうち 1 か所"}));
  ASSERT_EQ(again[0].usable(), 1) << again[0].why;
  EXPECT_EQ(again[0].choices[0].row.id, "lap-sd345-fc21-kokyo-r7");
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_rebar.lap", "lap-sd345-fc21-kokyo-r7", true}}));
  EXPECT_EQ(inputs().at("rebar").at("lap"), 45);
  EXPECT_TRUE(doc::standardMarkProblems(m.document()).empty());
  EXPECT_EQ(marks("foundation_rebar.lap").size(), 2u);  // each plan its own row
}

// ---- the timber joints as they are cut
namespace {
struct WoodJoints3 : StdSpec3 {
  std::string refused(const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 400);
    return r.dump();
  }
  // Every text of the joints' figures and their notes.
  std::string figures() const {
    std::string out;
    for (const draw::View& v : doc::jointDetailViews(m.document())) {
      for (const draw::Item& i : v.items)
        if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
      for (const std::string& n : v.calculationNotes) out += n + "\n";
      for (const std::string& n : v.leftOutWords) out += n + "\n";  // lane plainframe1 (10): what is open is told by the check
    }
    return out;
  }
  std::vector<std::string> row(const std::string& name) const {
    draw::Table t = doc::structuralSpecTable(m.document());
    doc::addWoodJointRows(m.document(), t);
    doc::noteStandardValues(m.document(), t);
    for (auto& r : t.rows)
      if (r[0] == name) return r;
    return {};
  }
  std::string tableNotes() const {
    draw::Table t = doc::structuralSpecTable(m.document());
    doc::addWoodJointRows(m.document(), t);
    doc::noteStandardValues(m.document(), t);
    std::string out;
    for (const std::string& n : t.notes) out += n + "\n";
    return out;
  }
};
}  // namespace

TEST_F(WoodJoints3, NothingGivenLeavesTheFiguresAsTheyWere) {
  foundation({{"type", "mat"}});
  const std::string before = figures();
  EXPECT_TRUE(has(before, "（標準の例）"));
  EXPECT_TRUE(has(before, "継手の形・仕口の形"));
  EXPECT_TRUE(row("土台の継手").empty());
  const json joints = ok("wood_joints");
  for (const json& g : joints.at("groups")) {
    EXPECT_FALSE(g.contains("kind")) << g.dump();
    for (const json& f : g.at("fields")) EXPECT_EQ(f.at("value"), "");
  }
}

TEST_F(WoodJoints3, APersonsValuesNeedTheirSource) {
  EXPECT_TRUE(has(refused("set_wood_joints", {{"values", {{"post_tenon", 50}}}}), "根拠"));
  EXPECT_TRUE(has(refused("set_wood_joints", {{"values", {{"post_tenon", 5000}}}, {"sources", {{"post", "架空の加工図"}}}}), "短ほぞの長さ"));
  EXPECT_TRUE(has(refused("set_wood_joints", {{"values", {{"no_such", 1}}}}), "no_such"));
  EXPECT_TRUE(has(refused("set_wood_joints", {{"sources", {{"roof", "x"}}}}), "roof"));
  const auto steps = m.history().undoCount();
  ok("set_wood_joints", {{"values", {{"post_tenon", 50}, {"post_dowel", "15 丸"}}}, {"sources", {{"post", "架空の加工図"}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(doc::woodJointsOf(m.document()).number("post_tenon"), 50.0);
  EXPECT_TRUE(has(refused("set_wood_joints", {{"sources", {{"post", ""}}}}), "根拠"));  // the values would be without it
  ok("set_wood_joints", {{"values", {{"post_tenon", nullptr}, {"post_dowel", ""}}}, {"sources", {{"post", ""}}}});
  EXPECT_TRUE(doc::woodJointsOf(m.document()) == doc::WoodJoints{});
}

TEST_F(WoodJoints3, WhatIsGivenIsOnTheFiguresAndTheTable) {
  foundation({{"type", "mat"}});
  ok("set_wood_joints", {{"values", {{"post_tenon", 52}, {"post_tenon_thickness", 31}, {"post_tenon_width", 86}, {"sill_splice_kind", "腰掛け鎌継ぎ"}, {"sill_splice_neck", 61}, {"sill_splice_head", 62}, {"sill_splice_seat", 16},
                                      {"sill_splice_depth", "男木のせいの 2/3 程度"}, {"beam_end_kind", "大入れ蟻掛け"}, {"beam_end_housing", 14}}},
                         {"sources", {{"post", "架空の加工図"}, {"sill_splice", "架空の加工図"}, {"beam_end", "架空の加工図"}}}});
  const std::string all = figures();
  EXPECT_TRUE(has(all, "短ほぞ 31×86")) << all;
  EXPECT_TRUE(has(all, "首 61・頭 62・腰掛け 16"));
  EXPECT_FALSE(has(all, "30×85"));
  EXPECT_TRUE(has(all, "入力の無いほぞの寸法"));
  EXPECT_TRUE(has(all, "か所。形：腰掛け鎌継ぎ")) << all;
  EXPECT_TRUE(has(all, "梁・桁の継手の形は 未入力（構造の仕様）")) << all;  // (lane plainframe1 (9): drawn as the usual one) the beams' alone, that nobody gave (lane jointsize1)
  EXPECT_FALSE(has(all, "仕口の形")) << all;
  const auto sill = row("土台の継手");
  ASSERT_EQ(sill.size(), 4u);
  EXPECT_EQ(sill[1], "腰掛け鎌継ぎ・首 61・頭 62・腰掛け 16・せいは 男木のせいの 2/3 程度（2 か所）");
  EXPECT_EQ(sill[3], "入力済み");  // (a 鎌継ぎ has no 蟻 to ask for)
  const auto end = row("梁の端の仕口（受け材の梁）");
  ASSERT_EQ(end.size(), 4u);
  EXPECT_TRUE(has(end[1], "未入力：蟻の長さ")) << end[1];
  EXPECT_EQ(end[3], "未入力");
  EXPECT_TRUE(has(tableNotes(), "土台の継手＝架空の加工図"));
  EXPECT_FALSE(has(tableNotes(), "標準の仕様による値")) << tableNotes();
}

TEST_F(WoodJoints3, AStandardsRowGoesInWithItsOwnSource) {
  const auto steps = m.history().undoCount();
  ASSERT_TRUE(doc::applyStandards(m, {{"wood_joints.beam_splice_neck", "beam-splice-neck-gifu"}, {"wood_joints.beam_splice_kind", "beam-splice-bow-flat35"}}));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(doc::standardFieldValue(m.document(), "wood_joints.beam_splice_neck"), "60");
  EXPECT_TRUE(has(tableNotes(), "標準の仕様による値：梁・桁の継手：") && has(tableNotes(), "図11-4")) << tableNotes();
  draw::View plan;  // a plan tells the kind alone; the same words of the other joint are not its
  plan.calculationNotes = {"土台の継手は 腰掛け鎌継ぎ。"};
  doc::noteStandardValues(m.document(), plan);
  EXPECT_EQ(plan.calculationNotes.size(), 1u);
  plan.calculationNotes = {"梁の継手は 腰掛け鎌継ぎ。"};
  doc::noteStandardValues(m.document(), plan);
  ASSERT_EQ(plan.calculationNotes.size(), 2u);
  EXPECT_TRUE(has(plan.calculationNotes[1], "5.1.6")) << plan.calculationNotes[1];
  EXPECT_FALSE(has(plan.calculationNotes[1], "図11-4"));
  // A figure's line broken in the middle of a word is still that line.
  draw::View broken;
  for (const char* part : {"梁・桁の継手：腰掛け鎌継ぎ・", "首 60"}) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text, i.text = part;
    broken.items.push_back(i);
  }
  doc::noteStandardValues(m.document(), broken);
  ASSERT_EQ(broken.calculationNotes.size(), 1u);
  EXPECT_TRUE(has(broken.calculationNotes[0], "図11-4"));
  EXPECT_FALSE(has(tableNotes(), "人が入れた値の根拠"));
  // Another value of the same joint is a person's: with a source of its own, and the marks stay the rows'.
  EXPECT_TRUE(has(refused("set_wood_joints", {{"values", {{"beam_splice_head", 55}}}}), "根拠"));
  ok("set_wood_joints", {{"values", {{"beam_splice_head", 55}}}, {"sources", {{"beam_splice", "架空の加工図"}}}});
  EXPECT_EQ(mark("wood_joints.beam_splice_neck"), "60");
  EXPECT_TRUE(marks("wood_joints.beam_splice_head").empty());
  ok("set_wood_joints", {{"values", {{"beam_splice_neck", 65}}}});
  EXPECT_TRUE(marks("wood_joints.beam_splice_neck").empty());
  // No size of a sill's 鎌継ぎ has been read: nothing is offered.
  const json joints = ok("wood_joints");
  for (const json& g : joints.at("groups"))
    if (g.at("key") == "sill_splice")
      for (const json& f : g.at("fields")) EXPECT_EQ(f.contains("standards"), f.at("key") == "sill_splice_kind") << f.dump();
}

TEST_F(WoodJoints3, TheKindIsReadWhereItIsAndTwoThatDifferAreTold) {
  foundation({{"type", "mat"}});
  doc::StructuralSpecs specs;
  specs.joints = "土台は腰掛け蟻継ぎ、梁は大入れ蟻掛け", specs.source = "架空の仕様書";
  ASSERT_TRUE(m.setStructuralSpecs(specs));
  EXPECT_EQ(doc::woodJointKind(m.document(), "sill_splice").from, "specs");
  EXPECT_TRUE(has(figures(), "蟻継ぎ（寸法は標準的な例）"));
  ok("set_wood_joints", {{"values", {{"sill_splice_kind", "腰掛け鎌継ぎ"}}}, {"sources", {{"sill_splice", "架空の加工図"}}}});
  EXPECT_FALSE(doc::woodJointKind(m.document(), "sill_splice").conflict.empty());
  EXPECT_TRUE(has(figures(), "要確認：土台の継手の種類が違う")) << figures();
  EXPECT_EQ(row("土台の継手").at(3), "要確認");
  ok("set_wood_joints", {{"values", {{"sill_splice_kind", "腰掛けあり継ぎ"}}}});  // the same, in the words of another book
  EXPECT_TRUE(doc::woodJointKind(m.document(), "sill_splice").conflict.empty());
}

TEST_F(WoodJoints3, ATenonThatDoesNotGoInIsTold) {
  foundation({{"type", "mat"}});
  ok("set_wood_joints", {{"values", {{"post_tenon", 140}, {"post_tenon_width", 150}}}, {"sources", {{"post", "架空の加工図"}}}});
  EXPECT_TRUE(has(figures(), "この納まりに入らない")) << figures();
  EXPECT_TRUE(has(figures(), "より広い"));
  // The tongue of the sill's splice under the column beside it.
  ok("set_wood_joints", {{"values", {{"post_tenon", 50}, {"post_tenon_width", 85}, {"sill_splice_kind", "腰掛け鎌継ぎ"}, {"sill_splice_neck", 60}, {"sill_splice_head", 60}}}, {"sources", {{"sill_splice", "架空の加工図"}}}});
  EXPECT_TRUE(has(figures(), "柱のほぞ穴")) << figures();
}

TEST_F(WoodJoints3, TheOpenJointsHaveTheirInputs) {
  doc::DrawingSet set;
  set.numbers = {"S-20"}, set.names = {"構造詳細図"};
  set.openInputs = {{"継手の形・仕口の形・ほぞの長さ", "", "", {"構造詳細図"}, {"S-20"}}};
  std::set<std::string> fields;
  for (const doc::StandardOpen& o : doc::standardOpenInputs(m.document(), set)) {
    fields.insert(o.field);
    EXPECT_EQ(o.command, "set_wood_joints");
    EXPECT_EQ(o.screen, "structure:10");
  }
  EXPECT_EQ(fields, (std::set<std::string>{"wood_joints.beam_end_kind", "wood_joints.beam_splice_kind", "wood_joints.post_tenon", "wood_joints.sill_splice_kind"}));
}

TEST(WoodJointDepth3, AFractionOrAFigure) {
  EXPECT_NEAR(*doc::woodJointDepth("男木のせいの 2/3 程度", 120), 80, 1e-9);
  EXPECT_NEAR(*doc::woodJointDepth("75", 120), 75, 1e-9);
  EXPECT_FALSE(doc::woodJointDepth("130", 120));
  EXPECT_FALSE(doc::woodJointDepth("55 mm 以上", 120));
  EXPECT_FALSE(doc::woodJointDepth("3/2", 120));
}

// A splice chosen for the members alone is told by its name on the plan; what is left is its sizes.
TEST_F(WoodJoints3, ThePlanTellsTheSpliceChosenForTheMembers) {
  foundation({{"type", "mat"}});
  const auto plan = [&] {
    draw::ViewSpec spec = *draw::framingView(m.document(), "foundation", "", false, {});
    spec.paperScale = 50, spec.workInFull = true;
    const auto view = draw::makeView(m.document(), spec);
    std::string out;
    if (view)
      for (const std::string& n : view->calculationNotes) out += n + "\n";
    if (view)
      for (const std::string& n : view->leftOutWords) out += n + "\n";  // lane plainframe1 (10)
    return out;
  };
  const std::string before = plan();
  ASSERT_TRUE(has(before, "継手（▽）の位置")) << before;
  EXPECT_TRUE(has(before, "継手の形は 未入力")) << before;
  ok("set_frame_joints", {{"input", {{"roles", {{"sill", {{"spec", "koshikake_kama_bolt"}}}}}}}});
  std::string now = plan();
  EXPECT_FALSE(has(now, "継手の形は 未入力")) << now;
  EXPECT_TRUE(has(now, "土台の継手は 腰掛け鎌継ぎ＋ボルト締（座金つき）（部材に選んだ継手）。\n土台の継手の寸法は 未入力。")) << now;
  ok("set_wood_joints", {{"values", {{"sill_splice_neck", 60}, {"sill_splice_head", 60}, {"sill_splice_seat", 15}, {"sill_splice_depth", "80"}}}, {"sources", {{"sill_splice", "架空の加工図"}}}});
  now = plan();
  EXPECT_TRUE(has(now, "（部材に選んだ継手）。")) << now;
  EXPECT_FALSE(has(now, "土台の継手の寸法")) << now;
}
