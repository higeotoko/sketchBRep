// Lane stdspec2 (docs/lanes/stdspec2.md): the standard specifications for the 納まり (detail_inputs), the foundation's rebar, the
// 人通口 and the places dug down: only what is picked goes in, where it is empty, with its source; a condition the model cannot
// tell is asked, never taken; what the plan does not have is refused.
#include <gtest/gtest.h>

#include <algorithm>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StandardSpecs.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct StdSpec2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  json f;
  json call(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void frame() {
    const json sill = {{"from", {3, 0}}, {"to", {3, 4}}};
    f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({sill})}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels())
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  }
  void foundation(json inputs) {
    if (f.is_null()) frame();
    inputs["frame"] = f.at("frame");
    ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  json inputs() const {
    for (const auto& o : m.document().objects())
      if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) return json::parse(it->second).at("inputs");
    return {};
  }
  void change(const json& in) {
    std::string plan;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("foundation_plan")) plan = o.id;
    ok("generate_foundation", {{"replace", plan}, {"inputs", in}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::string balcony(double x) {
    const std::string wall = ok("create_wall", {{"points", {{x, 0}, {x + 4000, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", fl}}).at("ids")[0];
    return ok("create_balcony", {{"host", wall}, {"at", {x + 2000, -500}}, {"width", 2730}, {"depth", 910}, {"top", fl - 100}, {"rail", "wall"}, {"rail_height", 1100}}).at("id");
  }
  std::string value(const std::string& field) const { return doc::standardFieldValue(m.document(), field); }
  std::set<std::string> marks() const {
    std::set<std::string> out;
    for (const doc::StandardMark& k : doc::standardMarks(m.document())) out.insert(k.field);
    return out;
  }
  std::vector<std::string> usable(const std::string& field) const {
    std::vector<std::string> out;
    for (const doc::StandardChoice& c : doc::standardChoices(m.document(), field))
      if (c.problem.empty()) out.push_back(c.row.id);
    return out;
  }
  void refused(const std::vector<doc::StandardPick>& picks, const char* words) {
    const auto revision = m.history().revision();
    const Status s = doc::applyStandards(m, picks);
    EXPECT_FALSE(s);
    EXPECT_TRUE(has(s.message(), words)) << s.message();
    EXPECT_EQ(m.history().revision(), revision);
  }
};
const doc::StandardOpen* openOf(const std::vector<doc::StandardOpen>& all, const std::string& field) {
  const auto it = std::find_if(all.begin(), all.end(), [&](const doc::StandardOpen& o) { return o.field == field; });
  return it == all.end() ? nullptr : &*it;
}
using Ids = std::vector<std::string>;
}  // namespace

TEST_F(StdSpec2, TheCoverIsFortyFirstAndSixtyToChoose) {
  EXPECT_TRUE(usable("foundation_rebar.cover_stem").empty());  // no foundation: nothing to put it in
  foundation({{"type", "mat"}});
  EXPECT_EQ(usable("foundation_rebar.cover_stem"), (Ids{"cover-stem-hgm", "cover-stem-kokyo-r7"}));
  const auto extras = doc::standardExtras(m.document(), {});
  const auto* stem = openOf(extras, "foundation_rebar.cover_stem");
  ASSERT_TRUE(stem);
  EXPECT_EQ(stem->state, "choose");
  EXPECT_EQ(stem->choices.at(0).row.value, "40");
  EXPECT_EQ(stem->choices.at(1).row.value, "60");
  EXPECT_EQ(stem->choices.back().row.standing, "law_minimum");  // to compare with, last
  EXPECT_EQ(value("foundation_rebar.cover_stem"), "");
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_rebar.cover_stem", "cover-stem-kokyo-r7"}, {"foundation_rebar.cover_base", "cover-base-hgm"}}));
  EXPECT_EQ(inputs().at("rebar").at("cover_stem"), 60);
  EXPECT_EQ(inputs().at("rebar").at("cover_base"), 60);
}

TEST_F(StdSpec2, TheLapsAreOfTheGradeAndTheStrength) {
  foundation({{"type", "mat"}, {"rebar", {{"top", {{"bar", "D13"}}}}}});
  EXPECT_TRUE(usable("foundation_rebar.lap").empty());
  for (const auto& c : doc::standardChoices(m.document(), "foundation_rebar.lap")) EXPECT_TRUE(has(c.problem, "決まると")) << c.problem;
  const auto of = [&](const char* grade, double fc) { change({{"rebar", {{"top", {{"bar", "D13"}}}, {"grade", grade}, {"concrete_fc", fc}}}}); };
  of("SD295", 21);
  EXPECT_EQ(usable("foundation_rebar.lap"), Ids{"lap-sd295-fc21-kokyo-r7"});
  EXPECT_EQ(usable("foundation_rebar.anchorage"), Ids{"anchorage-sd295-fc21-kokyo-r7"});
  of("SD295", 24);
  EXPECT_EQ(usable("foundation_rebar.lap"), (Ids{"lap-sd295-fc24-kokyo-r7", "lap-hgm"}));
  of("SD345", 21);
  EXPECT_EQ(usable("foundation_rebar.lap"), Ids{"lap-sd345-fc21-kokyo-r7"});  // the 40 of the inspectors is not enough here
  of("SD345", 30);
  EXPECT_TRUE(usable("foundation_rebar.lap").empty());  // no row for it: nothing is guessed
  // The bend by the thickest bar; the hook by its angle, which the model does not have: asked, though one at a time.
  EXPECT_EQ(usable("foundation_rebar.bend"), Ids{"bend-d16-kokyo-r7"});
  change({{"rebar", {{"bottom", {{"bar", "D19"}}}}}});
  EXPECT_EQ(usable("foundation_rebar.bend"), Ids{"bend-d19-kokyo-r7"});
  EXPECT_EQ(usable("foundation_rebar.hook_tail").size(), 3u);
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_rebar.bend", "bend-d19-kokyo-r7"}, {"foundation_rebar.hook_tail", "hook-tail-90-kokyo-r7"}}));
  EXPECT_EQ(inputs().at("rebar").at("bend"), 4);
  EXPECT_EQ(inputs().at("rebar").at("hook_tail"), 8);
  EXPECT_EQ(inputs().at("rebar").at("bottom").at("bar"), "D19");  // the rest as it was
}

TEST_F(StdSpec2, ThePassagesBarsGoWhereTheyAreMissing) {
  refused({{"foundation_passage.bar", "passage-bar-hgm"}}, "基礎の計画がありません");
  foundation({{"type", "mat"}});
  refused({{"foundation_passage.bar", "passage-bar-hgm"}}, "人通口がありません");  // the ones the program adds have theirs
  const json own = {{"bar", "D16"}, {"extend", 500}};
  change({{"passages", json::array({{{"at", {3 * M, 0.5 * M}}}, {{"at", {3 * M, 3.5 * M}}, {"reinforcement", own}}})}});
  EXPECT_TRUE(usable("foundation_passage.extend").empty());  // times a bar not known yet
  const auto steps = m.history().undoCount();
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_passage.bar", "passage-bar-hgm"}, {"foundation_passage.diagonal", "passage-diagonal-hgm"}}));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ASSERT_EQ(usable("foundation_passage.extend").size(), 1u);
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_passage.extend", "passage-extend-hgm"}, {"foundation_passage.anchorage", "passage-anchorage-hgm"}}));
  const json at = inputs().at("passages");
  ASSERT_EQ(at.size(), 2u);
  EXPECT_EQ(at[0].at("reinforcement"), (json{{"bar", "D13"}, {"extend", 520}, {"diagonal", "D10"}, {"anchorage", 400}}));  // 40 times each bar, mm
  EXPECT_EQ(at[1].at("reinforcement"), (json{{"bar", "D16"}, {"extend", 500}, {"diagonal", "D10"}, {"anchorage", 400}}));  // a person's stay
  EXPECT_TRUE(marks().count("foundation_passage.extend"));
  draw::Table t;  // a sheet that writes one of the two says where it is from
  t.rows = {{"人通口の横筋", "D13", "開口の両側へ 520"}};
  doc::noteStandardValues(m.document(), t);
  ASSERT_EQ(t.notes.size(), 1u);
  EXPECT_TRUE(has(t.notes[0], "人通口の横筋の延ばし（片側）（2 か所のうち 1 か所の 520、7・8 頁）")) << t.notes[0];
  refused({{"foundation_passage.bar", "passage-bar-hgm"}}, "もう値があります");
  m.history().undo();
  m.history().undo();
  EXPECT_FALSE(inputs().at("passages")[0].contains("reinforcement"));
}

TEST_F(StdSpec2, TheDiggingIsByItsDepth) {
  foundation({{"type", "mat"}, {"passages_auto", false}});
  refused({{"foundation_deep.work_space_mm", "work-space-sekisan-r5"}}, "掘り下げた所がありません");
  const auto dug = [](double depth) {
    return json{{"deep_zones", json::array({{{"outline", {{0, 0}, {3 * M, 0}, {3 * M, 2 * M}, {0, 2 * M}}}, {"depth", depth}, {"slope", 0}}})}};
  };
  change(dug(400));
  EXPECT_TRUE(usable("foundation_deep.bank").empty());  // the depth is not known without what is laid under it
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.ground_base", "ground-base-kokyo-r7"}, {"spec_inputs.ground_blinding", "ground-blinding-kokyo-r7"}}));
  EXPECT_EQ(usable("foundation_deep.bank"), Ids{"bank-shallow-sekisan-r5"});
  EXPECT_EQ(usable("foundation_deep.work_space_mm").size(), 2u);
  for (const auto& o : doc::standardExtras(m.document(), {}))
    if (o.field == "foundation_deep.bank") EXPECT_EQ(o.state, "choose");  // one row, but the kind of soil is asked
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_deep.bank", "bank-shallow-sekisan-r5"}, {"foundation_deep.work_space_mm", "work-space-sekisan-r5"}}));
  EXPECT_EQ(inputs().at("deep_work").at("bank"), 0);  // 0 is a value
  EXPECT_EQ(inputs().at("deep_work").at("work_space_mm"), 500);
  EXPECT_EQ(marks().count("foundation_deep.bank"), 1u);
  m.history().undo();
  change(dug(1500));  // (with what is laid under it: over 1500)
  EXPECT_EQ(usable("foundation_deep.bank"), Ids{"bank-deep-sekisan-r5"});
}

TEST_F(StdSpec2, TheDetailsGoIntoEachObjectThatHasNone) {
  frame();
  const std::string one = balcony(0), two = balcony(9000);
  refused({{"detail.roof_deck.slope", "roof-deck-slope-houseplus"}}, "部位が、モデルにありません");
  ok("set_detail_inputs", {{"id", two}, {"values", {{"slope", 60}}}});
  const auto steps = m.history().undoCount();
  ASSERT_TRUE(doc::applyStandards(m, {{"detail.balcony.slope", "balcony-slope-flat35-2025"}, {"detail.balcony.upstand_wall#" + one, "balcony-upstand-wall-mokko-r7"}}));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(value("detail.balcony.slope#" + one), "50");
  EXPECT_EQ(value("detail.balcony.slope#" + two), "60");  // a person's
  EXPECT_EQ(value("detail.balcony.upstand_wall#" + two), "");
  EXPECT_EQ(marks(), (std::set<std::string>{"detail.balcony.slope#" + one, "detail.balcony.upstand_wall#" + one}));
  // The drawing writes the value and where it is from.
  const auto details = doc::partialDetails(m.document());
  draw::Table t = doc::partialDetailTable(details);
  doc::noteStandardValues(m.document(), t);
  ASSERT_FALSE(t.notes.empty());
  EXPECT_TRUE(has(t.notes.back(), "水勾配 1/（5.11.1 の7（52/203 頁））")) << t.notes.back();
  // Typed over: that mark goes, in the same step.
  ok("set_detail_inputs", {{"id", one}, {"values", {{"slope", 40}}}});
  EXPECT_EQ(marks(), std::set<std::string>{"detail.balcony.upstand_wall#" + one});
  m.history().undo();
  EXPECT_EQ(marks().size(), 2u);
  // A locked one is not changed, and is not offered.
  ok("set_locked", {{"ids", {two}}, {"locked", true}});
  EXPECT_TRUE(usable("detail.balcony.upstand_wall#" + two).empty());
  refused({{"detail.balcony.upstand_wall#" + two, "balcony-upstand-wall-mokko-r7"}}, "ロック");
}

TEST_F(StdSpec2, TheDetailsRowsAreInTheListAndTheCommands) {
  frame();
  const std::string id = balcony(0);
  doc::DrawingSet set;
  set.numbers = {"A-72"}, set.names = {"部分詳細図"};
  set.openInputs = {{"部分詳細図の仕様の「内容」", "部分詳細図の仕様", "内容", {"バルコニーまわり", "窓まわり"}, {"A-72"}}};
  const auto open = doc::standardOpenInputs(m.document(), set);
  const auto* wall = openOf(open, "detail.balcony.upstand_wall#" + id);
  ASSERT_TRUE(wall);
  EXPECT_EQ(wall->state, "standard");
  EXPECT_EQ(wall->sheets, Ids{"A-72"});
  EXPECT_EQ(wall->item, id);
  EXPECT_EQ(openOf(open, "detail.balcony.deck_board#" + id)->state, "choose");
  const auto rest = std::find_if(open.begin(), open.end(), [&](const doc::StandardOpen& o) { return o.field.empty() && o.item == id; });
  ASSERT_NE(rest, open.end());  // what no standard has: the person's, by its own window
  EXPECT_EQ(rest->state, "person");
  EXPECT_EQ(rest->screen, "detail");
  EXPECT_TRUE(std::count(rest->where.begin(), rest->where.end(), "笠木")) << rest->where.size();
  EXPECT_TRUE(std::any_of(open.begin(), open.end(), [](const doc::StandardOpen& o) { return o.where == Ids{"窓まわり"} && !o.why.empty(); }));

  json row;
  const json read = ok("detail_inputs", {{"id", id}});
  for (const json& x : read.at("parts").at(0).at("fields"))
    if (x.at("key") == "upstand_opening") row = x;
  ASSERT_TRUE(row.contains("standards")) << row.dump();
  EXPECT_EQ(row.at("standards").at(0).at("value"), "120");
  const json done = ok("apply_standard_specs", {{"items", {{{"row", row.at("standards").at(0).at("row")}, {"id", id}}}}, {"left", false}});
  ASSERT_EQ(done.at("applied").size(), 1u) << done.dump();
  EXPECT_EQ(done.at("applied").at(0).at("field"), "detail.balcony.upstand_opening#" + id);
  EXPECT_EQ(doc::detailValuesOf(*m.document().find(id)).number("upstand_opening"), 120.0);
}

TEST_F(StdSpec2, ADrawingsListIsEachOfItsInputs) {
  foundation({{"type", "mat"}});
  doc::DrawingSet set;
  set.numbers = {"S-08"}, set.names = {"基礎詳細図"};
  set.openInputs = {{"立上りのかぶり厚さ・重ねの長さ・フックの余長・隅の補強筋・まだ知らない物", "", "", {"基礎詳細図"}, {"S-08"}}};
  const auto open = doc::standardOpenInputs(m.document(), set);
  for (const char* field : {"foundation_rebar.cover_stem", "foundation_rebar.lap", "foundation_rebar.hook_tail"}) EXPECT_TRUE(openOf(open, field)) << field;
  EXPECT_EQ(openOf(open, "foundation_rebar.lap")->state, "person");
  EXPECT_TRUE(has(openOf(open, "foundation_rebar.lap")->why, "決まると"));
  const auto person = [&](const char* what) {
    return std::any_of(open.begin(), open.end(), [&](const doc::StandardOpen& o) { return o.field.empty() && o.what == what && o.state == "person" && !o.why.empty(); });
  };
  EXPECT_TRUE(person("隅の補強筋"));
  EXPECT_TRUE(person("まだ知らない物"));
}

TEST_F(StdSpec2, EveryRowGoesIntoItsInputAsItIs) {
  // A row that its own input would refuse (a figure out of its range, words too long, no such choice) is not in the table.
  EXPECT_TRUE(doc::standardSpecs().problems.empty());
  const auto one = [](const char* into, const json& value) {
    const json row = {{"id", "x"}, {"into", into}, {"value", value}, {"unit", "mm"}, {"source", "S"}, {"at", "1"}, {"read", "2026-12-30"}, {"standing", "example"}};
    return doc::parseStandardSpecs(json{{"sources", {{"S", {{"name", "本"}, {"version", "1"}, {"url", "https://example.com/"}}}}}, {"rows", json::array({row})}}.dump()).rows.size();
  };
  EXPECT_EQ(one("detail.balcony.slope", 50), 1u);
  EXPECT_EQ(one("detail.balcony.slope", 5), 0u);
  EXPECT_EQ(one("detail.balcony.slope#abc", 50), 0u);
  EXPECT_EQ(one("detail.balcony.waterproof", "FRP"), 0u);  // a roof deck's input
  EXPECT_EQ(one("detail.balcony.slope_to", "up"), 0u);
  EXPECT_EQ(one("detail.balcony.slope_to", "out"), 1u);
  EXPECT_EQ(one("foundation_deep.bank", 0), 1u);
  EXPECT_EQ(one("foundation_deep.bank", 6), 0u);
  EXPECT_EQ(one("foundation_rebar.lap", 0), 0u);
  EXPECT_EQ(one("foundation_passage.bar", "太い鉄筋"), 0u);
  for (const doc::StandardRow& r : doc::standardSpecs().rows)
    if (r.standing != "law_minimum") EXPECT_FALSE(has(r.source, "施行令")) << r.id;  // the law's least is never called a standard
}

// docs/lanes/codereview17.md: a standard put in under a condition is not 「標準の仕様による値」 once the model is another: the sheet
// asks, and says why. Undone, it is the standard's again.
TEST_F(StdSpec2, AStandardWhoseConditionIsGoneIsAskedAgain) {
  const auto of = [&](const char* grade, double fc) { change({{"rebar", {{"top", {{"bar", "D13"}}}, {"grade", grade}, {"concrete_fc", fc}}}}); };
  const auto note = [&] {
    draw::Table t;
    t.rows = {{"重ね 40d"}};
    doc::noteStandardValues(m.document(), t);
    return t.notes.empty() ? std::string() : t.notes[0];
  };
  foundation({{"type", "mat"}, {"rebar", {{"top", {{"bar", "D13"}}}}}});
  of("SD295", 24);
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_rebar.lap", "lap-hgm"}}));
  EXPECT_TRUE(has(note(), "標準の仕様による値：")) << note();
  EXPECT_FALSE(has(note(), "要確認")) << note();
  of("SD345", 21);  // its row is 45d: 40 is not enough
  EXPECT_EQ(value("foundation_rebar.lap"), "40");  // a value is never changed by itself
  EXPECT_FALSE(has(note(), "標準の仕様による値：")) << note();
  EXPECT_TRUE(has(note(), "要確認") && has(note(), "SD345")) << note();
  // Another standard put in later keeps the first one's condition.
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_rebar.cover_stem", "cover-stem-hgm"}}));
  EXPECT_TRUE(has(note(), "要確認")) << note();
  const auto in = ok("standard_specs").at("standards_in");
  int asked = 0;
  for (const json& j : in) asked += j.contains("problem");
  EXPECT_EQ(asked, 1) << in.dump();
  m.history().undo();
  m.history().undo();
  EXPECT_TRUE(has(note(), "標準の仕様による値：")) << note();
}

// The same for a figure that is times its bar: the length stays as it went in, the bar is another.
TEST_F(StdSpec2, APassagesLengthIsOfTheBarItWasPutInFor) {
  foundation({{"type", "mat"}, {"passages", json::array({{{"at", {3 * M, 0.5 * M}}, {"reinforcement", {{"bar", "D13"}}}}})}});
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_passage.extend", "passage-extend-hgm"}}));
  const auto note = [&] {
    draw::Table t;
    t.rows = {{"人通口の横筋", "開口の両側へ 520"}};
    doc::noteStandardValues(m.document(), t);
    return t.notes.empty() ? std::string() : t.notes[0];
  };
  EXPECT_TRUE(has(note(), "標準の仕様による値：")) << note();
  json at = inputs().at("passages");
  at[0]["reinforcement"]["bar"] = "D16";  // 40 times it is 640
  change({{"passages", at}});
  EXPECT_EQ(value("foundation_passage.extend"), "520");
  EXPECT_FALSE(has(note(), "標準の仕様による値：")) << note();
  EXPECT_TRUE(has(note(), "要確認") && has(note(), "径")) << note();
}

// Two foundations, one with its strength not given: the other's is not the fact of both.
TEST_F(StdSpec2, AFoundationWithoutItsStrengthIsNotTheOthers) {
  foundation({{"type", "mat"}, {"rebar", {{"top", {{"bar", "D13"}}}, {"grade", "SD295"}, {"concrete_fc", 24}}}});
  EXPECT_FALSE(usable("foundation_rebar.lap").empty());
  std::string plan;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) plan = o.id;

  EXPECT_EQ(doc::standardFacts(m.document()).count("concrete_fc"), 1u);
  // A second plan as a copied foundation has it (its own rows, no rebar yet).
  doc::Object second = *m.document().find(plan);
  second.id = "second-foundation";
  json manifest = json::parse(second.attributes.at("foundation_plan"));
  manifest["inputs"].erase("rebar");
  second.attributes["foundation_plan"] = manifest.dump();
  m.document().insert(std::move(second));
  EXPECT_EQ(doc::standardFacts(m.document()).count("concrete_fc"), 0u);
  EXPECT_EQ(doc::standardFacts(m.document()).count("rebar_grade"), 0u);
}

// docs/lanes/codereview17.md (the second time): a standard whose condition is gone is offered again with those that fit now; it is
// changed only when asked to by name, in one undo step, and what a person typed never is.
TEST_F(StdSpec2, AStandardWhoseConditionIsGoneCanBeChosenAgain) {
  foundation({{"type", "mat"}, {"rebar", {{"top", {{"bar", "D13"}}}, {"grade", "SD295"}, {"concrete_fc", 24}}}});
  EXPECT_TRUE(ok("standard_specs").at("again").empty());
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_rebar.lap", "lap-hgm"}, {"foundation_rebar.cover_stem", "cover-stem-hgm"}}));
  EXPECT_TRUE(ok("standard_specs").at("again").empty());
  json now = inputs().at("rebar");
  now["grade"] = "SD345", now["concrete_fc"] = 21;
  change({{"rebar", now}});
  const json again = ok("standard_specs").at("again");
  ASSERT_EQ(again.size(), 1u) << again.dump();
  EXPECT_EQ(again[0].at("field"), "foundation_rebar.lap");
  EXPECT_EQ(again[0].at("now"), "40");
  EXPECT_TRUE(has(again[0].at("why"), "SD345")) << again[0].dump();
  ASSERT_EQ(again[0].at("choices").size(), 1u) << again[0].dump();
  EXPECT_EQ(again[0].at("choices")[0].at("row"), "lap-sd345-fc21-kokyo-r7");
  EXPECT_EQ(value("foundation_rebar.lap"), "40");

  const json item = {{"field", "foundation_rebar.lap"}, {"row", "lap-sd345-fc21-kokyo-r7"}};
  EXPECT_FALSE(call("apply_standard_specs", {{"items", json::array({item})}, {"left", false}}).value("ok", true));  // not asked to replace
  ok("apply_standard_specs", {{"all", true}});
  EXPECT_EQ(value("foundation_rebar.lap"), "40") << "all: only the empty ones";
  const auto steps = m.history().undoCount();
  json asked = item;
  asked["replace"] = true;
  const json done = ok("apply_standard_specs", {{"items", json::array({asked})}, {"left", false}});
  ASSERT_EQ(done.at("applied").size(), 1u) << done.dump();
  EXPECT_EQ(value("foundation_rebar.lap"), "45");
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_TRUE(doc::standardMarkProblems(m.document()).empty());
  // It fits now, so it is not to be replaced again; nor is what a person typed.
  EXPECT_FALSE(call("apply_standard_specs", {{"items", json::array({asked})}, {"left", false}}).value("ok", true));
  now = inputs().at("rebar");
  now["lap"] = 50;
  change({{"rebar", now}});
  EXPECT_FALSE(call("apply_standard_specs", {{"items", json::array({asked})}, {"left", false}}).value("ok", true));
  EXPECT_EQ(value("foundation_rebar.lap"), "50");
}

// Two 人通口: the one whose length the standard put in gets the new one, the one a person typed stays.
TEST_F(StdSpec2, OnlyTheStandardsOwnLengthsArePutInAgain) {
  foundation({{"type", "mat"}, {"passages", json::array({{{"at", {3 * M, 0.5 * M}}, {"reinforcement", {{"bar", "D13"}}}},
                                                         {{"at", {3 * M, 3 * M}}, {"reinforcement", {{"bar", "D13"}, {"extend", 777}}}}})}});
  ASSERT_TRUE(doc::applyStandards(m, {{"foundation_passage.extend", "passage-extend-hgm"}}));
  json at = inputs().at("passages");
  at[0]["reinforcement"]["bar"] = "D16";
  change({{"passages", at}});
  ASSERT_EQ(ok("standard_specs").at("again").size(), 1u);
  ok("apply_standard_specs", {{"items", json::array({{{"field", "foundation_passage.extend"}, {"row", "passage-extend-hgm"}, {"replace", true}}})}, {"left", false}});
  at = inputs().at("passages");
  EXPECT_EQ(at[0].at("reinforcement").at("extend").get<double>(), 640) << at.dump();
  EXPECT_EQ(at[1].at("reinforcement").at("extend").get<double>(), 777) << at.dump();
  EXPECT_TRUE(doc::standardMarkProblems(m.document()).empty());
}
