// Lane septic (docs/lanes/septic.md): a septic tank (法第31条第2項) given with the site's drainage: the choice of public
// sewer or septic tank, the tank's place, people, type, performance and where its water goes (規則第1条の3 第4項 表一（四）),
// its performance against 令第32条第1項, the review's rows, the system ending at the tank, and the sheets that show it.
#include <algorithm>
#include <cmath>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SepticTank.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {

struct Septic : testing::Test {
  doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, json args) {
    json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 0}, {"thickness", 200}});
    const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    ok("place_fixture", {{"product", "amage-tank"}, {"position", {600, 500, 0}}});
    ok("place_fixture", {{"product", "sierra-wall-2550"}, {"position", {5000, 5000, 0}}});
  }
  json tank() {
    return {{"at", {9500, 2000}}, {"width_mm", 1200}, {"length_mm", 2400}, {"name", "No.1"}, {"people", 5},
            {"people_method", "JIS A 3302 住宅（延べ面積 100 m² 以下）"}, {"model", "（例）型式認定番号 XX-000"},
            {"method", "嫌気ろ床接触ばっ気方式"}, {"bod_removal", 90}, {"bod_out", 20}, {"coliform", 3000},
            {"zone", "other"}, {"volumes", "嫌気ろ床槽 1.5 m³・接触ばっ気槽 0.8 m³・沈殿槽 0.3 m³"},
            {"discharge", "前面道路の側溝（道路管理者と協議）"}, {"structure", "メーカーの構造図（添付）"}};
  }
  void septic(json t) {
    ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-600, 300}}, {"name", "No.1"}}}},
                             {"routes", {{{"kind", "effluent"}, {"points", {{9500, 3200}, {9500, 8800}}}, {"pipe", "VUφ100"}}}},
                             {"disposal", "septic"}, {"septic_tanks", {t}}, {"source", "架空（試験）"}});
  }
  doc::MepReviewRow review(const std::string& item) {
    for (const auto& r : doc::mepReview(modeler.document()))
      if (r.item == item) return r;
    return {};
  }
};

}  // namespace

// The table of 令第32条第1項第一号, row by row (e-Gov 2026-12-20): the area and the number of people decide the row.
TEST(SepticRequirement, TheOrdersTableByAreaAndPeople) {
  const auto need = [](const std::string& zone, std::optional<double> n) { return doc::septicRequirement(zone, n); };
  EXPECT_FALSE(need("", 5.0).known);
  EXPECT_FALSE(need("other", std::nullopt).known);
  EXPECT_TRUE(need("lenient", std::nullopt).known);  // 特に支障がない区域: one row whatever the number
  EXPECT_EQ(need("lenient", std::nullopt).minRemoval, 55);
  EXPECT_EQ(need("lenient", std::nullopt).maxBod, 120);
  EXPECT_EQ(need("special", 50.0).minRemoval, 65);
  EXPECT_EQ(need("special", 50.0).maxBod, 90);
  EXPECT_EQ(need("special", 51.0).minRemoval, 70);
  EXPECT_EQ(need("special", 500.0).maxBod, 60);
  EXPECT_EQ(need("special", 501.0).minRemoval, 85);
  EXPECT_EQ(need("special", 501.0).maxBod, 30);
  EXPECT_EQ(need("other", 5.0).minRemoval, 65);
  EXPECT_EQ(need("other", 500.0).maxBod, 90);
  EXPECT_EQ(need("other", 501.0).minRemoval, 70);
  EXPECT_EQ(need("other", 2000.0).maxBod, 60);
  EXPECT_EQ(need("other", 2001.0).minRemoval, 85);
  EXPECT_EQ(need("other", 2001.0).maxBod, 30);
  EXPECT_EQ(doc::kSepticColiformMax, 800);
}

// Given with the site's drainage: refused in words when wrong, the tanks make the choice septic, read back, one undo step.
TEST_F(Septic, TheTankIsGivenWithTheSiteDrainage) {
  // Nothing chosen and no public sewer: the review asks for the choice.
  EXPECT_EQ(review("汚水の処理（公共下水道か浄化槽か）").state, "未入力");
  EXPECT_EQ(doc::sewageDisposalOf(modeler.document()), "");
  refused("set_site_drainage", {{"disposal", "septic_tank"}, {"source", "x"}});
  refused("set_site_drainage", {{"disposal", "public_sewer"}, {"septic_tanks", {tank()}}, {"source", "x"}});
  refused("set_site_drainage", {{"septic_tanks", {{{"at", {0, 0}}, {"zone", "rural"}}}}, {"source", "x"}});
  refused("set_site_drainage", {{"septic_tanks", {{{"at", {0, 0}}, {"bod_removal", 120}}}}, {"source", "x"}});
  refused("set_site_drainage", {{"septic_tanks", {{{"at", {0, 0}}, {"people", "five"}}}}, {"source", "x"}});
  refused("set_site_drainage", {{"septic_tanks", {{{"at", {0, 0}}, {"discharge", "側溝\n道路"}}}}, {"source", "x"}});
  refused("set_site_drainage", {{"septic_tanks", {{{"name", "no place"}}}}, {"source", "x"}});
  refused("set_site_drainage", {{"septic_tanks", {tank()}}});  // a source with anything given
  // The tank without the choice: the choice becomes septic.
  const json kept = ok("set_site_drainage", {{"septic_tanks", {tank()}}, {"source", "架空（試験）"}});
  EXPECT_EQ(kept["disposal"], "septic");
  ASSERT_EQ(kept["septic_tanks"].size(), 1u);
  EXPECT_EQ(kept["septic_tanks"][0]["people"], 5);
  EXPECT_EQ(kept["septic_tanks"][0]["zone"], "other");
  EXPECT_EQ(doc::sewageDisposalOf(modeler.document()), "septic");
  const json info = ok("plumbing_info");
  ASSERT_TRUE(info.contains("septic"));
  EXPECT_EQ(info["septic"]["disposal"], "septic");
  ASSERT_EQ(info["septic"]["tanks"].size(), 1u);
  EXPECT_EQ(info["septic"]["tanks"][0]["discharge"], "前面道路の側溝（道路管理者と協議）");
  EXPECT_EQ(info["septic"]["tanks"][0]["requirement"]["min_bod_removal"], 65);
  EXPECT_EQ(info["septic"]["tanks"][0]["requirement"]["max_bod"], 90);
  EXPECT_TRUE(doc::hasMepInput(modeler.document()));
  // One undo step: back to nothing chosen.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(doc::sewageDisposalOf(modeler.document()), "");
  // A public sewer given (its main) and nothing chosen: taken as the public sewer, no row for the choice.
  ok("set_site_drainage", {{"sewers", {{{"points", {{-3000, -2500}, {12000, -2500}}}, {"label", "公共下水道（汚水）"}}}},
                           {"source", "下水道台帳"}});
  EXPECT_EQ(doc::sewageDisposalOf(modeler.document()), "public_sewer");
  EXPECT_EQ(review("汚水の処理（公共下水道か浄化槽か）").item, "");
  EXPECT_EQ(review("浄化槽の汚物処理性能").item, "");
}

// The review's rows for 表一（四）: each thing named, its state from what is given; the performance against 令第32条.
TEST_F(Septic, TheReviewSaysWhatIsGivenAndComparesThePerformance) {
  septic(tank());
  EXPECT_EQ(review("浄化槽の位置及び当該浄化槽からの放流水の放流先又は放流方法").state, "入力済み");
  EXPECT_EQ(review("浄化槽の処理方式").state, "入力済み");
  EXPECT_EQ(review("浄化槽の各槽の有効容量").state, "入力済み");
  EXPECT_EQ(review("浄化槽の構造").state, "入力済み");
  // 3,000 CFU/mL is over 令第32条第1項第二号's 800.
  doc::MepReviewRow p = review("浄化槽の汚物処理性能");
  EXPECT_EQ(p.state, "令の値外");
  EXPECT_NE(p.details.find("大腸菌数 800 CFU/mL 以下（超える）"), std::string::npos) << p.details;
  json t = tank();
  t["coliform"] = 500;
  septic(t);
  p = review("浄化槽の汚物処理性能");
  EXPECT_EQ(p.state, "令の値内") << p.details;
  EXPECT_NE(p.details.find("その他の区域・500 人以下"), std::string::npos) << p.details;
  // The BOD over the row's figure.
  t["bod_out"] = 95;
  septic(t);
  EXPECT_EQ(review("浄化槽の汚物処理性能").state, "令の値外");
  // The coliform not given: 入力不足 (never 値内 with a figure missing).
  t["bod_out"] = 20;
  t.erase("coliform");
  septic(t);
  EXPECT_EQ(review("浄化槽の汚物処理性能").state, "入力不足");
  // No area: the row is not known (未評価), never taken as a pass.
  t["coliform"] = 500;
  t.erase("zone");
  septic(t);
  EXPECT_EQ(review("浄化槽の汚物処理性能").state, "未評価");
  // Nothing of the figures: 未入力.
  json bare = {{"at", {9500, 2000}}, {"discharge", "側溝"}};
  septic(bare);
  EXPECT_EQ(review("浄化槽の汚物処理性能").state, "未入力");
  EXPECT_EQ(review("浄化槽の処理対象人員及びその算出方法").state, "未入力");
  EXPECT_EQ(review("浄化槽の構造").state, "未入力");
  // No place for its water: 入力不足, and the system's end says so.
  bare.erase("discharge");
  septic(bare);
  EXPECT_EQ(review("浄化槽の位置及び当該浄化槽からの放流水の放流先又は放流方法").state, "入力不足");
  EXPECT_EQ(review("配管設備の末端の連結先").state, "入力不足");
  // The words never say it passes.
  for (const auto& r : doc::mepReview(modeler.document())) EXPECT_EQ(r.state.find("合格"), std::string::npos) << r.item;
}

// The number of people: the person's, beside the JIS A 3302-2000 house reference from the 延べ面積.
TEST_F(Septic, ThePeopleAreThePersonsBesideTheReference) {
  const doc::SepticPeopleReference ref = doc::septicPeopleReference(modeler.document());
  if (ref.area > 0) {
    ASSERT_TRUE(ref.people);
    const double expected = ref.area <= 130 ? 5.0 : 7.0;
    EXPECT_NEAR(*ref.people, expected, 1e-9);
    EXPECT_NE(ref.words.find("JIS A 3302-2000"), std::string::npos);
  } else {
    EXPECT_FALSE(ref.people);
  }
  json t = tank();
  t["people"] = 3.5;  // lower than the reference (5 at the least): 要確認, explained by its method
  septic(t);
  const doc::MepReviewRow r = review("浄化槽の処理対象人員及びその算出方法");
  if (ref.people) {
    EXPECT_EQ(r.state, "要確認") << r.details;
  } else {
    EXPECT_EQ(r.state, "入力済み") << r.details;
  }
  t.erase("people_method");
  septic(t);
  EXPECT_EQ(review("浄化槽の処理対象人員及びその算出方法").state, "入力不足");
}

// The system ends at the tank; the drawing set has the 浄化槽の仕様書; the site plan and the lowest services plan show it.
TEST_F(Septic, TheSheetsShowTheTank) {
  septic(tank());
  const doc::PlumbingSystem system = doc::plumbingSystem(modeler.document());
  ASSERT_FALSE(system.drain.empty());
  EXPECT_EQ(system.drain.front().kind, "septic");
  EXPECT_NE(system.end.find("浄化槽 No.1"), std::string::npos) << system.end;
  EXPECT_NE(system.end.find("前面道路の側溝"), std::string::npos) << system.end;
  EXPECT_EQ(review("配管設備の末端の連結先").state, "入力済み");
  EXPECT_EQ(review("排水ます及び公共下水道の位置").state, "入力済み");  // no public sewer asked for with a tank
  // The table.
  const draw::Table table = doc::septicSpecTable(modeler.document());
  EXPECT_EQ(table.title, "浄化槽の仕様書");
  EXPECT_TRUE(doc::isMepSheet("浄化槽の仕様書"));
  const auto cell = [&](const std::string& name) -> std::vector<std::string> {
    for (const auto& r : table.rows)
      if (r[0] == name) return r;
    return {"", "", ""};
  };
  EXPECT_EQ(cell("浄化槽の汚物処理性能")[1], "その他の区域・500 人以下（令第32条第1項の表）");
  EXPECT_EQ(cell("浄化槽の汚物処理性能")[2], "令の値外");  // 3,000 CFU/mL
  EXPECT_EQ(cell("　BOD の除去率")[1], "90 %（65 % 以上）");
  EXPECT_EQ(cell("　BOD の除去率")[2], "令の値内");
  EXPECT_EQ(cell("　放流水の大腸菌数（同項第二号）")[2], "令の値外");
  EXPECT_EQ(cell("浄化槽の処理対象人員及びその算出方法")[1], "5 人。算出方法：JIS A 3302 住宅（延べ面積 100 m² 以下）");
  // The site plan: the tank, its words; the effluent pipe.
  const auto site = draw::makeView(modeler.document(), draw::sitePlanView());
  ASSERT_TRUE(site);
  EXPECT_TRUE(std::any_of(site->bracingMarks.begin(), site->bracingMarks.end(), [](const draw::View::BracingMark& m) {
    return m.text.find("浄化槽 No.1（処理対象人員 5 人）→放流先：前面道路の側溝") != std::string::npos;
  }));
  // Lane siteplan1: a pipe's words stand along the pipe where there is room, led from it else.
  EXPECT_TRUE(std::any_of(site->bracingMarks.begin(), site->bracingMarks.end(),
                          [](const draw::View::BracingMark& m) { return m.text.find("放流管 VUφ100") != std::string::npos; }) ||
              std::any_of(site->items.begin(), site->items.end(), [](const draw::Item& i) { return i.text.find("放流管 VUφ100") != std::string::npos; }));
  EXPECT_TRUE(site->symbols.count("mep_mark:septic_tank"));  // lane marks1: its own row in the legend, its name in its box
  // The lowest storey's services plan says the sewage goes to the tank.
  draw::ViewSpec plan = draw::planView(1100);
  plan.depth = 1500;
  plan.mep = true;
  const auto services = draw::makeView(modeler.document(), plan);
  ASSERT_TRUE(services);
  EXPECT_TRUE(std::any_of(services->calculationNotes.begin(), services->calculationNotes.end(),
                          [](const std::string& n) { return n.find("汚水は浄化槽へ") != std::string::npos; }));
  EXPECT_TRUE(std::any_of(services->bracingMarks.begin(), services->bracingMarks.end(),
                          [](const draw::View::BracingMark& m) { return m.text.find("浄化槽 No.1→") != std::string::npos; }));
  // The drawing set.
  const auto set = doc::drawingSet(modeler.document(), doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  std::string names;
  for (const auto& n : set->names) names += n + " / ";
  EXPECT_NE(std::find(set->names.begin(), set->names.end(), "浄化槽の仕様書"), set->names.end()) << names;  // one page
  // The tank's words on the papers: not on other words, no line through them, not too small (lane drawcheck's check).
  for (std::size_t i = 0; i < set->sheets.size(); ++i)
    for (const draw::SheetFinding& f : draw::checkSheet(set->sheets[i], 200))
      if (f.text.find("浄化槽") != std::string::npos || f.other.find("浄化槽") != std::string::npos ||
          f.text.find("放流") != std::string::npos || f.other.find("放流") != std::string::npos)
        ADD_FAILURE() << set->names[i] << ": " << f.kind << "「" << f.text << "」(" << f.other << ")";
  // With the public sewer chosen, no 浄化槽の仕様書.
  ok("set_site_drainage", {{"disposal", "public_sewer"}, {"sewers", {{{"points", {{-3000, -2500}, {12000, -2500}}}}}},
                           {"source", "下水道台帳"}});
  const auto set2 = doc::drawingSet(modeler.document(), doc::DrawingSetSpec{});
  ASSERT_TRUE(set2) << set2.error();
  EXPECT_TRUE(std::none_of(set2->names.begin(), set2->names.end(),
                           [](const std::string& n) { return n.rfind("浄化槽の仕様書", 0) == 0; }));
}
