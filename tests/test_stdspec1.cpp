// Lane stdspec1 (docs/lanes/stdspec1.md): the standard specifications: the table built in is sound, what it lacks is refused;
// a row goes in only when picked, in one undo step, with a mark that a value typed over loses; the drawings say where it is
// from; the construction set's 未入力 are told by the input each is of; the two commands.
#include <gtest/gtest.h>

#include <algorithm>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/doc/StandardSpecs.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

json goodRow() {
  return {{"id", "x"}, {"into", "spec_inputs.paint"}, {"value", "木部 2 回塗り（試験の値）"}, {"source", "S"}, {"at", "1章（1 頁）"}, {"read", "2026-12-30"}, {"standing", "example"}};
}
json tableOf(const json& rows, const json& places = json::array()) {
  return {{"sources", {{"S", {{"name", "試験の本"}, {"version", "第1版"}, {"url", "https://example.com/"}}}, {"NoUrl", {{"name", "本"}, {"version", "1"}}}}},
          {"rows", rows}, {"places", places}};
}
doc::StandardTable parsed(const json& rows, const json& places = json::array()) { return doc::parseStandardSpecs(tableOf(rows, places).dump()); }

struct StdSpec : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 500}});
    ok("create_slab", {{"outline", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}}}, {"top", 500}, {"thickness", 150}});
    ok("create_room", {{"at", {1800, 1800}}, {"base", 500}, {"name", "居間"}});
  }
  std::string foundation() {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    return ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  std::string value(const char* field) const { return doc::standardFieldValue(m.document(), field); }
  std::set<std::string> marks() const {
    std::set<std::string> out;
    for (const doc::StandardMark& k : doc::standardMarks(m.document())) out.insert(k.field);
    return out;
  }
};
const doc::StandardOpen* openOf(const std::vector<doc::StandardOpen>& all, const std::string& field) {
  const auto it = std::find_if(all.begin(), all.end(), [&](const doc::StandardOpen& o) { return o.field == field; });
  return it == all.end() ? nullptr : &*it;
}
}  // namespace

TEST(StandardTableTest, TheTableBuiltInIsSound) {
  const doc::StandardTable& t = doc::standardSpecs();
  for (const std::string& p : t.problems) ADD_FAILURE() << p;
  EXPECT_GE(t.rows.size(), 15u);
  EXPECT_GE(t.places.size(), 50u);
  for (const doc::StandardRow& r : t.rows) {
    EXPECT_NE(doc::standardField(r.into), nullptr) << r.id;
    EXPECT_FALSE(r.source.empty() || r.version.empty() || r.at.empty() || r.url.empty() || r.read.empty()) << r.id;
  }
}

TEST(StandardTableTest, ARowWithoutItsSourceOrItsInputIsLeftOut) {
  ASSERT_TRUE(parsed(json::array({goodRow()})).problems.empty());
  ASSERT_EQ(parsed(json::array({goodRow()})).rows.size(), 1u);
  const auto refused = [](const char* key, const json& value, const char* words) {
    json r = goodRow();
    if (value.is_null()) r.erase(key);
    else r[key] = value;
    const doc::StandardTable t = parsed(json::array({r}));
    EXPECT_TRUE(t.rows.empty()) << key << value.dump();
    ASSERT_EQ(t.problems.size(), 1u) << key << value.dump();
    EXPECT_TRUE(has(t.problems[0], words)) << t.problems[0];
  };
  refused("source", nullptr, "出所");
  refused("source", "unknown", "出所");
  refused("source", "NoUrl", "出所");
  refused("at", nullptr, "条・頁");
  refused("read", nullptr, "読んだ日");
  refused("standing", "good", "位置づけ");
  refused("into", nullptr, "入る先");
  refused("into", "spec_inputs.not_there", "入る先");
  refused("into", "structural_specs.source", "入る先");
  refused("value", nullptr, "値");
  refused("into", "structural_specs.vent_spacing_mm", "数でない");
  refused("when", json{{"weather", {"fine"}}}, "条件");
  refused("when", json{{"storeys", {{"about", 2}}}}, "条件");
  EXPECT_EQ(parsed(json::array({goodRow(), goodRow()})).problems.size(), 1u);  // one id twice
  EXPECT_EQ(parsed(json::array(), json::array({json{{"words", "足場"}, {"field", "spec_inputs.nothing"}}})).problems.size(), 1u);
  EXPECT_EQ(parsed(json::array(), json::array({json{{"words", "足場"}}})).problems.size(), 1u);  // neither an input nor a reason
  EXPECT_FALSE(doc::parseStandardSpecs("{").problems.empty());
}

TEST(StandardTableTest, TheConditionsAreAskedOfTheProject) {
  json r = goodRow();
  r["when"] = {{"storeys", {{"max", 2}}}, {"foundation", {"mat"}}};
  const doc::StandardRow row = parsed(json::array({r})).rows.at(0);
  EXPECT_EQ(doc::standardRowProblem(row, {{"storeys", "2"}, {"foundation", "mat"}}), "");
  EXPECT_TRUE(has(doc::standardRowProblem(row, {{"storeys", "3"}, {"foundation", "mat"}}), "階数が2 以下の時"));
  EXPECT_TRUE(has(doc::standardRowProblem(row, {{"storeys", "2"}, {"foundation", "strip"}}), "今は 布基礎"));
  EXPECT_TRUE(has(doc::standardRowProblem(row, {{"storeys", "2"}}), "基礎の種類が決まると"));
}

TEST_F(StdSpec, PickedRowsGoInTogetherAndComeOutInOneUndo) {
  house();
  const std::string before = m.document().settings().projectOutline, specs = m.document().settings().structuralSpecs;
  const auto steps = m.history().undoCount();
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.temp_scaffold", "scaffold-mokko-r7"}, {"spec_inputs.priority", "priority-mokko-r7"},
                                      {"structural_specs.wall_base", "wall-base-vented-mokko-r7"}}));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_TRUE(has(value("spec_inputs.temp_scaffold"), "手すり"));
  EXPECT_TRUE(has(value("structural_specs.wall_base"), "JIS A 6111"));
  EXPECT_TRUE(has(value("structural_specs.source"), "公共建築木造工事標準仕様書"));  // the window asks for one
  EXPECT_EQ(marks(), (std::set<std::string>{"spec_inputs.temp_scaffold", "spec_inputs.priority", "structural_specs.wall_base", "structural_specs.source"}));
  m.history().undo();
  EXPECT_EQ(m.document().settings().projectOutline, before);
  EXPECT_EQ(m.document().settings().structuralSpecs, specs);
  EXPECT_TRUE(marks().empty());
  m.history().redo();
  EXPECT_EQ(marks().size(), 4u);
}

TEST_F(StdSpec, NothingGoesInWhenOneCannot) {
  house();
  ok("set_spec_inputs", {{"items", {{"priority", "人が決めた順"}}}});
  const auto revision = m.history().revision();
  const auto refused = [&](const std::vector<doc::StandardPick>& picks, const char* words) {
    const Status s = doc::applyStandards(m, picks);
    EXPECT_FALSE(s);
    EXPECT_TRUE(has(s.message(), words)) << s.message();
    EXPECT_EQ(m.history().revision(), revision);
    EXPECT_EQ(value("spec_inputs.temp_scaffold"), "");
  };
  const doc::StandardPick good{"spec_inputs.temp_scaffold", "scaffold-mokko-r7"};
  refused({good, {"spec_inputs.priority", "priority-mokko-r7"}}, "もう値があります");
  refused({good, good}, "2 回");
  refused({good, {"spec_inputs.cleaning", "no-such-row"}}, "行がありません");
  refused({good, {"spec_inputs.cleaning", "waste-mokko-r7"}}, "の行ではありません");
  refused({good, {"spec_inputs.nothing", "waste-mokko-r7"}}, "入力の欄がありません");
  refused({good, {"spec_inputs.ground_damp", "damp-film-flat35"}}, "床下の換気");  // not given yet
  refused({}, "選ばれていません");
  EXPECT_EQ(value("spec_inputs.priority"), "人が決めた順");
}

TEST_F(StdSpec, TheLawsLeastIsNeverPutIn) {
  foundation();
  const auto revision = m.history().revision();
  const Status s = doc::applyStandards(m, {{"foundation_rebar.cover_stem", "cover-stem-law"}});
  EXPECT_FALSE(s);
  EXPECT_TRUE(has(s.message(), "法令の最低")) << s.message();
  EXPECT_EQ(m.history().revision(), revision);
  for (const doc::StandardRow& r : doc::standardSpecs().rows)
    if (r.standing == "law_minimum") EXPECT_NE(doc::standardRowProblem(r, doc::standardFacts(m.document())), "") << r.id;
  for (const doc::StandardOpen& o : doc::standardExtras(m.document(), {}))
    for (int i = 0; i < o.usable(); ++i) EXPECT_NE(o.choices[static_cast<std::size_t>(i)].row.standing, "law_minimum") << o.field;
}

TEST_F(StdSpec, AValueTypedOverLosesItsMarkInItsOwnStep) {
  house();
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.temp_scaffold", "scaffold-mokko-r7"}, {"spec_inputs.temp_protection", "protection-mokko-r7"},
                                      {"structural_specs.wall_base", "wall-base-vented-mokko-r7"}}));
  const auto steps = m.history().undoCount();
  ok("set_spec_inputs", {{"items", {{"temp_scaffold", "くさび緊結式足場"}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_FALSE(marks().count("spec_inputs.temp_scaffold"));
  EXPECT_TRUE(marks().count("spec_inputs.temp_protection"));  // the others keep theirs
  EXPECT_FALSE(has(m.document().settings().projectOutline, "scaffold-mokko-r7"));
  m.history().undo();
  EXPECT_TRUE(marks().count("spec_inputs.temp_scaffold"));
  m.history().redo();
  EXPECT_FALSE(marks().count("spec_inputs.temp_scaffold"));
  // Typed back to the very words by hand: a person's words now, no mark.
  std::string words;
  for (const doc::StandardRow& r : doc::standardSpecs().rows)
    if (r.id == "scaffold-mokko-r7") words = r.value;
  ok("set_spec_inputs", {{"items", {{"temp_scaffold", words}}}});
  EXPECT_FALSE(marks().count("spec_inputs.temp_scaffold"));
  // In the other family; and a step of the model alone leaves the marks.
  doc::StructuralSpecs s = doc::structuralSpecsOf(m.document());
  s.wallBase = "ラス下地板";
  ASSERT_TRUE(m.setStructuralSpecs(s));
  EXPECT_FALSE(marks().count("structural_specs.wall_base"));
  ok("create_box", {{"origin", {9000, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  EXPECT_TRUE(marks().count("spec_inputs.temp_protection"));
}

TEST_F(StdSpec, ARowChangedLaterChangesNothingPutIn) {
  json r = goodRow();
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.paint", "x"}}, parsed(json::array({r}))));
  r["value"] = "木部 3 回塗り（あとの版）";
  const doc::StandardTable later = parsed(json::array({r}));
  EXPECT_EQ(value("spec_inputs.paint"), "木部 2 回塗り（試験の値）");
  EXPECT_EQ(marks(), std::set<std::string>{"spec_inputs.paint"});
  EXPECT_EQ(openOf(doc::standardExtras(m.document(), {}, later), "spec_inputs.paint"), nullptr);
  EXPECT_FALSE(doc::applyStandards(m, {{"spec_inputs.paint", "x"}}, later));
  EXPECT_EQ(doc::standardMarks(m.document()).at(0).source, "試験の本 第1版");  // the source as it was then, kept with the value
}

TEST_F(StdSpec, TheFoundationsFiguresGoIntoItsPlan) {
  json lap = goodRow();
  lap["into"] = "foundation_rebar.lap", lap["value"] = 40, lap["unit"] = "倍", lap["when"] = {{"foundation", {"mat"}}};
  const doc::StandardTable t = parsed(json::array({lap}));
  ASSERT_TRUE(t.problems.empty()) << t.problems[0];
  EXPECT_FALSE(doc::applyStandards(m, {{"foundation_rebar.lap", "x"}}, t));  // no foundation yet
  const std::string plan = foundation();
  EXPECT_EQ(doc::standardFacts(m.document()).at("foundation"), "mat");
  const auto steps = m.history().undoCount();
  const Status done = doc::applyStandards(m, {{"foundation_rebar.lap", "x"}}, t);
  ASSERT_TRUE(done) << done.message();
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(value("foundation_rebar.lap"), "40");
  EXPECT_EQ(marks(), std::set<std::string>{"foundation_rebar.lap"});
  // The plan made again with another figure keeps the mark; its lap typed over does not.
  std::string now;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) now = o.id;
  ASSERT_TRUE(m.generateFoundation(json{{"replace", now}, {"inputs", {{"slab_thickness", 200}}}}.dump()));
  EXPECT_EQ(marks(), std::set<std::string>{"foundation_rebar.lap"});
  for (const auto& o : m.document().objects())
    if (o.attributes.count("foundation_plan")) now = o.id;
  ASSERT_TRUE(m.generateFoundation(json{{"replace", now}, {"inputs", {{"rebar", {{"lap", 45}}}}}}.dump()));
  EXPECT_TRUE(marks().empty());
}

TEST_F(StdSpec, TheDrawingsSayWhereAValueIsFrom) {
  house();
  draw::Table plain = doc::specSheetTable(m.document(), {});
  const auto notes = plain.notes;
  doc::noteStandardValues(m.document(), plain);
  EXPECT_EQ(plain.notes, notes);  // no mark: not a letter
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.temp_scaffold", "scaffold-mokko-r7"}, {"spec_inputs.priority", "priority-mokko-r7"}}));
  draw::Table t = doc::specSheetTable(m.document(), {});
  const auto rows = t.rows;
  doc::noteStandardValues(m.document(), t);
  EXPECT_EQ(t.rows, rows);  // the value is written as any other
  ASSERT_EQ(t.notes.size(), doc::specSheetTable(m.document(), {}).notes.size() + 1);
  const std::string note = t.notes.back();
  EXPECT_EQ(note.rfind("標準の仕様による値：", 0), 0u) << note;
  EXPECT_TRUE(has(note, "足場（2.2.4（本文 12 頁））")) << note;
  EXPECT_TRUE(has(note, "＝公共建築木造工事標準仕様書 令和7年版")) << note;
  EXPECT_EQ(note.find("公共建築木造工事標準仕様書"), note.rfind("公共建築木造工事標準仕様書"));  // the book once
  doc::noteStandardValues(m.document(), t);
  EXPECT_EQ(t.notes.back(), note);
  EXPECT_EQ(std::count(t.notes.begin(), t.notes.end(), note), 1);
  draw::Table other;
  other.rows = {{"A", "B"}};
  doc::noteStandardValues(m.document(), other);
  EXPECT_TRUE(other.notes.empty());  // a sheet without the value has no note
  draw::View view;
  view.calculationNotes = {"足場：" + value("spec_inputs.temp_scaffold")};
  doc::noteStandardValues(m.document(), view);
  ASSERT_EQ(view.calculationNotes.size(), 2u);
}

TEST_F(StdSpec, AShortValueIsItsOwnOnlyBesideItsName) {
  json r = goodRow();
  r["into"] = "spec_inputs.ground_blinding", r["value"] = "なし";
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.ground_blinding", "x"}}, parsed(json::array({r}))));
  draw::Table t;
  t.rows = {{"基礎工事", "地盤の改良", "なし"}};
  doc::noteStandardValues(m.document(), t);
  EXPECT_TRUE(t.notes.empty());
  t.rows.push_back({"基礎工事", "捨てコンクリート", "なし"});
  doc::noteStandardValues(m.document(), t);
  EXPECT_EQ(t.notes.size(), 1u);
}

TEST_F(StdSpec, WhatTheSetSaysOpenIsToldByItsInput) {
  house();
  doc::DrawingSet set;
  set.numbers = {"A-03", "S-08", "A-50"};
  set.names = {"特記仕様書", "基礎伏図（1/2）", "建具表"};
  set.openInputs = {{"特記仕様書の「仕様」", "特記仕様書", "仕様", {"足場", "地業（砕石など）", "基礎の下・床下の防湿シート", "適用する仕様書"}, {"A-03"}},
                    {"基礎の下（地業）", "", "", {"砕石など 未入力、捨てコンクリート 未入力、防湿シート 未入力"}, {"S-08"}},
                    {"建具表の「金物」", "建具表", "金物", {"AW1", "AW2"}, {"A-50"}},
                    {"どの決まりにも無い物", "", "", {}, {"S-08"}}};
  const auto open = doc::standardOpenInputs(m.document(), set);
  const auto* scaffold = openOf(open, "spec_inputs.temp_scaffold");
  ASSERT_TRUE(scaffold);
  EXPECT_EQ(scaffold->state, "standard");
  EXPECT_EQ(scaffold->drawing, "特記仕様書");
  const auto* standard = openOf(open, "spec_inputs.standard");
  ASSERT_TRUE(standard);
  EXPECT_EQ(standard->state, "choose");
  EXPECT_EQ(standard->usable(), 2);
  const auto* ground = openOf(open, "spec_inputs.ground_base");
  ASSERT_TRUE(ground);
  EXPECT_EQ(ground->state, "standard");  // (lane stdspec2: the book it is written in is in the table now)
  EXPECT_EQ(ground->sheets, (std::vector<std::string>{"A-03", "S-08"}));  // one input on two sheets: one line
  ASSERT_TRUE(openOf(open, "spec_inputs.ground_blinding"));
  const auto* damp = openOf(open, "spec_inputs.ground_damp");
  ASSERT_TRUE(damp);
  EXPECT_EQ(damp->state, "person");
  EXPECT_TRUE(has(damp->why, "床下の換気")) << damp->why;  // a standard there is, once the ventilation is known
  const auto joinery = std::find_if(open.begin(), open.end(), [](const doc::StandardOpen& o) { return o.drawing == "建具表"; });
  ASSERT_NE(joinery, open.end());
  EXPECT_EQ(joinery->state, "person");
  EXPECT_TRUE(has(joinery->why, "製品"));
  EXPECT_EQ(joinery->where, (std::vector<std::string>{"AW1", "AW2"}));
  EXPECT_TRUE(std::any_of(open.begin(), open.end(), [](const doc::StandardOpen& o) { return o.what == "どの決まりにも無い物" && o.state == "person" && !o.why.empty(); }));
  // The ventilation given: the film or the concrete, to choose.
  ok("set_structural_specs", {{"underfloor_vent", "packing"}, {"source", "試験"}});
  EXPECT_EQ(openOf(doc::standardOpenInputs(m.document(), set), "spec_inputs.ground_damp")->state, "choose");
  // 1/6 of the row filled: what is left of it.
  ok("set_spec_inputs", {{"items", {{"ground_base", "砕石 厚 100"}}}});
  set.openInputs = {{"基礎の下（地業）", "", "", {"砕石など 砕石 厚 100、捨てコンクリート 未入力、防湿シート 未入力"}, {"S-08"}}};
  EXPECT_FALSE(openOf(doc::standardOpenInputs(m.document(), set), "spec_inputs.ground_base"));
}

TEST_F(StdSpec, TheCommandsReadAndPutIn) {
  house();
  const json all = ok("standard_specs");
  EXPECT_GT(all.at("counts").at("standard").get<int>(), 0);
  EXPECT_TRUE(all.at("standards_in").empty());
  // Lane partshape1: what is drawn in its usual shape, each with the page its sizes were read on.
  ASSERT_GT(all.at("drawn_as_standard").size(), 10u);
  for (const auto& s : all.at("drawn_as_standard"))
    EXPECT_TRUE(s.at("url").get<std::string>().rfind("https://", 0) == 0 && !s.at("read").get<std::string>().empty() && !s.at("sizes").get<std::string>().empty()) << s.dump();
  std::set<std::string> one, several;
  for (const json& o : all.at("open")) {
    if (o.at("state") == "standard") one.insert(o.at("field"));
    if (o.at("state") == "choose") several.insert(o.at("field"));
    if (o.at("state") == "person") EXPECT_FALSE(o.at("why").get<std::string>().empty()) << o.dump();
    for (const json& c : o.at("choices")) EXPECT_TRUE(has(c.at("url"), "http") && !c.at("source").get<std::string>().empty()) << c.dump();
  }
  EXPECT_TRUE(one.count("spec_inputs.temp_scaffold"));
  EXPECT_TRUE(several.count("spec_inputs.standard"));
  EXPECT_FALSE(call("apply_standard_specs").value("ok", true));
  EXPECT_FALSE(call("apply_standard_specs", {{"items", {{{"row", "cover-stem-law"}}}}}).value("ok", true));
  EXPECT_FALSE(call("apply_standard_specs", {{"items", {{{"row", "nothing"}}}}}).value("ok", true));
  const auto steps = m.history().undoCount();
  const json done = ok("apply_standard_specs", {{"all", true}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  std::set<std::string> in;
  for (const json& a : done.at("applied")) {
    in.insert(a.at("field"));
    EXPECT_FALSE(a.at("source").get<std::string>().empty());
  }
  EXPECT_EQ(in, one);
  EXPECT_EQ(value("spec_inputs.standard"), "");  // two of them: left to choose
  EXPECT_EQ(done.at("left_counts").at("standard"), 0);
  EXPECT_EQ(done.at("left_counts").at("choose"), static_cast<int>(several.size()));
  const json chosen = ok("apply_standard_specs", {{"items", {{{"row", "standard-mokko-r7"}}}}, {"left", false}});
  EXPECT_EQ(chosen.at("applied").size(), 1u);
  EXPECT_FALSE(chosen.contains("left"));
  // On the sheets of the construction set: the value and the note.
  doc::DrawingSetSpec spec;
  spec.purpose = doc::kConstructionPurpose;
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set);
  std::string words;
  for (std::size_t i = 0; i < set->sheets.size(); ++i)
    if (has(set->names[i], "特記仕様書"))
      for (const draw::Item& item : set->sheets[i].items) words += item.text;
  EXPECT_TRUE(has(words, "標準の仕様による値："));
  EXPECT_TRUE(has(words, "手すり先行工法"));
}

TEST_F(StdSpec, TheNoteGoesWithItsMarkThoughTheSheetsAreKept) {
  house();
  doc::DrawingSetSpec spec;
  spec.purpose = doc::kConstructionPurpose;
  spec.cache = doc::sharedDrawingSetCache();
  const auto notes = [&] {
    const auto set = doc::drawingSet(m.document(), spec);
    int n = 0;
    if (set)
      for (const draw::Sheet& sheet : set->sheets)
        for (const draw::Item& item : sheet.items) n += has(item.text, "標準の仕様による値：");
    return set ? n : -1;
  };
  EXPECT_EQ(notes(), 0);
  ASSERT_TRUE(doc::applyStandards(m, {{"spec_inputs.temp_protection", "protection-mokko-r7"}}));
  EXPECT_EQ(notes(), 1);
  EXPECT_EQ(notes(), 1);
  const std::string words = value("spec_inputs.temp_protection");
  ok("set_spec_inputs", {{"items", {{"temp_protection", ""}}}});
  EXPECT_EQ(notes(), 0);
  ok("set_spec_inputs", {{"items", {{"temp_protection", words}}}});  // the same words, by a person
  EXPECT_EQ(notes(), 0);
  m.history().undo();
  m.history().undo();
  EXPECT_EQ(notes(), 1);
}
