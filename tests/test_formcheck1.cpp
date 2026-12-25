// Lane formcheck1 (docs/lanes/formcheck1.md): the 確認申請書 (施行規則 別記第二号様式) and the 建築計画概要書 (別記第三号様式) read item by item
// against the forms' own text. Each test is one of the items that had no place to be given, or was written otherwise than the
// form's 注意 says; the last ones hold the forms, the 計画概要, the 面積の表 and the drawing set to one source of figures.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <gp_Pnt.hxx>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

// A two-storey house of 6 x 7 m (the walls' centre lines) on a site of 10 x 12 m, a road of 5.2 m in front.
struct FormCheck1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  void outline(const json& items) { ok("set_project_outline", {{"items", items}}); }  // the AI's way in: the same as the window's
  doc::SiteRoad road(double width, double frontage) {
    doc::SiteRoad r;
    r.kind = "検討用道路";
    r.widthMm = width;
    r.frontageMm = frontage;
    r.source = "架空の道路台帳";
    return r;
  }
  void house() {
    const auto site = m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0), gp_Pnt(0, 12000, 0), gp_Pnt(0, 0, 0)});
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
    ASSERT_TRUE(m.setSiteRoad({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0)}, road(5200, 9400)));
    ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    for (const double base : {0.0, 3000.0})
      ok("create_wall", {{"points", {{2000, 2000}, {8000, 2000}, {8000, 9000}, {2000, 9000}, {2000, 2000}}}, {"base", base}, {"height", 2800}, {"thickness", 160}});
    outline({{"main_use", "一戸建ての住宅"}, {"use_code", "08010"}, {"work_kind", "new"}, {"city_planning", "urbanization"}, {"fire_zone", "none"},
             {"structure", "木造"}, {"designated_coverage", "60"}, {"designated_far", "200"}, {"form_building_above", "2"},
             {"form_building_below", "0"}, {"form_building_height", "7.500"}, {"form_building_eaves", "6.000"}});
  }
  std::vector<doc::PermitFormFace> faces() { return doc::permitApplicationFaces(m.document()); }
  doc::PermitFormFace face(const std::string& title) {
    for (auto& f : faces())
      if (has(f.title, title)) return f;
    ADD_FAILURE() << "no face " << title;
    return {};
  }
  // The nth row whose label has `label`: its words (「(no item)」 without one).
  static std::string item(const doc::PermitFormFace& f, const std::string& label, int nth = 0) {
    for (const auto& r : f.table.rows)
      if (has(r[0], label) && nth-- == 0) return r[1];
    return "(no item)";
  }
  std::string item(const std::string& title, const std::string& label, int nth = 0) { return item(face(title), label, nth); }
  static bool listed(const std::vector<std::string>& list, const std::string& what) {
    return std::any_of(list.begin(), list.end(), [&](const std::string& s) { return has(s, what); });
  }
  bool missing(const std::string& title, const std::string& what) { return listed(face(title).missing, what); }
  std::string value(const std::string& key) {
    const auto t = doc::permitFormTransfer(m.document(), true);
    const auto it = t.values.find(key);
    return it == t.values.end() ? std::string() : it->second;
  }
  draw::Table areas() {
    for (int which = 0; which < 40; ++which)
      if (auto t = doc::scheduleTable(m.document(), which); t.title == "面積の表") return t;
    return {};
  }
  static std::string cell(const draw::Table& t, const std::string& row, bool last = false) {
    for (const auto& r : t.rows)
      if (r.size() > 1 && r.front() == row) return last ? r.back() : r[1];
    return "(no row)";
  }
};
const std::string kSecond = "確認申請書（第二面）", kThird = "確認申請書（第三面）", kFourth = "確認申請書（第四面）", kFifth = "確認申請書（第五面",
                  kSixth = "確認申請書（第六面）", kSummary1 = "建築計画概要書（第一面）", kSummary2 = "建築計画概要書（第二面）";
}  // namespace

// 第二面 3・4・5: the 「その他の」 blocks and the 意見を聴いた者 had no place: given by the outline's keys, they are on both forms and among
// the Word forms' values; one item given asks for the others; nobody: the block is empty, nothing is 未入力.
TEST_F(FormCheck1, TheOtherArchitectsAndThoseConsultedAreWritten) {
  house();
  EXPECT_EQ(item(kSecond, "（その他の設計者）"), "");
  EXPECT_FALSE(missing(kSecond, "その他の"));
  EXPECT_FALSE(missing(kSecond, "意見を聴いた者"));
  outline({{"form_designer2_name", "試験 設計次郎"}, {"form_designer2_grade", "second"}, {"form_designer2_authority", "神奈川県知事"},
           {"form_designer2_number", "2222"}, {"form_designer2_office", "なし"}, {"form_designer3_name", "試験 設計三郎"},
           {"form_supervisor2_name", "試験 監理次郎"}, {"form_consulted_name", "試験 設備士"}, {"form_consulted_office", "試験設備事務所"}});
  for (const std::string& paper : {kSecond, kSummary1}) {
    const auto f = face(paper);
    std::string all;
    for (const auto& r : f.table.rows) all += r[0] + "=" + r[1] + "\n";
    EXPECT_TRUE(has(all, "（二級）建築士　（神奈川県知事）登録第2222号")) << all;
    for (const char* who : {"試験 設計次郎", "試験 設計三郎", "試験 監理次郎", "試験 設備士", "試験設備事務所", "（その他の設計者） 2"})
      EXPECT_TRUE(has(all, who)) << paper << " " << who;
    EXPECT_TRUE(has(all, "なし（建築士事務所に属していない）"));
    EXPECT_TRUE(listed(f.missing, "（その他の設計者） 2 【イ．資格】"));
    EXPECT_FALSE(listed(f.missing, "【ヘ．登録番号】")) << "only of one registered";
  }
  EXPECT_EQ(value("designer2_name"), "試験 設計次郎");
  EXPECT_EQ(value("designer2_grade"), "二級");
  EXPECT_EQ(value("consulted_office"), "試験設備事務所");
}

// 第二面 5・6 (様式の注意 3⑦): 「未定」 is an answer: the rest is told later and is not 未入力.
TEST_F(FormCheck1, AnUndecidedSupervisorOrContractorIsWrittenAsUndecided) {
  house();
  EXPECT_TRUE(missing(kSecond, "（代表となる工事監理者） 【ロ．氏名】"));
  outline({{"supervisor", "未定"}, {"form_contractor_name", "未定"}});
  const auto f = face(kSecond);
  EXPECT_FALSE(listed(f.missing, "工事監理者")) << json(f.missing).dump();
  EXPECT_FALSE(listed(f.missing, "工事施工者"));
  EXPECT_EQ(value("supervisor_name"), "未定");
  EXPECT_EQ(value("contractor_name"), "未定");
}

// 第二面 6 ロ: 「建設業の許可（　）第　号」.
TEST_F(FormCheck1, TheContractorsLicenseIsAskedForAndWritten) {
  house();
  outline({{"form_contractor_name", "試験工務店"}, {"form_contractor_office", "本店"}});
  EXPECT_TRUE(missing(kSecond, "【ロ．営業所名】"));
  // Lane houses5: and which part of it: the 営業所's name is given, the 許可 is not.
  EXPECT_TRUE(missing(kSecond, "【ロ．営業所名】（建設業の許可の大臣・知事名・許可番号）")) << json(face(kSecond).missing).dump();
  outline({{"form_contractor_license_authority", "神奈川県知事"}, {"form_contractor_license_number", "123456"}});
  EXPECT_EQ(item(kSecond, "【ロ．営業所名】"), "建設業の許可（神奈川県知事）第123456号　本店");
  EXPECT_FALSE(missing(kSecond, "【ロ．営業所名】"));
  outline({{"form_contractor_license_authority", "なし"}, {"form_contractor_license_number", ""}});
  EXPECT_EQ(item(kSecond, "【ロ．営業所名】"), "建設業の許可　なし　本店");
}

// 第二面 7・8 (様式の注意 3⑨・⑩): beside the box, where it was asked for; of 「提出不要」 the reason: a 案 for the 仕様基準 only.
TEST_F(FormCheck1, TheBracketsOfTheStructuralReviewAndTheEnergyPlan) {
  house();
  outline({{"structural_review", "submitted"}, {"energy_plan", "not_required"}});
  EXPECT_TRUE(missing(kSecond, "申請先の名称"));
  EXPECT_TRUE(missing(kSecond, "提出不要の理由"));
  outline({{"form_structural_review_to", "架空判定センター（横浜市）"}, {"form_energy_plan_detail", "架空の理由"}});
  EXPECT_EQ(item(kSecond, "（申請先の名称・所在地）"), "架空判定センター（横浜市）");
  EXPECT_EQ(item(kSecond, "（提出不要の理由）"), "架空の理由");
  EXPECT_EQ(value("struct_submitted_to"), "架空判定センター（横浜市）");
  EXPECT_EQ(value("energy_not_required_detail"), "架空の理由");
  outline({{"structural_review", "not_required"}, {"form_energy_plan_detail", ""}});
  EXPECT_EQ(item(kSecond, "（申請先の名称・所在地）"), "(no item)");
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の確認"}});
  EXPECT_EQ(item(kSecond, "（提出不要の理由）"), "建築物省エネ法施行規則第2条第1項第1号イ（仕様基準）（案）");
  EXPECT_EQ(value("energy_not_required_detail"), "") << "a 案 is not put in the Word form";
}

// 第二面 8 (様式の注意 3⑩): of a building of 法第6条の4第1項第3号 the reason need not be written; another one's is asked for. 11 ハ・ニ of the
// 第四面 are 案 「有」「第3号」 for it (令第10条第3号: a 一戸建ての住宅 outside the 防火地域・準防火地域).
TEST_F(FormCheck1, AOneStoreyHouseOfClassThree) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", {{2000, 2000}, {8000, 2000}, {8000, 9000}, {2000, 9000}, {2000, 2000}}}, {"base", 0}, {"height", 2800}, {"thickness", 160}});
  outline({{"main_use", "一戸建ての住宅"}, {"use_code", "08010"}, {"work_kind", "new"}, {"city_planning", "urbanization"}, {"fire_zone", "none"},
           {"structure", "木造"}, {"form_building_above", "1"}, {"form_building_below", "0"}, {"energy_plan", "not_required"},
           {"building_class", "2"}, {"architect_designed", "yes"}});
  EXPECT_TRUE(missing(kSecond, "提出不要の理由"));
  outline({{"building_class", "3"}});
  EXPECT_FALSE(missing(kSecond, "提出不要の理由"));
  EXPECT_TRUE(has(item(kFourth, "【ハ．建築基準法第6条の4"), "■有（案）")) << item(kFourth, "【ハ．建築基準法第6条の4");
  EXPECT_EQ(item(kFourth, "第10条各号"), "3（案）");
}

// 第三面 6 (様式の注意 4⑤): the widest of the roads the site touches by 2 m or more, on the forms and the 計画概要 alike.
TEST_F(FormCheck1, TheWidestRoadIsTheOneWritten) {
  house();
  EXPECT_EQ(item(kThird, "【イ．幅員】"), "5.200 m");
  ASSERT_TRUE(m.setSiteRoad({gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0)}, road(8000, 11000), true));
  EXPECT_EQ(item(kThird, "【イ．幅員】"), "8.000 m");
  EXPECT_EQ(item(kSummary2, "【ロ．敷地と接している部分の長さ】"), "11.000 m");
  EXPECT_TRUE(has(cell(doc::scheduleTable(m.document(), 10), "道路"), "幅員 8.00 m"));
  ASSERT_TRUE(m.setSiteRoad({gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0)}, road(8000, 1500), true));
  EXPECT_EQ(item(kThird, "【イ．幅員】"), "5.200 m") << "touching by less than 2 m: not the road of the item";
}

// 第三面 7 ヘ・ト・チ: the person's figures where the articles apply; else empty and not 未入力.
TEST_F(FormCheck1, TheRelaxedLimitsAreThePersons) {
  house();
  EXPECT_EQ(item(kThird, "【ト．敷地に建築可能な建築面積"), "");
  EXPECT_FALSE(missing(kThird, "敷地に建築可能な"));
  outline({{"form_coverage_special", "70"}, {"form_far_special", "180"}, {"form_site_remarks", "角地の指定あり"}});
  EXPECT_EQ(item(kThird, "【ト．敷地に建築可能な建築面積"), "70 %");
  EXPECT_EQ(item(kThird, "【ヘ．敷地に建築可能な延べ面積"), "180 %");
  EXPECT_EQ(item(kSummary2, "【チ．備考】"), "角地の指定あり");
  EXPECT_FALSE(m.setProjectOutline({{"form_coverage_special", "角地"}})) << "a figure";
}

// 第三面 8 (様式の注意 4⑫): the 用途の区分's code is part of the item.
TEST_F(FormCheck1, TheUseWithoutItsCodeIsTold) {
  house();
  EXPECT_FALSE(missing(kThird, "主要用途"));
  outline({{"use_code", ""}});
  EXPECT_TRUE(missing(kThird, "主要用途"));
  EXPECT_TRUE(has(item(kThird, "【8．主要用途】"), "未入力の所あり"));
}

// 第三面 10〜13 (法第52条第1項・第53条第1項): the other buildings on the site are in the 合計 and the rates — the same figures on the
// 申請書, the 概要書, the 計画概要 and the 面積の表; their areas not given: no rate anywhere.
TEST_F(FormCheck1, TheOtherBuildingsAreInTheTotalsAndTheRates) {
  house();
  EXPECT_EQ(item(kThird, "【イ．建築物全体】"), "（申請部分）42.00 ㎡　（合計）42.00 ㎡");
  EXPECT_EQ(item(kThird, "【ハ．建蔽率】"), "35.00 %");
  outline({{"form_building_other", "1"}});
  EXPECT_TRUE(missing(kThird, "【10．建築面積】 【イ．建築物全体】"));
  EXPECT_TRUE(missing(kThird, "【ハ．建蔽率】"));
  EXPECT_TRUE(missing(kThird, "（他の建築物）最高の高さ"));
  EXPECT_FALSE(has(cell(areas(), "建蔽率", true), "35.00")) << cell(areas(), "建蔽率", true);
  EXPECT_EQ(value("building_area_all"), "") << "the Word form's 合計 is not the house's alone";
  outline({{"form_building_other_area", "12"}, {"form_building_other_floor", "12"}, {"form_building_other_height", "2.8"},
           {"form_building_other_above", "1"}, {"form_building_other_below", "0"}});
  for (const std::string& paper : {kThird, kSummary2}) {
    EXPECT_EQ(item(paper, "【イ．建築物全体】"), "（申請部分）42.00 ㎡　（申請以外の部分）12.00 ㎡　（合計）54.00 ㎡");
    EXPECT_EQ(item(paper, "【イ．建築物全体】", 1), "（申請部分）84.00 ㎡　（申請以外の部分）12.00 ㎡　（合計）96.00 ㎡");
    EXPECT_EQ(item(paper, "【ハ．建蔽率】"), "45.00 %");
    EXPECT_EQ(item(paper, "【ヨ．延べ面積】"), "96.00 ㎡");
    EXPECT_EQ(item(paper, "【タ．容積率】"), "80.00 %");
    EXPECT_EQ(item(paper, "（他の建築物）最高の高さ"), "2.8 m");
    EXPECT_EQ(item(paper, "（他の建築物）地上"), "1");
  }
  EXPECT_TRUE(has(cell(areas(), "建蔽率", true), "45.00")) << cell(areas(), "建蔽率", true);
  EXPECT_TRUE(has(cell(areas(), "容積率", true), "80.00")) << cell(areas(), "容積率", true);
  std::string all;
  for (const auto& r : doc::scheduleTable(m.document(), 10).rows)
    for (const auto& c : r) all += c + "|";
  EXPECT_TRUE(has(all, "45.00 %") && has(all, "80.00 %")) << all;
  EXPECT_EQ(value("other_building_area"), "12.00 ㎡");
  EXPECT_EQ(value("floor_area_all"), "96.00 ㎡");
}

// 第三面 11 ロ〜カ (様式の注意 4⑮): the 住宅の部分 of a house is its 延べ面積; a garage marked on a room is in ヘ, and ヨ is what is left.
TEST_F(FormCheck1, ThePartsOfTheFloorAreaAreWritten) {
  house();
  EXPECT_EQ(item(kThird, "【ワ．住宅の部分】"), "（申請部分）84.00 ㎡　（合計）84.00 ㎡");
  EXPECT_EQ(item(kThird, "【カ．老人ホーム等の部分】"), "");
  EXPECT_EQ(item(kThird, "【ヘ．自動車車庫等の部分】"), "");
  ok("create_wall", {{"points", {{4000, 2000}, {4000, 9000}}}, {"base", 0}, {"height", 2800}, {"thickness", 160}});
  const std::string id = ok("create_room", {{"at", {3000, 5000}}, {"name", "車庫"}})["id"];
  ok("create_room", {{"at", {6000, 5000}}, {"name", "居間"}});
  ok("set_room_finish", {{"id", id}, {"ratio_part", "garage"}});
  const auto t = doc::areaTable(m.document());
  ASSERT_EQ(t.ratioParts.size(), 1u);
  const std::string marked = doc::permitArea(m.document(), t.ratioParts[0].area, false) + " ㎡";
  EXPECT_EQ(item(kThird, "【ヘ．自動車車庫等の部分】"), "（申請部分）" + marked + "　（合計）" + marked);
  EXPECT_EQ(item(kThird, "【ヨ．延べ面積】"), doc::permitArea(m.document(), t.ratioTotal, false) + " ㎡");
  EXPECT_EQ(value("part_garage"), marked);
  outline({{"city_planning", "outside"}});
  EXPECT_EQ(item(kThird, "【ワ．住宅の部分】"), "") << "the parts are asked for inside the 都市計画区域・準都市計画区域";
}

// 第三面 13 ハ・第四面 4: 「（　）造　一部（　）造」.
TEST_F(FormCheck1, AMixedStructureFillsBothBlanks) {
  house();
  EXPECT_EQ(item(kThird, "【ハ．構造】"), "木造");
  for (const char* words : {"木造一部鉄筋コンクリート造", "木造、一部鉄筋コンクリート造", "木造（一部鉄筋コンクリート造）"}) {
    outline({{"structure", words}});
    EXPECT_EQ(item(kThird, "【ハ．構造】"), "木造　一部 鉄筋コンクリート造") << words;
    EXPECT_EQ(item(kFourth, "【4．構造】"), "木造　一部 鉄筋コンクリート造") << words;
    EXPECT_EQ(value("structure_part"), "鉄筋コンクリート") << words;
  }
  outline({{"structure", "木質系の混構造"}});
  EXPECT_EQ(item(kThird, "【ハ．構造】"), "木質系の混構造") << "words of another kind: as given, not 未入力";
}

// 第三面 13 ニ・ホ (法第56条第7項): given, or 案 「無」 once the height limits are looked at (this app compares the slants only).
TEST_F(FormCheck1, TheExceptionToTheHeightLimits) {
  house();
  EXPECT_TRUE(missing(kThird, "第56条第7項"));
  ASSERT_TRUE(m.setSiteHeightConditions("mid_high_1", "", "架空の都市計画図"));
  EXPECT_TRUE(has(item(kThird, "第56条第7項"), "■無（案）")) << item(kThird, "第56条第7項");
  EXPECT_EQ(value("check_slant_special_no"), "");
  outline({{"form_slant_exception", "yes"}});
  EXPECT_TRUE(missing(kThird, "特例の区分"));
  outline({{"form_slant_exception_kind", "road_north"}});
  EXPECT_EQ(item(kThird, "【ホ．適用があるときは、特例の区分】"), "■道路高さ制限不適用　□隣地高さ制限不適用　■北側高さ制限不適用");
}

// 第三面 17: 「（第 回）年月日（特定工程）」.
TEST_F(FormCheck1, TheSpecificProcessHasItsNumberDateAndName) {
  house();
  EXPECT_EQ(item(kThird, "【17．"), "");
  outline({{"specific_process", "屋根工事"}});
  EXPECT_TRUE(missing(kThird, "【17．"));
  outline({{"form_specific_process_date", "2027-07-15"}, {"form_specific_process_2", "内装工事"}, {"form_specific_process_2_date", "2027-09-01"}});
  EXPECT_EQ(item(kThird, "【17．"), "（第1回）2027年7月15日（屋根工事）");
  EXPECT_EQ(item(kSummary2, "（第2回）"), "（第2回）2027年9月1日（内装工事）");
  EXPECT_EQ(value("date_process_1"), "2027年7月15日");
  outline({{"specific_process", "屋根工事 2027年7月15日"}, {"form_specific_process_date", ""}});
  EXPECT_EQ(item(kThird, "【17．"), "屋根工事 2027年7月15日") << "the date in the person's words stays as it was";
  EXPECT_FALSE(missing(kThird, "【17．"));
}

// 第四面 5・6: the person's; a 案 only where the inputs say it (法第21条の規模 and the use for 6; the 構造の仕様（防火） for 5).
TEST_F(FormCheck1, TheMainStructureAndArticles21And27) {
  house();
  EXPECT_TRUE(has(item(kFourth, "【6．", 0), "□"));
  const auto f = face(kFourth);
  std::string all;
  for (const auto& r : f.table.rows) all += r[1] + "\n";
  EXPECT_TRUE(has(all, "■建築基準法第21条又は第27条の規定の適用を受けない（案）")) << all;
  outline({{"form_building_height", "16.5"}, {"form_building_eaves", "9"}});
  EXPECT_TRUE(missing(kFourth, "【6．建築基準法第21条")) << "over 16 m: not proposed";
  outline({{"form_building_height", "7.5"}, {"main_use", "共同住宅"}, {"use_code", "08030"}});
  EXPECT_TRUE(missing(kFourth, "【6．建築基準法第21条")) << "a 特殊建築物: not proposed";
  outline({{"form_building_article21_27", "r110"}, {"form_building_main_structure", "quasi"}});
  EXPECT_FALSE(missing(kFourth, "【6．建築基準法第21条"));
  EXPECT_FALSE(missing(kFourth, "【5．主要構造部】"));
  EXPECT_EQ(value("check_main_structure_quasi"), "1");
  EXPECT_EQ(value("check_article21_27_r110"), "1");
}

// 第四面 8 ハ・ニ, 11 ハ〜ト, 18・19: the person's; 11 ハ a 案 by the class (法第6条の4: 第3号 and a 建築士's design).
TEST_F(FormCheck1, TheExceptionOfArticle6_4) {
  house();
  // Two storeys are not 第3号 (法第6条第1項): the class read from the model is enough for the 案.
  EXPECT_TRUE(has(item(kFourth, "【ハ．建築基準法第6条の4"), "■無（案）"));
  outline({{"building_class", "3"}, {"architect_designed", "yes"}});
  EXPECT_FALSE(has(item(kFourth, "【ハ．建築基準法第6条の4"), "（案）")) << "the class given and the storeys disagree: nothing proposed";
  EXPECT_TRUE(missing(kFourth, "第6条の4第1項"));
  outline({{"building_class", "2"}});
  EXPECT_TRUE(has(item(kFourth, "【ハ．建築基準法第6条の4"), "■無（案）")) << item(kFourth, "【ハ．建築基準法第6条の4");
  EXPECT_FALSE(missing(kFourth, "第10条各号"));
  outline({{"form_building_article6_4", "yes"}});
  EXPECT_TRUE(missing(kFourth, "第10条各号"));
  outline({{"form_building_article6_4_item", "1"}});
  EXPECT_TRUE(missing(kFourth, "認定型式の認定番号") && missing(kFourth, "適合する一連の規定"));
  outline({{"form_building_type_approval", "架空-1"}, {"form_building_type_rules", "ro"}, {"form_building_rooftop_storeys", "1"},
           {"form_building_matters", "架空の事項"}, {"form_building_remarks", "燃えしろ設計"}});
  const auto f = face(kFourth);
  EXPECT_EQ(item(f, "【ホ．認定型式の認定番号】"), "架空-1");
  EXPECT_EQ(item(f, "【ハ．昇降機塔等の階の数】"), "1");
  EXPECT_EQ(item(f, "【18．その他必要な事項】"), "架空の事項");
  EXPECT_EQ(item(f, "【19．備考】"), "燃えしろ設計");
  EXPECT_EQ(value("check_type_rules_ro"), "1");
}

// 第五面 6 ロ: a storey of 200 ㎡ or less has no 特定天井 (平成25年国土交通省告示第771号 第二): 案 「無」 on each storey; 8: the person's.
TEST_F(FormCheck1, TheSpecialCeilingIsProposedNoneForASmallHouse) {
  house();
  outline({{"form_building_storey_matters", "架空の階の事項"}});
  int storeys = 0;
  for (const auto& f : faces()) {
    if (!has(f.title, kFifth)) continue;
    ++storeys;
    EXPECT_EQ(item(f, "特定天井"), "□有　■無（案）") << f.title;
    EXPECT_EQ(item(f, "【8．その他必要な事項】"), "架空の階の事項") << f.title;
  }
  EXPECT_EQ(storeys, 2);
  outline({{"form_building_special_ceiling", "yes"}});
  EXPECT_EQ(item(kFifth, "特定天井"), "■有　□無");
}

// 第六面 (様式の注意 7③・④): of one building 2・3 欄 need not be written: never 未入力; 4〜6 only of a 構造計算.
TEST_F(FormCheck1, TheSixthFaceAsksOnlyForWhatItsNotesSay) {
  house();
  outline({{"form_building_height", ""}, {"form_building_eaves", ""}, {"structure", ""}, {"form_building_below", ""}});
  EXPECT_FALSE(missing(kSixth, "【3．")) << json(face(kSixth).missing).dump();
  EXPECT_FALSE(missing(kSixth, "【5．"));
  outline({{"structural_method", "calculation"}});
  EXPECT_TRUE(missing(kSixth, "【5．構造計算の区分】"));
  EXPECT_FALSE(missing(kSixth, "【4．"));
  outline({{"form_building_calc_kind", "r81_3"}, {"form_building_calc_program", "架空の計算 1.0"}, {"form_building_calc_program_kind", "other"}});
  EXPECT_TRUE(face(kSixth).missing.empty() || !missing(kSixth, "構造計算")) << json(face(kSixth).missing).dump();
  EXPECT_EQ(item(kSixth, "【イ．名称】"), "架空の計算 1.0");
  outline({{"form_building_calc_program_kind", "certified"}});
  EXPECT_TRUE(missing(kSixth, "大臣認定番号") && missing(kSixth, "【4．特定構造計算基準"));
}

// 概要書 第二面 18・19 (法第12条第1項・第3項): a 一戸建ての住宅 is not of those buildings: 案 「否」「無」; any other use: the person's.
TEST_F(FormCheck1, ThePeriodicInspectionOfTheSummary) {
  house();
  EXPECT_EQ(item(kSummary2, "【18．"), "□要　■否（案）");
  EXPECT_EQ(item(kSummary2, "【19．"), "□有　■無（案）");
  outline({{"main_use", "共同住宅"}, {"use_code", "08030"}});
  EXPECT_TRUE(missing(kSummary2, "【18．") && missing(kSummary2, "【19．"));
  outline({{"form_periodic_survey", "required"}, {"form_periodic_fire_equipment", "no"}});
  EXPECT_EQ(item(kSummary2, "【18．"), "■要　□否");
  EXPECT_EQ(value("check_fire_equipment_no"), "1");
}

// The window and the AI have the same list: every new key is among project_outline's items, optional, with a hint; none is a value
// of the app's own (the outline of a new document is empty).
TEST_F(FormCheck1, TheNewItemsAreInTheOneListOfTheWindowAndTheAi) {
  std::set<std::string> keys;
  for (const auto& f : doc::projectOutlineFields()) EXPECT_TRUE(keys.insert(f.key).second) << "twice: " << f.key;
  for (const char* key : {"form_designer4_documents", "form_supervisor2_name", "form_consulted4_number", "form_structural_review_to", "form_energy_plan_detail",
                          "form_contractor_license_number", "form_building_other_area", "form_slant_exception", "form_specific_process_3_date",
                          "form_building_main_structure", "form_building_article21_27", "form_building_article6_4", "form_building_special_ceiling",
                          "form_building_calc_kind", "form_periodic_survey", "form_periodic_fire_equipment"})
    EXPECT_TRUE(keys.count(key)) << key;
  EXPECT_TRUE(doc::projectOutline(m.document()).empty());
  EXPECT_FALSE(m.setProjectOutline({{"form_building_main_structure", "木造"}})) << "one of the choices";
  EXPECT_FALSE(m.setProjectOutline({{"form_building_other_area", "約12"}})) << "a figure";
}

// The figures come from one source: on the example houses the 申請書's and the 概要書's areas and rates are the 面積の表's and the
// 計画概要's, and they are the words of the drawing set's sheets.
class FormCheck1Figures : public testing::TestWithParam<const char*> {};
TEST_P(FormCheck1Figures, TheFormsAndTheDrawingsSayTheSameFigures) {
  doc::Modeler m;
  test::exampleHouse(m, GetParam());
  const doc::Document& d = m.document();
  draw::Table areas;
  for (int which = 0; which < 40 && areas.title != "面積の表"; ++which) areas = doc::scheduleTable(d, which);
  const auto last = [&](const std::string& row) {
    for (const auto& r : areas.rows)
      if (!r.empty() && r.front() == row) return r.back();
    return std::string("(no row)");
  };
  std::string outline;
  for (const auto& r : doc::scheduleTable(d, 10).rows)
    for (const auto& c : r) outline += c + "\n";
  doc::DrawingSetSpec spec;
  spec.purpose = "submit";
  spec.cache = doc::sharedDrawingSetCache();
  const auto set = doc::drawingSet(d, spec);
  ASSERT_TRUE(set) << set.error();
  // The sheets' words apart from the two forms'.
  std::string drawn;
  for (std::size_t i = 0; i < set->sheets.size(); ++i)
    if (!has(set->names[i], "確認申請書") && !has(set->names[i], "概要書"))
      for (const auto& t : set->sheets[i].items) drawn += t.text + "\n";
  int papers = 0;
  for (const auto& f : doc::permitApplicationFaces(d)) {
    if (f.title != kThird && f.title != kSummary2) continue;
    ++papers;
    const auto of = [&](const std::string& label, int nth) { return FormCheck1::item(f, label, nth); };
    const std::string site = of("【イ．敷地面積】", 0), building = of("【イ．建築物全体】", 0), floor = of("【イ．建築物全体】", 1);
    const std::string coverage = of("【ハ．建蔽率】", 0), ratio = of("【タ．容積率】", 0);
    EXPECT_TRUE(has(building, "（合計）" + last("建築面積") + " ㎡")) << building << " / " << last("建築面積");
    EXPECT_EQ(of("【ヨ．延べ面積】", 0), last("容積率の算定の延べ面積") + " ㎡");
    EXPECT_TRUE(has(last("建蔽率"), coverage.substr(0, coverage.find(' ')))) << coverage << " / " << last("建蔽率");
    EXPECT_TRUE(has(last("容積率"), ratio.substr(0, ratio.find(' ')))) << ratio << " / " << last("容積率");
    const auto number = [](const std::string& s) { return s.substr(0, s.find(' ')); };
    const std::string total = floor.substr(floor.rfind("）") + std::string("）").size());
    for (const std::string& figure : {number(site), number(total), number(coverage), number(ratio)}) {
      EXPECT_FALSE(figure.empty());
      EXPECT_TRUE(has(outline, figure)) << "計画概要: " << figure;
      EXPECT_TRUE(has(drawn, figure)) << "the drawing set: " << figure;
    }
  }
  EXPECT_EQ(papers, 2);
  // 第四面 12: each storey's floor area is the 面積の表's. 例題 I is a 改築 whose 申請部分 is not given: its storeys are left 未入力.
  if (!doc::permitFormTransfer(d, true).newBuilding) return;
  for (const auto& f : doc::permitApplicationFaces(d)) {
    if (f.title != kFourth) continue;
    const auto t = doc::areaTable(d);
    for (const auto& r : t.rows)
      if (r.legalKnown && r.legalFloor > 0) {
        const std::string written = doc::permitArea(d, r.legalFloor, false);
        bool found = false;
        for (const auto& row : f.table.rows) found |= has(row[1], "（申請部分）" + written + " ㎡");
        EXPECT_TRUE(found) << r.level << " " << written;
        EXPECT_TRUE(has(drawn, written)) << r.level << " " << written;
      }
  }
}
INSTANTIATE_TEST_SUITE_P(Examples, FormCheck1Figures, testing::Values("f", "g", "h", "i"));
