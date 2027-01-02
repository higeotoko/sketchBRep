// Lane submitset (docs/lanes/submitset.md): the drawing set for the 確認申請 (提出用) and the set kept by the office
// (保存用). A 特定木造建築物 (timber, no structural calculation: 施行規則 第1条の3 第1項第1号イ(2)) attaches no framing
// plans nor 軸組図; whether there was a calculation is the person's input, and without it nothing is left out.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/SubmissionSet.h"

#include <algorithm>

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

bool framing(const std::string& name) {
  return has(name, "床伏図") || has(name, "小屋伏図") || has(name, "基礎伏図") || has(name, "土台伏図") || has(name, "下屋伏図") ||
         has(name, "軸組図");
}

// Lane forms1: the sheets of the 確認申請書 and the 建築計画概要書 (the application and kept sets begin with them). Lane
// otherlaw1: and the table 「その他の申請・届出」 after the 計画概要 (those sets only).
bool isForm(const std::string& name) {
  return name.rfind("確認申請書", 0) == 0 || name.rfind("建築計画概要書", 0) == 0 || name == "その他の申請・届出";
}
std::size_t forms(const doc::DrawingSet& set) {
  return static_cast<std::size_t>(std::count_if(set.names.begin(), set.names.end(), isForm));
}

std::vector<std::string> words(const doc::DrawingSet& set, std::size_t sheet) {
  std::vector<std::string> out;
  for (const auto& i : set.sheets[sheet].items)
    if (i.kind == sbr::draw::Item::Kind::Text) out.push_back(i.text);
  return out;
}

bool anyWord(const doc::DrawingSet& set, std::size_t sheet, const std::string& part) {
  const auto w = words(set, sheet);
  return std::any_of(w.begin(), w.end(), [&](const std::string& t) { return has(t, part); });
}

struct SubmitSet : testing::Test {
  doc::Modeler m;
  CommandApi api{m};
  std::shared_ptr<doc::DrawingSetCache> cache = doc::newDrawingSetCache();  // the views made once for the three sets
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  // A two-storey timber house of 6 x 4 bays (gable): framing plans and 軸組図 in its set.
  void house() {
    ok("generate_frame", {{"preview", false}, {"expected_revision", m.history().revision()},
                          {"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.cache = cache;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  // The list's sheets (図面リスト..., after the cover).
  std::vector<std::size_t> listSheets(const doc::DrawingSet& s) {
    std::vector<std::size_t> out;
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (s.names[k].rfind("図面リスト", 0) == 0) out.push_back(k);
    return out;
  }
  bool listSays(const doc::DrawingSet& s, const std::string& part) {
    for (std::size_t k : listSheets(s))
      if (anyWord(s, k, part)) return true;
    return false;
  }
};
}  // namespace

TEST(SubmitSetRules, SubmittedWordsSayWhatTheSheetShows) {
  EXPECT_EQ(doc::withoutFramingSheets("位置は基礎伏図の印（凡例のアンカーボルト）"), "位置はこの配置による（土台の継手の上木側・耐力壁の両端の柱の近く、間隔の上限の中）");
  EXPECT_FALSE(doc::pointsAtFramingSheet(doc::withoutFramingSheets("寸法・配筋は基礎伏図と基礎の断面詳細図による")));
  // Lane drawreview5: the 接合金物の一覧's rows as every set has them now
  for (const char* said : {"位置は基礎伏図の○（凡例のアンカーボルト M12）", "定尺を超える所。伏図に印は描いていない（位置は実施図の伏図の注）",
                           "基礎伏図の△の柱（金物の略称の「×2」は 1 本の柱に 2 本）。"})
    EXPECT_FALSE(has(doc::withoutFramingSheets(said), "伏図")) << doc::withoutFramingSheets(said);
  EXPECT_EQ(doc::withoutFramingSheets("床の構成"), "床の構成");
  // The notice of the wall calculation: the basis kept, the disclaimers left out.
  const std::string notice = "意匠・概略の検討用。入力した耐力壁と荷重による壁量比較で、建物全体の安全・法適合の判定ではありません。"
                             "壁量の根拠: 告示1100号／施行 2025-04-01／版 1。最新の基準を確認します。四分割法は別欄に計算。";
  EXPECT_EQ(doc::asSubmittedCalculation(notice), "壁量の根拠: 告示1100号／施行 2025-04-01／版 1。四分割法は別欄に計算。");
  EXPECT_EQ(doc::asSubmittedCalculation("概略検討用／断面・接合未照査"), "");
  EXPECT_EQ(doc::asSubmittedCalculation("1階 X 方向 存在 54.60 m"), "1階 X 方向 存在 54.60 m");
}

TEST(SubmitSetRules, SpecificTimberIsThePersonsWord) {
  doc::Modeler m;
  // Nothing given: 未入力, nothing applies.
  auto r = doc::specificTimberReading(m.document());
  EXPECT_EQ(r.state, "未入力");
  EXPECT_FALSE(r.applies());
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造"}}));
  r = doc::specificTimberReading(m.document());
  EXPECT_EQ(r.state, "該当");
  EXPECT_TRUE(r.applies());
  EXPECT_TRUE(has(r.reason, "第1条の3 第1項第1号イ(2)")) << r.reason;
  // A structural calculation: not a 特定木造建築物.
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "calculation"}, {"structure", "木造"}}));
  EXPECT_EQ(doc::specificTimberReading(m.document()).state, "該当しない");
  // Not timber, or partly not: not left out.
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "鉄骨造"}}));
  EXPECT_EQ(doc::specificTimberReading(m.document()).state, "該当しない");
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造、一部鉄骨造"}}));
  EXPECT_EQ(doc::specificTimberReading(m.document()).state, "要確認");
  // The structure not given and no timber frame in the model: 要確認.
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", ""}}));  // given items are merged
  EXPECT_EQ(doc::specificTimberReading(m.document()).state, "要確認");
  // The sheets by name: the framing plans and the 軸組図, not the 屋根伏図 nor the 杭位置図.
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造"}}));
  const doc::SubmissionRules rules(m.document());
  for (const char* name : {"基礎・土台伏図", "2階床伏図", "小屋伏図", "下屋伏図", "Y1通り軸組図", "1階床伏図（1/2）"})
    EXPECT_TRUE(rules.use(name).keepOnly) << name;
  for (const char* name : {"屋根伏図", "杭位置図", "1FL 平面図", "仕様表", "壁量計算表", "柱頭柱脚金物算定表（1/2）", "構造詳細図（仕様）"})
    EXPECT_FALSE(rules.use(name).keepOnly) << name;
  EXPECT_TRUE(doc::validDrawingSetPurpose("submit"));
  EXPECT_FALSE(doc::validDrawingSetPurpose("submission"));
}

TEST_F(SubmitSet, ASpecificTimberHousesApplicationLeavesTheFramingOut) {
  house();
  // Without the input: the application's set is the whole set, and it says why.
  const doc::DrawingSet whole = set("all");
  ASSERT_GT(std::count_if(whole.names.begin(), whole.names.end(), framing), 3);
  const doc::DrawingSet unknown = set("submit");
  // Lane forms1: the application and kept sets begin with the 確認申請書・建築計画概要書 (not in the whole set). Lane beams3: the
  // 横架材の検討表 (a reference check) is the one sheet kept only whatever the input: left out of the application's set.
  const auto beamTablePages = std::count_if(whole.names.begin(), whole.names.end(), [](const std::string& n) { return n.rfind("横架材の検討表", 0) == 0; });
  // (the pages of one list count once: a note the application leaves out can make its 部材符号表 a page shorter, lane housefix1)
  const auto morePages = [](const doc::DrawingSet& s) {
    return static_cast<std::size_t>(std::count_if(s.names.begin(), s.names.end(), [](const std::string& n) {
      return n.rfind("部材符号表（", 0) == 0 && n.rfind("部材符号表（1/", 0) != 0;
    }));
  };
  EXPECT_EQ(unknown.names.size() - morePages(unknown) - forms(unknown) + static_cast<std::size_t>(beamTablePages), whole.names.size() - morePages(whole));
  EXPECT_TRUE(listSays(unknown, "未入力")) << "the list should say the input is missing";
  EXPECT_EQ(listSays(whole, "保存のみ"), beamTablePages > 0) << "the 区分 column only when something is kept only";

  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造"}}));
  const doc::DrawingSet all = set("all");
  const doc::DrawingSet submit = set("submit");
  const doc::DrawingSet keep = set("keep");
  const auto framingCount = std::count_if(all.names.begin(), all.names.end(), framing);
  ASSERT_GT(framingCount, 3);
  // The application: no framing plan, no 軸組図; numbered anew from 00 without gaps; the list says what was left out.
  EXPECT_EQ(std::count_if(submit.names.begin(), submit.names.end(), framing), 0);
  EXPECT_LE(submit.names.size() - forms(submit) + static_cast<std::size_t>(framingCount), all.names.size());
  std::vector<std::string> numbers;
  for (const auto& n : submit.numbers)
    if (n.size() == 4) numbers.push_back(n);  // A-00, A-02 ... (the list's pages are A-01-1 ...)
  for (std::size_t k = 1; k < numbers.size(); ++k) EXPECT_LT(numbers[k - 1], numbers[k]);
  ASSERT_FALSE(listSheets(submit).empty());
  EXPECT_EQ(submit.names[listSheets(submit).front()].rfind("図面リスト（提出用）", 0), 0u) << submit.names[listSheets(submit).front()];
  EXPECT_TRUE(listSays(submit, "添付しない図面を外しました"));
  EXPECT_TRUE(listSays(submit, "仕様表"));
  EXPECT_TRUE(anyWord(submit, 0, "確認申請の提出用")) << "the cover names the set";
  // The kept set: every sheet, the list's 区分 saying which are kept only.
  EXPECT_EQ(keep.names.size() - forms(keep), all.names.size());
  EXPECT_EQ(keep.names[listSheets(keep).front()].rfind("図面リスト（保存用）", 0), 0u);
  EXPECT_TRUE(listSays(keep, "保存のみ"));
  EXPECT_TRUE(listSays(keep, "建築士法 第24条の4"));
  EXPECT_TRUE(anyWord(keep, 0, "保存用"));
  // The whole set as before, with the column when some sheets are kept only.
  EXPECT_TRUE(listSays(all, "保存のみ"));
  // The application's plans show the beams over each storey (dashed, with their sections); the whole set's do not.
  // Lane plainplan1: on one sheet of the storey, its 耐力壁配置図 where the set has one (the plan as plans are), else the plan.
  const auto withBeams = [](const doc::DrawingSet& s, const std::string& storey) {
    std::vector<std::string> out;
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (has(s.names[k], storey) && std::any_of(s.sheets[k].items.begin(), s.sheets[k].items.end(), [](const auto& i) { return i.legend == "上部の床梁・小屋梁（破線）"; }))
        out.push_back(s.names[k]);
    return out;
  };
  for (const char* storey : {"1FL", "2FL"}) {
    const auto on = withBeams(submit, storey);
    ASSERT_EQ(on.size(), 1u) << storey;
    const bool walls = std::any_of(submit.names.begin(), submit.names.end(), [&](const std::string& n) { return has(n, storey) && has(n, "耐力壁配置図"); });
    EXPECT_TRUE(has(on.front(), walls ? "耐力壁配置図" : "平面図")) << on.front();
    EXPECT_TRUE(withBeams(all, storey).empty()) << storey;
  }
  // Lane submitset (模擬審査 S-1): words still 未入力・要確認 counted, the cover and the list say 未完; the other sets not.
  EXPECT_GT(submit.unfinished, 0);
  EXPECT_FALSE(submit.unfinishedSheets.empty());
  EXPECT_TRUE(anyWord(submit, 0, "未完"));
  EXPECT_NE(submit.names[listSheets(submit).front()].find("未完"), std::string::npos);
  EXPECT_EQ(all.unfinished, 0);
  EXPECT_FALSE(anyWord(all, 0, "未完"));
  // S-4: no sheet of the application set but its list points at a framing plan left out; S-6: its calculation notes are the
  // designer's (no 「判定ではありません」「最新の基準を確認」); the whole set keeps both.
  const auto saysOn = [&](const doc::DrawingSet& s, const std::string& part, bool listsToo) {
    int n = 0;
    for (std::size_t k = 0; k < s.names.size(); ++k) {
      if (!listsToo && (k == 0 || s.names[k].rfind("図面リスト", 0) == 0)) continue;
      for (const auto& w : words(s, k))
        if (has(w, part)) ++n;
    }
    return n;
  };
  for (const char* pointer : {"基礎伏図", "土台伏図", "伏図の", "軸組図"}) EXPECT_EQ(saysOn(submit, pointer, false), 0) << pointer;
  EXPECT_GT(saysOn(all, "土台伏図", false), 0);
  for (const char* disclaimer : {"判定ではありません", "最新の基準を確認", "概略検討用", "概略の検討用"})
    EXPECT_EQ(saysOn(submit, disclaimer, true), 0) << disclaimer;
  EXPECT_EQ(saysOn(all, "概略検討用", true), 0);  // lane plainframe1 (10): the framing plans' stamp is the check's, on no set's paper
  EXPECT_TRUE(std::any_of(all.sheets.begin(), all.sheets.end(), [](const sbr::draw::Sheet& s) {
    return std::any_of(s.leftOutWords.begin(), s.leftOutWords.end(), [](const std::string& w) { return has(w, "概略検討用"); });
  }));
  // A sheet of the application set by its name: a framing plan is not one.
  doc::DrawingSetSpec spec;
  spec.purpose = "submit";
  spec.cache = cache;
  const auto framingName = *std::find_if(all.names.begin(), all.names.end(), framing);
  EXPECT_FALSE(doc::drawingSetSheet(m.document(), spec, framingName)) << framingName;
}

TEST_F(SubmitSet, AStructuralCalculationAttachesTheFraming) {
  house();
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "calculation"}, {"structure", "木造"}}));
  const doc::DrawingSet submit = set("submit");
  EXPECT_GT(std::count_if(submit.names.begin(), submit.names.end(), framing), 3);
  EXPECT_TRUE(listSays(submit, "構造計算で安全性を確かめた"));
}

TEST_F(SubmitSet, TheSpecificationTableStandsForTheFraming) {
  house();
  auto table = doc::specificationTable(m.document());
  const auto row = [&](const std::string& item) -> const std::vector<std::string>* {
    for (const auto& r : table.rows)
      if (r.size() >= 4 && has(r[1], item)) return &r;
    return nullptr;
  };
  for (const char* item : {"令第44条", "令第45条第1項", "令第45条第4項", "令第46条第3項", "令第46条第4項", "小屋組の接合"})
    EXPECT_TRUE(row(item)) << item;
  for (const char* item : {"令第42条第1項", "令第42条第2項", "令第43条第1項", "令第43条第4項", "令第43条第5項", "令第43条第6項"})
    EXPECT_TRUE(row(item)) << item;
  ASSERT_TRUE(row("令第44条"));
  EXPECT_EQ((*row("令第44条"))[3], "未入力");
  EXPECT_TRUE(has((*row("令第45条第1項"))[2], "筋かい")) << (*row("令第45条第1項"))[2];
  // Given by the person: the rows say so.
  ok("set_structural_specs", {{"beam_notch", "中央部付近の下側に欠き込みなし"}, {"brace_notch", "欠き込みなし"},
                              {"floor_bracing", "床組 構造用合板 24、小屋ばり組 火打ちばり、振れ止めあり"}, {"rafter_tie", "ひねり金物 ST-15"},
                              {"source", "特記仕様書"}});
  table = doc::specificationTable(m.document());
  EXPECT_EQ((*row("令第44条"))[3], "入力済み");
  EXPECT_EQ((*row("令第45条第4項"))[2], "欠き込みなし");
  EXPECT_TRUE(has((*row("令第46条第3項"))[2], "構造用合板 24"));
  EXPECT_EQ((*row("小屋組の接合"))[3], "入力済み");
  // Read back as given.
  const auto specs = doc::structuralSpecsOf(m.document());
  EXPECT_EQ(specs.beamNotch, "中央部付近の下側に欠き込みなし");
  EXPECT_EQ(specs.braceNotch, "欠き込みなし");
}

TEST_F(SubmitSet, TheCommandsTakeThePurpose) {
  const json bad = call("export_drawing_set", {{"folder", "."}, {"purpose", "submission"}});
  EXPECT_FALSE(bad.value("ok", true));
  const json badCheck = call("check_drawing_set", {{"purpose", "x"}});
  EXPECT_FALSE(badCheck.value("ok", true));
  // The outline's field is one of the form's choices.
  EXPECT_FALSE(m.setProjectOutline({{"structural_method", "maybe"}}));
}

// Lane submitset (ペルソナ点検 F-24): a 新3号 building (平屋、延べ 200 ㎡以下) designed by a 建築士 attaches none of the structural
// documents (施行規則 第1条の3 第5項第2号 表二: 表一 の付近見取図・配置図・各階平面図以外、表二の令第10条第3号イ〜ハの規定に係る
// 図書; 法第20条 is of イ): its application set has none of the wall quantity's, N value's and joints' sheets either.
TEST_F(SubmitSet, AClassThreeHouseByAnArchitectAttachesNoStructuralSheets) {
  ok("generate_frame", {{"preview", false}, {"expected_revision", m.history().revision()},
                        {"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}}}});
  ASSERT_TRUE(m.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                   {"fire_zone", "article22"}, {"city_planning", "urbanization"}, {"structural_method", "specification"},
                                   {"structure", "木造"}}));
  const doc::DrawingSet submit = set("submit");
  const doc::DrawingSet all = set("all");
  const auto structural = [](const std::string& n) {
    for (const char* w : {"構造詳細図", "仕様表", "構造材料", "地盤説明", "壁量", "耐力壁", "柱頭柱脚", "金物", "伏図", "軸組図"})
      if (has(n, w) && !has(n, "建築基準法関係")) return true;
    return false;
  };
  EXPECT_GT(std::count_if(all.names.begin(), all.names.end(), structural), 5);
  for (const auto& n : submit.names) EXPECT_FALSE(structural(n)) << n;
  for (const char* kept : {"平面図", "立面図"})
    EXPECT_TRUE(std::any_of(submit.names.begin(), submit.names.end(), [&](const std::string& n) { return has(n, kept); })) << kept;
  // Lane reviewfix1 (excheck1 §4 の 5): no sheet of it points at one left out; the list's own note naming them is not a pointer.
  for (const auto& f : doc::checkDrawingSetContents(m.document(), submit)) EXPECT_NE(f.kind, "sheet_reference_missing") << f.text;
  const doc::SubmissionRules rules(m.document());
  EXPECT_EQ(doc::withoutLeftOutDetails("寸法は構造詳細図（べた基礎の断面）による", rules), std::string("寸法は") + doc::kDetailNotAttached + "による");
}

// Lane reviewfix1 (review10 §2 の 9): the 詳しくは column of a 特定木造建築物's application set names no framing sheet.
TEST_F(SubmitSet, TheWhereColumnNamesNoSheetLeftOut) {
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造"}}));
  const doc::SubmissionRules rules(m.document());
  ASSERT_TRUE(rules.timber().applies());
  EXPECT_EQ(doc::withoutLeftOutSheets("小屋伏図・軸組図", rules), "―");
  EXPECT_EQ(doc::withoutLeftOutSheets("接合金物の一覧・軸組図", rules), "接合金物の一覧");
  EXPECT_EQ(doc::withoutLeftOutSheets("使用構造材料一覧表・基礎・土台伏図・仕様表", rules), "使用構造材料一覧表・仕様表");
  EXPECT_EQ(doc::withoutLeftOutSheets("構造詳細図（筋かい・継手・梁端）・壁量計算表", rules), "構造詳細図（筋かい・継手・梁端）・壁量計算表");
  EXPECT_EQ(doc::withoutLeftOutSheets("", rules), "");
}

// Lane submitset (ペルソナ点検 F-20): the set the project chose (図面一式の窓 keeps it in the drawing choices) is what the AI's
// commands give when they are not told one: the screen and the AI see the same sheets and the same words left to decide.
TEST_F(SubmitSet, TheProjectsChoiceIsTheCommandsDefault) {
  house();
  ASSERT_TRUE(m.setProjectOutline({{"structural_method", "specification"}, {"structure", "木造"}}));
  const json whole = ok("check_drawing_set", {{"limit", 1}});
  EXPECT_EQ(whole.value("unfinished", -1), 0);
  ok("set_drawing_choices", {{"drawing_set_purpose", "submit"}});
  EXPECT_EQ(doc::drawingChoices(m.document()).drawingSetPurpose, "submit");
  const json chosen = ok("check_drawing_set", {{"limit", 1}});
  std::size_t formSheets = 0;  // lane forms1: the application set begins with the forms
  for (const auto& s : chosen.at("sheets")) formSheets += isForm(s.value("name", std::string()));
  EXPECT_LT(chosen.at("sheets").size() - formSheets, whole.at("sheets").size());
  EXPECT_GT(chosen.value("unfinished", 0), 0);
  // Told one, the command gives it.
  const json told = ok("check_drawing_set", {{"limit", 1}, {"purpose", "all"}});
  EXPECT_EQ(told.at("sheets").size(), whole.at("sheets").size());
  // One undo step.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(doc::drawingChoices(m.document()).drawingSetPurpose, "all");
}

// Lane bugfix2 (コードレビュー 1): what is left to decide is counted from the marks (a cell 「未入力」「要確認」), once a row, not
// from the sentences that say what those words mean (「入力の無い欄は「未入力」」「…比べ、要確認）。」, always on some sheets).
TEST(SubmitSetRules, TheUnfinishedAreTheMarksNotTheNotes) {
  sbr::draw::Sheet sheet;
  sheet.scale = 1.0;
  const auto text = [&](const std::string& t, double x, double y) {
    sbr::draw::Item i;
    i.kind = sbr::draw::Item::Kind::Text;
    i.text = t;
    i.points = {{x, y}};
    sheet.items.push_back(i);
  };
  text("値は入力から。入力の無い欄は「未入力」（推し量って埋めていない）。", 10, 200);
  text("床・基礎壁は外気に接する部分として比べ、要確認）。外気に接する床のうち", 10, 195);
  text("指定の値は計画概要に入れた物（未入力の時は「指定 未入力」）。", 10, 190);  // as DraftTables.cpp writes it
  EXPECT_EQ(doc::unfinishedWords(sheet), (std::pair<int, int>{0, 0}));
  // a row of the 仕様表: its 内容 and its 状態 both 未入力 — one thing left
  text("未入力（構造の仕様の「横架材の欠き込み」）", 80, 150);
  text("未入力", 200, 150);
  // a row 要確認
  text("要確認", 200, 140);
  // a cell that says it among others (面積の表: 「27.64 %（指定 未入力）」)
  text("27.64 %（指定 未入力）", 80, 130);
  EXPECT_EQ(doc::unfinishedWords(sheet), (std::pair<int, int>{2, 1}));
}

// Lane drawreview5: a note's sentence that sets something 未入力・要確認 counts (it was passed over with the explanations), a
// note broken into lines once, and a row 「規定外」 by itself.
TEST(SubmitSetRules, ANoteThatLeavesSomethingOpenCounts) {
  const auto counted = [](const std::vector<std::string>& lines) {
    sbr::draw::Sheet sheet;
    sheet.scale = 1.0;
    double y = 200;
    for (const std::string& t : lines) {
      sbr::draw::Item i;
      i.kind = sbr::draw::Item::Kind::Text;
      i.text = t;
      i.points = {{10, y -= 5}};
      sheet.items.push_back(i);
    }
    const auto [missing, check] = doc::unfinishedWords(sheet);
    return std::vector<int>{missing, check, doc::outsideRows(sheet)};
  };
  using N = std::vector<int>;
  EXPECT_EQ(counted({"注2　記号の無い柱 20 本：N値計算に入っていません。柱頭・柱脚の接合方法は 未入力（「金物なし」ではありません）。"}), (N{1, 0, 0}));
  EXPECT_EQ(counted({"注2　記号の無い柱 20 本：N値計算に入っていません。柱頭・柱脚の接合方法は 未", "　 　入力（「金物なし」ではありません）。"}), (N{1, 0, 0}));
  EXPECT_EQ(counted({"注1　要確認：開口の上に残るコンクリートは 220 mm で、入りません。水平に折って描いています。"}), (N{0, 1, 0}));
  EXPECT_EQ(counted({"注5　換気扇の位置は各階平面図。電気の機器（分電盤）の位置は未入力。"}), (N{1, 0, 0}));
  EXPECT_EQ(counted({"和室（1FL）　未入力。排煙設備を設けるか、設けない根拠を記入する。"}), (N{1, 0, 0}));
  // what the words mean
  EXPECT_EQ(counted({"未入力：値をまだ入れていない。", "Wd は壁量計算の入力から。入力が無い階は未入力。", "含水率の空欄は未入力です（措置は、仕様表）。",
                     "下端で測る。一部だけ覆う時は要確認、測り方は確かめる。", "値は出典のままです（未入力は原図に無い値。埋めていません）。",
                     "凡例：規定外・不足＝外側／要確認＝人が確かめる／未入力＝値が無い。"}),
            (N{0, 0, 0}));
  EXPECT_EQ(counted({"未入力（外気に接するかの入力が無い基礎壁 1。上の行に含む）"}), (N{0, 0, 0}));
  EXPECT_EQ(counted({"規定外", "規定内"}), (N{0, 0, 1}));
  EXPECT_TRUE(has(doc::unfinishedCoverWords(3, true), "未入力・要確認・規定外 3 か所"));
  EXPECT_TRUE(has(doc::unfinishedCoverWords(3), "未入力・要確認 3 か所"));
}

// Lane drawreview5: a 新3号 building by a 建築士 leaves the framing plans out with 「構造の確かめ方」 not given too: the list does
// not say they are in, and a note that names a sheet left out says it is in the kept set.
TEST(SubmitSetRules, TheWordsFollowTheSheetsLeftOut) {
  doc::Modeler m;
  const std::vector<std::string> framingSheets{"基礎・土台伏図", "小屋伏図", "X1通り軸組図"};
  const auto listed = [&](const std::vector<std::string>& made) {
    std::string all;
    for (const auto& n : doc::SubmissionRules(m.document()).listNotes("submit", {}, made)) all += n + "\n";
    return all;
  };
  EXPECT_TRUE(has(listed(framingSheets), "伏図・軸組図も提出用に入れています"));
  EXPECT_EQ(doc::SubmissionRules(m.document()).withKeptSheets("（地盤面は地盤面算出表）"), "（地盤面は地盤面算出表）");  // in the set
  ASSERT_TRUE(m.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                   {"fire_zone", "article22"}, {"city_planning", "urbanization"}}));
  const doc::SubmissionRules rules(m.document());
  ASSERT_TRUE(rules.use("小屋伏図").keepOnly);
  EXPECT_FALSE(has(listed(framingSheets), "も提出用に入れています")) << listed(framingSheets);
  EXPECT_TRUE(has(listed(framingSheets), "伏図・軸組図は提出用に入れていません")) << listed(framingSheets);
  EXPECT_EQ(rules.withKeptSheets("（地盤面は地盤面算出表）"), "（地盤面は保存用の地盤面算出表）");
  EXPECT_EQ(rules.withKeptSheets("基礎・土台伏図と構造詳細図（べた基礎の断面）による"),
            "保存用の基礎・土台伏図と保存用の構造詳細図（べた基礎の断面）による");
  EXPECT_EQ(rules.withKeptSheets("小屋伏図・軸組図"), "保存用の小屋伏図・軸組図");
  EXPECT_EQ(rules.withKeptSheets("位置は「地盤面算出表」"), "位置は保存用の「地盤面算出表」");
  for (const char* same : {"室の表", "杭の仕様表", "断熱仕様表", "第1項 表二（基礎・地盤説明書）", "原図 S-4 基礎伏図", "保存用の仕様表"})
    EXPECT_EQ(rules.withKeptSheets(same), same);
}
