// Lane report1 (docs/lanes/structurecalc.md): the 構造計算書 as one book: the chapters of 施行規則 第1条の3 表三（四）項, the calculations
// there are now (壁量・N 値・梁・基礎) in them with the same numbers as their own commands, 「未計算」 with what is missing in the
// others, another lane's JSON put in its chapter, and the pages: A4 upright, numbered through, nothing off the paper or on
// top of another word. The house is made here (ReportHouse.h); the wall quantity is checked by hand.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

#include "ReportHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/ReportLayout.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Report1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void house() {
    test::reportHouse(m, [&](const std::string& c, json a) { return ok(c, std::move(a)); });
  }
};
const ReportChapter& chapter(const StructuralReport& r, const std::string& id) {
  const auto it = std::find_if(r.chapters.begin(), r.chapters.end(), [&](const auto& c) { return c.id == id; });
  if (it == r.chapters.end()) throw std::runtime_error("no chapter " + id);
  return *it;
}
const draw::Table* tableIn(const ReportChapter& c, const std::string& title) {
  for (const auto& a : c.answers)
    for (const auto& t : a.tables)
      if (t.title == title) return &t;
  return nullptr;
}
std::string all(const draw::Sheet& s) {
  std::string out;
  for (const auto& i : s.items)
    if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
  return out;
}
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
const ReportSlot& slot(const std::string& id) {
  for (const auto& s : reportSlots())
    if (s.id == id) return s;
  throw std::runtime_error("no slot " + id);
}
// Everything within the A4 sheet's margins, and no word on another.
void looksRight(const draw::Sheet& s, const std::string& name) {
  EXPECT_EQ(s.paperWidth, 210.0) << name;
  EXPECT_EQ(s.paperHeight, 297.0) << name;
  EXPECT_EQ(s.scale, 1.0) << name;
  for (const auto& i : s.items) {
    if (i.kind != draw::Item::Kind::Text) {
      for (const auto& p : i.points) {
        EXPECT_GE(p.X(), 20.0) << name;
        EXPECT_LE(p.X(), 196.0) << name;
        EXPECT_GE(p.Y(), 8.0) << name;
        EXPECT_LE(p.Y(), 290.0) << name;
      }
      continue;
    }
    const double w = reportTextWidth(i.text, i.height), x = i.points[0].X() - w * i.hAlign / 2;
    if (std::abs(i.angle) > 1e-6) continue;  // a turned drawing: the points above
    EXPECT_GE(x, 20.0) << name << ": " << i.text;
    EXPECT_LE(x + w, 197.0) << name << ": " << i.text;
    EXPECT_GE(i.height, 1.4) << name << ": " << i.text;
  }
  // The book's own words (not a drawing's, whose scale is its own): a text on another.
  std::vector<std::array<double, 4>> boxes;
  std::vector<std::string> texts;
  for (const auto& i : s.items) {
    if (i.kind != draw::Item::Kind::Text || i.pen != draw::Pen::Text || i.vAlign != 1 || i.text.empty()) continue;
    const double w = reportTextWidth(i.text, i.height), x = i.points[0].X() - w * i.hAlign / 2, y = i.points[0].Y();
    if (std::abs(std::sin(i.angle)) > 0.99) {  // lane structfig1: written upwards or downwards
      const double c = i.points[0].X(), from = y + std::sin(i.angle) * w * (0.5 - i.hAlign / 2.0);  // its middle
      boxes.push_back({c - i.height * 0.45, from - w / 2 + 0.05, c + i.height * 0.45, from + w / 2 - 0.05});
    } else boxes.push_back({x + 0.05, y - i.height * 0.45, x + w - 0.05, y + i.height * 0.45});
    texts.push_back(i.text);
  }
  if (has(name, "鉛直構面") || has(name, "柱頭")) return;  // the plans' marks are among them: checked by eye and by checkSheet's rules
  int over = 0;
  for (std::size_t a = 0; a < boxes.size(); ++a)
    for (std::size_t b = a + 1; b < boxes.size(); ++b)
      if (boxes[a][0] < boxes[b][2] && boxes[b][0] < boxes[a][2] && boxes[a][1] < boxes[b][3] && boxes[b][1] < boxes[a][3] && over++ < 3)
        ADD_FAILURE() << name << ": 「" << texts[a] << "」 on 「" << texts[b] << "」";
}
}  // namespace

TEST(Report1Layout, LinesKeepWordsWholeAndMarksOffTheirHeads) {
  // 10 full-width characters of 3 mm in 30 mm; the closing mark goes with the character before it.
  const auto l = reportLines("あいうえおかきくけこ。さしすせそ", 30.0, 3.0);
  ASSERT_EQ(l.size(), 2u);
  EXPECT_EQ(l[0], "あいうえおかきくけ");
  EXPECT_EQ(l[1], "こ。さしすせそ");
  // A number is not cut: 「1,234.5」 is 7 x 0.6 x 3 = 12.6 mm.
  const auto n = reportLines("ああああああ1,234.5", 30.0, 3.0);
  ASSERT_EQ(n.size(), 2u);
  EXPECT_EQ(n[1], "1,234.5");
  // Wider than the line by itself: cut.
  EXPECT_EQ(reportLines("ABCDEFGHIJ", 9.0, 3.0).size(), 2u);
  EXPECT_EQ(reportLines("一\n二", 30.0, 3.0).size(), 2u);
  EXPECT_NEAR(reportTextWidth("柱12", 2.5), 2.5 + 2 * 1.5, 1e-9);
}

TEST(Report1Layout, ALongTableGoesOverPagesWithItsHeadings) {
  ReportPaper p;
  p.chapter("1　試し");
  draw::Table t;
  t.title = "長い表";
  t.headers = {"番号", "言葉"};
  for (int i = 0; i < 150; ++i) t.rows.push_back({std::to_string(i + 1), "行の言葉"});
  t.notes = {"表の注"};
  p.section("節");
  p.table(t);
  ASSERT_GE(p.page(), 3);
  std::set<std::string> seen;
  const auto sheets = reportSheets(p.pages(), "工事", "足");
  for (std::size_t k = 0; k < sheets.size(); ++k) {
    const std::string w = all(sheets[k]);
    EXPECT_TRUE(has(w, "番号\n")) << k;  // the headings again
    EXPECT_EQ(has(w, "（つづき）"), k > 0) << k;
    EXPECT_TRUE(has(w, "頁 " + std::to_string(k + 1) + "／" + std::to_string(sheets.size()))) << k;
    for (const auto& i : sheets[k].items)
      if (i.kind == draw::Item::Kind::Text && !i.text.empty() && i.text.find_first_not_of("0123456789") == std::string::npos) {
        EXPECT_TRUE(seen.insert(i.text).second) << i.text;
      }
    looksRight(sheets[k], "page " + std::to_string(k + 1));
  }
  EXPECT_EQ(seen.size(), 150u);
}

// An empty model: the book is there, every chapter with a calculation says 未計算 and what it needs, and nothing is within.
TEST_F(Report1, AnEmptyModelHasEveryChapterAndNoVerdict) {
  const auto r = structuralReport(m.document());
  ASSERT_EQ(r.chapters.size(), 15u);
  EXPECT_EQ(r.calculated + r.partial + r.notCalculated, 15);
  for (const auto& c : r.chapters) {
    EXPECT_FALSE(c.law.empty()) << c.id;
    if (c.state != kReportCalculated) { EXPECT_FALSE(c.missing.empty()) << c.id; }
  }
  for (const auto& x : r.ratios) EXPECT_NE(x.state, "以内");
  EXPECT_EQ(chapter(r, "beams").state, kReportNotCalculated);
  EXPECT_EQ(chapter(r, "roofing").state, kReportNotCalculated);
  const json j = ok("structural_report");
  EXPECT_EQ(j.at("chapters").size(), 15u);
  EXPECT_TRUE(has(j.at("notice").get<std::string>(), "参考値"));
}

// The calculations there are now fill their chapters with the same numbers as their own commands (docs/90 B-04).
TEST_F(Report1, TheCalculationsThereAreNowFillTheirChapters) {
  house();
  const auto r = structuralReport(m.document());
  // 壁量: by hand. Each storey and direction has two walls of 0.91 m of ratio 4 (筋かい 45x90 たすき掛けでない: 2.0): the numbers
  // are the command's; here 2 x 0.91 x ratio.
  const json wall = ok("check_wall_quantity");
  const auto* quantity = tableIn(chapter(r, "walls"), "必要壁量と存在壁量");
  ASSERT_TRUE(quantity);
  ASSERT_EQ(quantity->rows.size(), 4u);
  double ratio = 0;
  for (const auto& w : wall.at("walls")) ratio = w.at("ratio").get<double>();
  EXPECT_NEAR(ratio, 2.0, 1e-9);
  for (const auto& row : quantity->rows) {
    EXPECT_NEAR(std::stod(row[5]), 2 * 91.0 * 2.0, 1e-6);  // 364.00 cm
    EXPECT_NEAR(std::stod(row[3]), 12 * 50.0, 1e-6);       // the wind: 12 m2 x 50 cm/m2 = 600.00 cm
    EXPECT_EQ(row[7], "超える");                           // 364 < 600
    EXPECT_EQ(row[6], "1.65");                             // 600 / 364
  }
  EXPECT_EQ(chapter(r, "walls").state, slot("wall_lines").read ? chapter(r, "walls").state : kReportNotCalculated);  // a reference does not fill it
  // N 値: a row per column and direction, the numbers the command's.
  const json n = ok("column_n_values");
  const auto* values = tableIn(chapter(r, "joints"), "柱ごとの N 値と、要る仕口");
  ASSERT_TRUE(values);
  std::size_t rows = 0;
  for (const auto& c : n.at("columns")) rows += std::max<std::size_t>(1, c.at("directions").size());
  EXPECT_EQ(values->rows.size(), rows);
  EXPECT_GT(rows, 8u);
  // 梁: every beam is compared or listed with what it lacks.
  const json beams = ok("check_beams");
  const auto& answers = chapter(r, "beams").answers;
  if (!slot("beams").read) {
    int worked = 0;
    for (const auto& b : beams.at("beams")) worked += b.contains("worst_span");
    const auto* t = tableIn(chapter(r, "beams"), "横架材の曲げ・せん断・たわみ（長期 G＋P）");
    ASSERT_TRUE(t);
    EXPECT_EQ(static_cast<int>(t->rows.size()), worked);
    EXPECT_GT(worked, 0);
    // The house has no roof drawn: its roof beams carry nothing, which is not 「以内」.
    int unloaded = 0;
    for (const auto& row : t->rows)
      if (row[5] == "0.00") {
        ++unloaded;
        EXPECT_EQ(row.back(), "未評価");
      }
    EXPECT_GT(unloaded, 0);
    EXPECT_EQ(chapter(r, "beams").state, kReportPartial);  // the long term only
    EXPECT_EQ(answers.front().command, "check_beams");
    // The largest ratio of the summary is the largest of the command's.
    double most = 0;
    for (const auto& b : beams.at("beams"))
      if (b.contains("worst_span")) {
        const json& w = b.at("worst_span");
        most = std::max({most, w.at("bending").at("ratio").get<double>(), w.at("shear").at("ratio").get<double>()});
        if (w.at("deflection_ratio").is_number()) most = std::max(most, w.at("deflection_ratio").get<double>());
      }
    ASSERT_FALSE(r.ratios.empty());
    ASSERT_TRUE(r.ratios.front().ratio);
    EXPECT_NEAR(*r.ratios.front().ratio, most, 1e-9);
  }
  // 基礎: the plan and the comparison with 告示1347号.
  EXPECT_TRUE(tableIn(chapter(r, "ground"), "基礎の計画"));
  EXPECT_TRUE(tableIn(chapter(r, "ground"), "基礎・地盤と告示第1347号の照合"));
  // Nowhere a verdict of conformity.
  const std::string j = structuralReportJson(m.document());
  EXPECT_FALSE(has(j, "適合します"));
  EXPECT_FALSE(has(j, "\"合格\""));
}

// The book: A4 upright, numbered through, the contents' pages where the chapters are, the chapters without an answer saying so.
// Lane structmerge1: a house whose inputs are still to come: the reason is told once, not in every row, and without the commands' keys.
TEST_F(Report1, AReasonOnEveryRowIsToldOnceAndInThePapersWords) {
  house();
  const auto r = structuralReport(m.document());
  int noted = 0;
  const auto words = [&](const std::string& s, const std::string& where) {
    for (const char* key : {"（wind：", "brace_plate", "board_brace", "wind_width_mm", "gp_kn", "（tenon", "bearing.", "brace_length", "qe_kn", " ›", "。）", "。。"}) EXPECT_FALSE(has(s, key)) << where << ": " << s;
    EXPECT_NE(s.rfind("。", 0), 0u) << where << ": " << s;
    if (const auto p = s.find("未評価："), q = s.find("。未評価：", p == std::string::npos ? p : p + 1); q != std::string::npos && p != std::string::npos) {
      EXPECT_NE(s.substr(p + std::string("未評価：").size(), q - p - std::string("未評価：").size()), s.substr(q + std::string("。未評価：").size())) << where << ": " << s;
    }
  };
  for (const auto& c : r.chapters) {
    for (const auto& s : c.missing) {
      words(s, c.title);
      EXPECT_FALSE(s.empty()) << c.title;
    }
    for (const auto& a : c.answers)
      for (const auto& t : a.tables) {
        std::map<std::string, int> tails;
        for (const auto& row : t.rows)
          for (const auto& s : row) {
            words(s, t.title);
            const std::string mark = "未評価：";
            if (const auto p = s.find(mark); p != std::string::npos && s.find('\n', p) == std::string::npos && s.size() - p - mark.size() >= 90) ++tails[s.substr(p)];
          }
        for (const auto& [tail, n] : tails) EXPECT_LT(n, 3) << t.title << ": " << tail;
        for (const auto& n : t.notes) noted += n.rfind("注 1：", 0) == 0;
      }
  }
  EXPECT_GT(noted, 0);
}

TEST_F(Report1, TheBookIsOneSetOfUprightPages) {
  house();
  DrawingSetSpec spec;
  spec.purpose = kStructurePurpose;
  spec.title.date = "2026-01-01";
  spec.cache = newDrawingSetCache();
  int told = 0;
  spec.onSheet = [&](const std::string&, const std::string&, const draw::Sheet&) { ++told; };
  const auto made = drawingSet(m.document(), spec);
  ASSERT_TRUE(made) << made.error();
  const DrawingSet& set = *made;
  ASSERT_GT(set.sheets.size(), 15u);
  EXPECT_EQ(told, static_cast<int>(set.sheets.size()));
  EXPECT_EQ(set.purpose, kStructurePurpose);
  EXPECT_EQ(set.numbers.front(), "P-01");
  EXPECT_EQ(set.names.front(), "表紙");
  std::map<std::string, int> firstPage;  // the running head -> its first page
  for (std::size_t i = 0; i < set.sheets.size(); ++i) {
    looksRight(set.sheets[i], set.numbers[i] + " " + set.names[i]);
    EXPECT_TRUE(has(all(set.sheets[i]), "頁 " + std::to_string(i + 1) + "／" + std::to_string(set.sheets.size())));
    EXPECT_GT(std::count_if(set.sheets[i].items.begin(), set.sheets[i].items.end(), [](const auto& x) { return x.kind == draw::Item::Kind::Text; }), 5) << set.numbers[i];  // no empty page
    const std::string& name = set.names[i];  // 「7　鉛直構面（耐力壁）（2/3）」
    const auto slash = name.rfind('/');
    if (slash == std::string::npos) firstPage.emplace(name, static_cast<int>(i + 1));
    else if (const auto open = name.rfind("（", slash); name.compare(open, slash - open, "（1") == 0) firstPage.emplace(name.substr(0, open), static_cast<int>(i + 1));
  }
  const std::string cover = all(set.sheets.front());
  EXPECT_TRUE(has(cover, "計算書テストの家"));
  EXPECT_TRUE(has(cover, "参考値"));
  EXPECT_TRUE(has(cover, "未計算"));
  // The contents: each chapter's row has the page it begins on.
  const std::string contents = all(set.sheets[1]);
  for (const auto& [name, page] : firstPage) {
    if (name.find("　") == std::string::npos) continue;
    EXPECT_TRUE(has(contents, name)) << name;
    bool found = false;
    double y = -1;
    for (const auto& i : set.sheets[1].items)
      if (i.kind == draw::Item::Kind::Text && i.text == name) y = i.points[0].Y();
    for (const auto& i : set.sheets[1].items)
      if (i.kind == draw::Item::Kind::Text && std::abs(i.points[0].Y() - y) < 0.01 && i.text == std::to_string(page)) found = true;
    EXPECT_TRUE(found) << name << " p." << page;
  }
  std::string book;
  for (const auto& s : set.sheets) book += all(s);
  EXPECT_TRUE(has(book, "この章に足りない物"));
  EXPECT_FALSE(has(book, "載せられませんでした"));  // every figure is in
  EXPECT_TRUE(has(book, "構造図の番号"));
  EXPECT_TRUE(has(book, "A-"));  // the drawings' numbers
  EXPECT_FALSE(has(book, "提出用の一式に入っていない\n基礎"));
  // Its check asks nothing of drawings; the project's own sets are as before.
  for (const auto& f : checkDrawingSetContents(m.document(), set)) ADD_FAILURE() << f.kind << " " << f.text;
  EXPECT_FALSE(m.setDrawingChoices({{"drawing_set_purpose", kStructurePurpose}}));  // a book beside the drawings, not the project's set
  // Again of the same model: the same set, and a page by its name.
  const auto again = drawingSet(m.document(), spec);
  ASSERT_TRUE(again);
  EXPECT_EQ(again->numbers, set.numbers);
  const auto one = drawingSetSheet(m.document(), spec, "目次");
  ASSERT_TRUE(one) << one.error();
  EXPECT_EQ(one->number, "P-02");
}

// Another lane's answer comes into its chapter: its status, tables, ratios and what it lacks.
TEST_F(Report1, AnotherLanesAnswerComesIntoItsChapter) {
  const std::string seismic = json{{"status", "ok"},
                                   {"storeys", {{{"name", "1FL"}, {"w_kn", 60.0}, {"sum_kn", 100.0}, {"alpha", 1.0}, {"ai", 1.0}, {"ci", 0.2}, {"qi_kn", 20.0}, {"pi_kn", 8.0}},
                                                {{"name", "2FL"}, {"w_kn", 40.0}, {"sum_kn", 40.0}, {"alpha", 0.4}, {"ai", 1.5}, {"ci", 0.3}, {"qi_kn", 12.0}, {"pi_kn", 12.0}}}},
                                   {"missing", json::array()}}
                                  .dump();
  const std::string walls = json{{"status", "over"},
                                 {"storeys", {{{"name", "1階"},
                                               {"directions", {{{"direction", "X"}, {"status", "over"}, {"eccentricity", 0.1}, {"eccentricity_status", "within"},
                                                                {"lines", {{{"name", "い通"}, {"qa_kn", 10.0}, {"earthquake_ratio", 1.2}, {"wind_ratio", 0.8}, {"status", "over"}},
                                                                           {{"name", "は通"}, {"qa_kn", 20.0}, {"earthquake_ratio", 0.6}, {"wind_ratio", 0.4}, {"status", "within"}}}}}}}}}},
                                 {"missing", json::array()}}
                                .dump();
  const std::string own = json{{"status", "partial"},
                               {"missing", {"軒先の部材"}},
                               {"report", {{"text", "屋根の風"}, {"tables", {{{"title", "屋根ふき材"}, {"headers", {"所", "比"}}, {"rows", {{"軒先", 0.5}}}}}},
                                           {"ratios", {{{"part", "屋根ふき材"}, {"place", "軒先"}, {"what", "吹上げ"}, {"load", "暴風時"}, {"ratio", 0.5}}}}}}}
                              .dump();
  const auto r = structuralReport(m.document(), {{"seismic", seismic}, {"wall_lines", walls}, {"eaves", own}, {"wind", "not json"}});
  EXPECT_EQ(chapter(r, "seismic").state, kReportCalculated);
  const auto* q = tableIn(chapter(r, "seismic"), "地震層せん断力");
  ASSERT_TRUE(q);
  EXPECT_EQ(q->rows[0], (std::vector<std::string>{"1FL", "60.00", "100.00", "1.000", "1.000", "0.200", "20.00", "8.00"}));
  EXPECT_EQ(chapter(r, "walls").state, kReportCalculated);
  EXPECT_EQ(chapter(r, "roofing").state, kReportPartial);
  EXPECT_EQ(chapter(r, "roofing").missing.front(), "軒先の部材");
  EXPECT_EQ(chapter(r, "wind").state, kReportNotCalculated);
  EXPECT_TRUE(has(chapter(r, "wind").missing.front(), "読めませんでした"));
  // The summary: the largest first, over as over.
  ASSERT_GE(r.ratios.size(), 5u);
  EXPECT_NEAR(*r.ratios[0].ratio, 1.2, 1e-12);
  EXPECT_EQ(r.ratios[0].state, "超える");
  EXPECT_EQ(r.ratios[0].load, "地震時");
  EXPECT_NEAR(*r.ratios[1].ratio, 0.8, 1e-12);
  EXPECT_EQ(r.ratios[1].state, "以内");
}

// What is not evaluated never becomes 「以内」, and a chapter with one open place is not 計算済み.
TEST(Report1Slots, OpenPlacesStayOpen) {
  const std::string text = json{{"columns", {{{"storey", 1}, {"place", "い1"}, {"section", "105×105"}, {"status", "not_evaluated"}, {"missing", {"垂直積雪量"}},
                                             {"cases", {{{"label", "長期・常時"}, {"n_kn", 9.0}, {"compression", {{"ratio", 0.3}}}, {"status", "within"}},
                                                        {{"label", "短期・積雪時"}, {"status", "not_evaluated"}}}}}}},
                                {"bearings", json::array()},
                                {"missing", json::array()}}
                               .dump();
  const auto a = reportAnswerOf(slot("posts"), text);
  EXPECT_EQ(a.state, kReportPartial);
  ASSERT_EQ(a.ratios.size(), 2u);
  EXPECT_EQ(std::count_if(a.ratios.begin(), a.ratios.end(), [](const auto& r) { return r.state == "未評価"; }), 1);
  ASSERT_EQ(a.tables.size(), 1u);
  EXPECT_EQ(a.tables[0].rows[0].back(), "未評価");
  EXPECT_EQ(a.missing.front(), "垂直積雪量");
  EXPECT_EQ(reportStateWord(""), "未評価");
  EXPECT_EQ(reportStateWord("partial"), "未評価");
}

// Lanes eave1 and fbeam1: rows with cases, and beams with their openings.
// A short term case with a load missing is not within, however small the ratio of the loads there are.
TEST(Report1Slots, AMemberWithALoadMissingIsNotWithin) {
  const auto stress = [](double r) { return json{{"stress", r * 10}, {"allowable", 10.0}, {"ratio", r}}; };
  const auto beam = [&](const char* place, double bend, const char* sag) {
    return json{{"group", "beam"}, {"name", "床梁"}, {"storey", "2FL"}, {"place", place}, {"section", {{"width_mm", 120}, {"depth_mm", 240}}}, {"length_mm", 3640},
                {"status", "not_evaluated"}, {"missing", {"垂直積雪量", "風の力"}},
                {"deflection", sag ? json{{"ratio", 1.24}, {"status", sag}} : json(nullptr)},
                {"cases", {{{"label", "長期・常時"}, {"bending", stress(bend)}, {"shear", stress(bend)}, {"status", "within"}, {"missing", json::array()}},
                           {{"label", "短期・積雪時"}, {"bending", stress(bend / 2)}, {"shear", stress(1.2)}, {"status", "over"}, {"missing", {"垂直積雪量"}}},
                           {{"label", "短期・暴風時"}, {"bending", stress(bend / 2)}, {"shear", stress(bend / 2)}, {"status", "not_evaluated"}, {"missing", {"風の力"}}}}}};
  };
  json column = beam("い1", 0.1, nullptr);
  column["group"] = "column";
  const std::string text = json{{"members", {beam("い通", 0.4, "over"), beam("ろ通", 0.4, "over"), beam("は通", 0.0, nullptr), column}}}.dump();
  const auto a = reportAnswerOf(slot("beams"), text);
  const auto states = [&](const std::string& place, const std::string& state) {
    return std::count_if(a.ratios.begin(), a.ratios.end(), [&](const auto& r) { return r.place.find(place) != std::string::npos && r.state == state; });
  };
  EXPECT_EQ(states("い通", "以内"), 2);    // the long term's bending and shear
  EXPECT_EQ(states("い通", "超える"), 2);  // over with the loads there are, and the deflection
  EXPECT_EQ(states("い通", "未評価"), 2);  // the bending beside that over, and the storm
  EXPECT_EQ(states("は通", "以内"), 0);    // nothing on it: no pass
  ASSERT_EQ(a.tables.size(), 1u);
  const auto& rows = a.tables[0].rows;
  ASSERT_EQ(rows.size(), 7u);  // two alike are one block of three cases and the deflection; then the empty one's three
  EXPECT_EQ(rows[0][4], "2");
  EXPECT_EQ(rows[0].back(), "以内");
  EXPECT_EQ(rows[0][6], "4.00/10.00＝0.40");
  EXPECT_EQ(rows[2].back(), "未評価");
  EXPECT_EQ(rows[3][8], "1.24");
  EXPECT_EQ(rows[3].back(), "超える");
  EXPECT_EQ(rows[4].back(), "未評価");
  EXPECT_EQ(std::count(a.missing.begin(), a.missing.end(), "風の力"), 1);
}
TEST(Report1Slots, TheEavesAndTheFoundationBeamsAreRead) {
  const auto e = reportAnswerOf(slot("eaves"), json{{"wind", {{"text", "q=1"}, {"missing", json::array()}}},
                                                    {"members", {{{"name", "垂木"}, {"section", "45×90"}, {"place", "南"}, {"ratio", 0.7}, {"status", "within"}, {"missing", json::array()},
                                                                  {"cases", {{{"label", "軒先"}, {"ratio", 0.7}, {"status", "within"}, {"text", "7/10"}}}}}}},
                                                    {"roofing", {{{"name", "角"}, {"place", "屋根"}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"missing", {"屋根ふき材の強さ"}}, {"cases", json::array()}}}},
                                                    {"missing", {"屋根ふき材の強さ"}}}
                                                   .dump());
  EXPECT_EQ(e.state, kReportPartial);
  ASSERT_EQ(e.tables.size(), 2u);
  EXPECT_EQ(e.tables[0].rows[0][3], "以内");
  ASSERT_EQ(e.ratios.size(), 2u);
  EXPECT_EQ(e.ratios[1].state, "未評価");
  EXPECT_EQ(e.missing, std::vector<std::string>{"屋根ふき材の強さ"});
  const auto f = reportAnswerOf(slot("foundation_beams"),
                                json{{"status", "over"}, {"rows", {{{"part", "基礎梁"}, {"item", "1"}, {"value", "0.5"}, {"basis", "令82条"}, {"state", "規定内"}}}},
                                     {"beams", {{{"name", "い通"}, {"checks", {{{"name", "長期のせん断"}, {"ratio", 0.5}, {"status", "within"}}}},
                                                 {"openings", {{{"name", "人通口"}, {"checks", {{{"name", "短期の曲げ"}, {"ratio", 1.5}, {"status", "over"}}}}}}}}}},
                                     {"missing", json::array()}}
                                    .dump());
  EXPECT_EQ(f.state, kReportCalculated);
  ASSERT_EQ(f.ratios.size(), 2u);
  EXPECT_EQ(f.ratios[1].place, "い通 人通口");
  EXPECT_EQ(f.ratios[1].load, "短期");
  EXPECT_EQ(f.ratios[1].state, "超える");
}
