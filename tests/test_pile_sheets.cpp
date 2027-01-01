// Lane pile2 (docs/lanes/pile2.md): the piles on paper and in the checks, on small houses of the test's own (not an
// example's): a mat foundation with piles on and off the grid lines, a pads foundation with piles, and the same house
// without piles (nothing of it changes).
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/PileSheets.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

json spec() {
  return {{"kind", "steel_pipe"}, {"method", "試験の工法"}, {"install", "rotary"}, {"approval", "certified"},
          {"pipe_d", 114.3},     {"pipe_t", 4.5},          {"wing_d", 300},      {"wing_t", 9},
          {"length", 4000},      {"count_spec", 6},        {"source", "テストの杭の図"}};
}

struct PileSheets : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // A one-storey frame of 4 x 3 bays (3640 x 2730).
  void frame() {
    frameId = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"preview", false},
                                    {"expected_revision", m.history().revision()}})
                  .at("frame");
  }
  std::string foundation(const std::string& type, json piles = nullptr, json sources = nullptr) {
    json inputs = {{"frame", frameId}};
    if (type != "strip") inputs["type"] = type;
    if (!piles.is_null()) inputs["piles"] = piles;
    if (!sources.is_null()) inputs = {{"type", type}, {"sources", sources}, {"piles", piles}};
    return ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}})
        .at("foundation");
  }
  // Seven piles: the corners and the long sides' middles on the grid lines, and one off them (455 along X).
  static json places() {
    return json::array({{0, 0}, {2 * M, 0}, {4 * M, 0}, {0, 3 * M}, {2 * M, 3 * M}, {4 * M, 3 * M}, {M / 2, 0}});
  }
  DrawingSet set() {
    DrawingSetSpec s;
    const auto made = drawingSet(m.document(), s);
    EXPECT_TRUE(made) << (made ? "" : made.error());
    return made ? *made : DrawingSet{};
  }
  static std::vector<std::string> words(const draw::Sheet& sheet) {
    std::vector<std::string> out;
    for (const auto& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text) out.push_back(i.text);
    return out;
  }
  static bool has(const std::vector<std::string>& w, const std::string& part) {
    return std::any_of(w.begin(), w.end(), [&](const std::string& s) { return s.find(part) != std::string::npos; });
  }
  static int find(const DrawingSet& s, const std::string& name) {
    for (std::size_t i = 0; i < s.names.size(); ++i)
      if (s.names[i] == name) return static_cast<int>(i);
    return -1;
  }
  const FoundationRow* row(const FoundationGroundStudy& study, const std::string& part, const std::string& item) {
    for (const auto& r : study.rows)
      if (r.part.find(part) != std::string::npos && r.item == item) return &r;
    return nullptr;
  }
};
}  // namespace

// The house with piles: the 杭位置図 right after the 基礎・土台伏図, with the numbers, the off-grid pile's distance and the
// tables; the ⊕ marks on the 基礎・土台伏図; the piles' solids drawn nowhere on paper.
TEST_F(PileSheets, PilePlanSheetAfterTheFoundationPlan) {
  frame();
  const std::string root = foundation("mat");
  const DrawingSet without = set();
  EXPECT_EQ(find(without, "杭位置図"), -1);
  const int bare = find(without, "基礎・土台伏図");
  ASSERT_GE(bare, 0);
  ok("set_foundation_piles", {{"foundation", root}, {"spec", spec()}, {"at", places()}});
  ASSERT_TRUE(hasPiles(m.document()));
  const DrawingSet with = set();
  const int plan = find(with, "基礎・土台伏図"), piles = find(with, "杭位置図");
  ASSERT_GE(piles, 0);
  EXPECT_EQ(piles, plan + 1);
  const auto w = words(with.sheets[piles]);
  for (const char* n : {"P1", "P4", "P7"}) EXPECT_TRUE(has(w, n)) << n;
  EXPECT_TRUE(has(w, "455"));  // P7: 455 from the nearest grid line
  EXPECT_TRUE(has(w, "杭（基礎ぐい）の中心"));  // the legend
  EXPECT_TRUE(with.sheets[piles].symbols.count("foundation_pile"));
  // Its tables: beside it, or on A3 on sheets of their own right after it (docs/378).
  std::vector<std::string> all = w;
  for (const char* name : {"杭の仕様表", "杭の位置"})
    if (const int k = find(with, name); k >= 0) {
      EXPECT_GT(k, piles);
      for (const auto& t : words(with.sheets[k])) all.push_back(t);
    }
  EXPECT_TRUE(has(all, "杭の仕様表"));
  EXPECT_TRUE(has(all, "試験の工法"));
  EXPECT_TRUE(has(all, "モデル 7 本（図書 6 本）"));
  EXPECT_TRUE(has(all, "杭の位置"));
  // The 基礎・土台伏図: the marks and their legend row, no numbers (they are the 杭位置図's).
  const auto planWords = words(with.sheets[plan]);
  EXPECT_TRUE(with.sheets[plan].symbols.count("foundation_pile"));
  EXPECT_TRUE(has(planWords, "杭（基礎ぐい）の中心"));
  EXPECT_FALSE(has(planWords, "P7"));
  // The other sheets: the same as without the piles (the solids under the ground are not drawn).
  for (std::size_t i = 0; i < without.names.size(); ++i) {
    if (static_cast<int>(i) == bare) continue;
    const std::string& name = without.names[i];
    if (name.find("基礎・地盤説明書") != std::string::npos || name.find("構造詳細図（べた基礎") != std::string::npos ||
        name.find("仕様表") != std::string::npos || name.find("図面リスト") != std::string::npos)
      continue;  // the piles' rows and head are on these (below), the list names the new sheets
    const int j = find(with, name);
    ASSERT_GE(j, 0) << name;
    EXPECT_EQ(with.sheets[j].items.size(), without.sheets[i].items.size()) << name;
  }
  // export_drawing pile_plan: the 杭位置図 alone; only with the foundation preset.
  const json r = json::parse(api.execute(json{{"command", "export_drawing"},
                                              {"args", {{"path", (testing::TempDir() + "piles.dxf")}, {"kind", "framing"},
                                                        {"preset", "first_floor"}, {"pile_plan", true}}}}
                                             .dump()));
  EXPECT_FALSE(r.value("ok", true));
  ok("export_drawing", {{"replace", true}, {"path", testing::TempDir() + "piles.dxf"}, {"kind", "framing"}, {"preset", "foundation"}, {"pile_plan", true}});
}

// The 杭の仕様表 and the places: 未入力 where not given, the grid reference, the count against the 図書's.
TEST_F(PileSheets, TablesSayWhatIsGivenAndWhere) {
  frame();
  foundation("mat", {{"spec", spec()}, {"at", places()}});
  const draw::Table t = pileSpecTable(m.document());
  const auto value = [&](const std::string& item) {
    for (const auto& r : t.rows)
      if (r[0] == item) return r[1];
    return std::string("(none)");
  };
  EXPECT_EQ(value("鋼管の径"), "114.3 mm");
  EXPECT_EQ(value("鋼管の材質"), "未入力");
  EXPECT_EQ(value("支持層"), "未入力");
  EXPECT_EQ(value("長期許容支持力（kN/本）"), "未入力");
  EXPECT_EQ(value("施工方法"), "回転貫入（回転圧入）");
  EXPECT_EQ(value("本数"), "モデル 7 本（図書 6 本）");
  EXPECT_EQ(value("長さの計"), "28 m");
  EXPECT_EQ(value("出典"), "テストの杭の図");
  bool open = false;
  for (const auto& n : t.notes) open = open || n.find("鋼管ぐいの肉厚（要確認") != std::string::npos;
  EXPECT_TRUE(open);
  const draw::Table p = pilePlaceTable(m.document());
  ASSERT_EQ(p.rows.size(), 7u);
  EXPECT_EQ(p.rows[6][0], "P7");
  EXPECT_NE(p.rows[6][1].find("+455"), std::string::npos) << p.rows[6][1];
  EXPECT_EQ(p.rows[0][1].find('+'), std::string::npos) << p.rows[0][1];  // on both lines
  EXPECT_EQ(p.rows[0][3], "4000 mm");
  // foundation_piles tells the same place.
  const json read = ok("foundation_piles");
  EXPECT_EQ(read.at("plans")[0].at("piles")[6].at("grid"), p.rows[6][1]);
}

// The 基礎・地盤説明書: the plan's 種類 with the piles (基礎ぐいを用いた構造: any 長期許容応力度, under 20 too) and the piles'
// rows under it; the section detail draws the pile's head under the stem and says its detail is the method's.
TEST_F(PileSheets, GroundTableAndSectionDetailHaveThePiles) {
  frame();
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"allowable_kn_m2", 15}, {"source", "テストの調査"}});
  const std::string root = foundation("mat");
  const auto before = foundationGroundStudy(m.document());
  EXPECT_EQ(row(before, "", "種類")->result, "規定外");  // 15 kN/m² without piles
  ok("set_foundation_piles", {{"foundation", root}, {"spec", spec()}, {"at", places()}});
  const auto study = foundationGroundStudy(m.document());
  const auto* type = row(study, "", "種類");
  ASSERT_TRUE(type);
  EXPECT_NE(type->value.find("＋基礎ぐい（鋼管杭 7 本）"), std::string::npos) << type->value;
  EXPECT_EQ(type->result, "規定内");
  ASSERT_TRUE(row(study, "（基礎ぐい）", "鋼管ぐいの肉厚"));
  EXPECT_EQ(row(study, "（基礎ぐい）", "鋼管ぐいの肉厚")->result, "要確認");
  EXPECT_EQ(row(study, "（基礎ぐい）", "基礎ぐいの先端の位置")->result, "未入力");
  EXPECT_EQ(row(study, "（基礎ぐい）", "杭の本数")->result, "要確認");
  EXPECT_FALSE(row(study, "（基礎ぐい）", "基礎の種類"));  // said in the plan's own row
  const draw::Table table = foundationGroundTable(study);
  EXPECT_NE(table.notes.back().find("基礎ぐいの行"), std::string::npos);
  // The section detail.
  const auto detail = foundationDetailView(m.document());
  ASSERT_TRUE(detail);
  bool named = false;
  for (const auto& b : detail->items) named = named || b.text.find("鋼管杭 Φ114.3×4.5") != std::string::npos;
  EXPECT_TRUE(named);
  bool headNote = false;
  for (const auto& n : detail->calculationNotes) headNote = headNote || n.find("杭頭の納まりは工法の仕様") != std::string::npos;
  EXPECT_TRUE(headNote);
  // With the head's embedment given: its dimension and the note of it.
  ok("set_foundation_piles", {{"foundation", root}, {"spec", {{"embed_mm", 50}, {"head_detail", "杭頭キャップ"}}}});
  const auto embedded = foundationDetailView(m.document());
  bool fifty = false, said = false;
  for (const auto& d : embedded->dimensions) fifty = fifty || d.text == "50";
  for (const auto& n : embedded->calculationNotes) said = said || n.find("杭頭の納まり：埋込み 50 mm、杭頭キャップ") != std::string::npos;
  EXPECT_TRUE(fifty);
  EXPECT_TRUE(said);
}

// The intake: a row for the 杭位置図 (only with piles), and for a 新3号 designed by a 建築士 it is among the documents not
// to attach (the exemption's row and the note); 第2号: the piles' matters go to the 表二 documents.
TEST_F(PileSheets, IntakeRowFollowsTheBuildingClass) {
  frame();
  const std::string root = foundation("mat");
  {
    const DrawingSet s = set();
    const auto review = intakeReview(m.document(), &s, "", false);
    EXPECT_TRUE(std::none_of(review.rows.begin(), review.rows.end(), [](const IntakeRow& r) { return r.kind == "杭位置図"; }));
    ok("set_project_outline", {{"items", {{"building_class", "3"}, {"architect_designed", "yes"}}}});
    EXPECT_FALSE(exemptDocument(attachmentExemption(m.document()), "杭位置図"));
  }
  ok("set_foundation_piles", {{"foundation", root}, {"spec", spec()}, {"at", places()}});
  const DrawingSet s = set();
  auto review = intakeReview(m.document(), &s, "", false);
  const IntakeRow* row = nullptr;
  for (const auto& r : review.rows)
    if (r.kind == "杭位置図") row = &r;
  ASSERT_TRUE(row);
  EXPECT_EQ(row->state, "図面あり");
  ASSERT_EQ(row->sheets.size(), 1u);
  EXPECT_NE(row->sheets[0].find("杭位置図"), std::string::npos);
  const auto exemption = attachmentExemption(m.document(), &s);
  const ExemptDocument* doc = exemptDocument(exemption, "杭位置図");
  ASSERT_TRUE(doc);
  EXPECT_EQ(doc->state, "添付不要");
  if (exemption.state == "適用") EXPECT_NE(row->note.find("【新3号・建築士の設計】添付不要"), std::string::npos) << row->note;
  ok("set_project_outline", {{"items", {{"building_class", "2"}}}});
  review = intakeReview(m.document(), &s, "", false);
  for (const auto& r : review.rows)
    if (r.kind == "杭位置図") {
      EXPECT_NE(r.note.find("施工方法等計画書"), std::string::npos) << r.note;
      EXPECT_EQ(r.note.find("【新3号"), std::string::npos);
    }
}

// Piles under a pads foundation (independent footings): the 種類 row says so; the 杭位置図 shows them.
TEST_F(PileSheets, PadsFoundationWithPiles) {
  frame();
  foundation("mat");
  // A post of its own out of the house, its pad with a pile.
  Modeler::MemberSpec p;
  p.start = {6 * M, M, 400};
  p.end = {6 * M, M, 1000};
  p.section.width = p.section.depth = 90;
  p.role = "floor_post";
  p.materialClass = "timber";
  const auto post = m.createMember(p);
  ASSERT_TRUE(post);
  json s = spec();
  s["count_spec"] = 1;
  foundation("pads", {{"spec", s}, {"at", json::array({{6 * M, M}})}}, json::array({*post}));
  const auto study = foundationGroundStudy(m.document());
  bool padsRow = false;
  for (const auto& r : study.rows) padsRow = padsRow || (r.item == "種類" && r.value.find("束石・独立基礎＋基礎ぐい") != std::string::npos);
  EXPECT_TRUE(padsRow);
  EXPECT_EQ(row(study, "（基礎ぐい）", "基礎ばり")->result, "要確認");
  const DrawingSet with = set();
  const int piles = find(with, "杭位置図");
  ASSERT_GE(piles, 0);
  EXPECT_TRUE(has(words(with.sheets[piles]), "P1"));
}
