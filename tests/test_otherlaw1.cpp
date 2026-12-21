// Lane otherlaw1 (docs/lanes/otherlaw1.md): the applications and notices outside the permit (one checklist the designer
// keeps: needed / applied / obtained / none, the document's number and date) — the 建築基準関係規定 of 建築基準法施行令
// 第9条 printed on the table 「その他の申請・届出」 (未入力 until answered: the set stays 未完) — and the scope of the checks (新築・一戸建ての
// 住宅・木造軸組; anything else 「判定の範囲外」, never a pass). Through the MCP tool other_laws, as the AI and the screen use it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OtherLaws.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
json lookup(const json& saved, const std::string& path) {
  std::stringstream in(path);
  std::string part;
  std::getline(in, part, '.');
  json v = saved.at(part);
  while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
  return v;
}
json substitute(const json& v, const json& saved) {
  if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(saved, v.get<std::string>().substr(1));
  if (v.is_array()) {
    json out = json::array();
    for (const auto& x : v) out.push_back(substitute(x, saved));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, x] : v.items()) out[k] = substitute(x, saved);
    return out;
  }
  return v;
}
// An example house as its script makes it (as test_forms1.cpp makes it).
void example(doc::Modeler& m, const std::string& name) {
  static const std::set<std::string> skippedNames = {"save", "save_copy", "open", "select", "set_view", "preview", "permit_checks",
                                                     "check_drawing_set", "check_frame", "check_structure", "check_foundation",
                                                     "check_wall_quantity", "column_n_values", "take_off", "area_table"};
  const std::filesystem::path path = std::filesystem::path(SBR_SOURCE_DIR) / "tools" / "examples" / ("example_" + name + "_calls.json");
  std::ifstream file(path, std::ios::binary);
  ASSERT_TRUE(file) << path.string();
  const json calls = json::parse(file);
  api::CommandApi api(m);
  json saved = json::object();
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    bool skip = skippedNames.count(tool) > 0;
    for (const char* p : {"ui_", "export_", "capture_", "render_", "send_"}) skip = skip || tool.rfind(p, 0) == 0;
    if (skip) continue;
    json args;
    try {
      args = substitute(c.value("args", json::object()), saved);
    } catch (const std::exception&) {
      continue;
    }
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    if (!r.value("ok", false)) continue;
    if (c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json());
  }
}

json call(api::CommandApi& api, const std::string& tool, const json& args) {
  return json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
}
json ok(api::CommandApi& api, const std::string& tool, const json& args) {
  const json r = call(api, tool, args);
  EXPECT_TRUE(r.value("ok", false)) << tool << ": " << r.dump().substr(0, 400);
  return r.value("result", json::object());
}
// The table 「その他の申請・届出」's rows (申請・届出 -> 状態, 区分).
std::map<std::string, std::pair<std::string, std::string>> otherRows(const doc::Document& document) {
  std::map<std::string, std::pair<std::string, std::string>> out;
  const draw::Table t = doc::otherLawsTable(document);
  EXPECT_EQ(t.title, "その他の申請・届出");
  for (const auto& row : t.rows) out[row[0]] = {row[1], row.size() > 3 ? row[3] : std::string()};
  return out;
}
const json* modelFinding(const json& check, const std::string& kind) {
  for (const auto& f : check.at("model"))
    if (f.value("kind", "") == kind) return &f;
  return nullptr;
}
std::string stateOf(const json& laws, const std::string& key) {
  for (const auto& q : laws.at("scope"))
    if (q.value("key", "") == key) return q.value("state", "");
  return "(none)";
}

class OtherLaw1H : public testing::Test {
 protected:
  static void SetUpTestSuite() {
    modeler = new doc::Modeler;
    example(*modeler, "h");
  }
  static void TearDownTestSuite() {
    delete modeler;
    modeler = nullptr;
  }
  static doc::Modeler* modeler;
};
doc::Modeler* OtherLaw1H::modeler = nullptr;
}  // namespace

// 例題H answers nothing yet: the table 「その他の申請・届出」 (right after the 計画概要 in the application set) lists the six
// 建築基準関係規定 (令第9条 第七号・第八号・第九号・第十二号・第十五号・
// 第十六号) as 未入力, check_drawing_set says so (a warning: errors stay 0) and the scope is 未回答 (its 構造 「木造」 does
// not say 軸組; its 主要用途 「一戸建ての住宅」 answers the use).
TEST_F(OtherLaw1H, TheStandardRelatedLawsAreUnansweredAndTheScopeIsAsked) {
  api::CommandApi api(*modeler);
  const auto rows = otherRows(modeler->document());
  ASSERT_EQ(rows.size(), 6u);
  for (const auto& [label, cell] : rows) {
    EXPECT_EQ(cell.first, "未入力") << label;
    EXPECT_EQ(cell.second.rfind("建築基準関係規定（令第9条第", 0), 0u) << label << cell.second;
  }
  ASSERT_TRUE(rows.count("給水装置工事の申込み"));
  EXPECT_EQ(rows.at("給水装置工事の申込み").second, "建築基準関係規定（令第9条第七号）");
  const json laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(laws.value("verdict", ""), "未回答");
  EXPECT_EQ(stateOf(laws, "use"), "範囲内");
  EXPECT_EQ(stateOf(laws, "work_kind"), "範囲内");
  EXPECT_EQ(stateOf(laws, "method"), "未回答");
  EXPECT_EQ(laws.at("unanswered_standard_related").size(), 6u);
  const json check = ok(api, "check_drawing_set", {{"purpose", "submit"}});
  EXPECT_EQ(check.value("errors", -1), 0);
  ASSERT_TRUE(check.contains("check_scope")) << check.dump().substr(0, 200);
  EXPECT_EQ(check.at("check_scope").value("verdict", ""), "未回答");
  const json* unanswered = modelFinding(check, "other_law_unanswered");
  ASSERT_TRUE(unanswered);
  EXPECT_EQ(unanswered->at("items").size(), 6u);
  EXPECT_EQ(unanswered->value("severity", ""), "warning");
  EXPECT_TRUE(modelFinding(check, "check_scope_unanswered"));
  // The application set: the table on its own sheet right after the 計画概要 (that one is not made longer).
  std::vector<std::string> names;
  for (const auto& s : check.at("sheets")) names.push_back(s.value("name", ""));
  const auto at = std::find(names.begin(), names.end(), "その他の申請・届出");
  ASSERT_NE(at, names.end());
  ASSERT_NE(at, names.begin());
  EXPECT_EQ((at - 1)->rfind("計画概要", 0), 0u) << *(at - 1);
  // The whole set (all) has no such sheet: the outline as it was.
  const json all = ok(api, "check_drawing_set", {{"purpose", "all"}});
  for (const auto& s : all.at("sheets")) EXPECT_NE(s.value("name", ""), "その他の申請・届出");
}

// The designer's answers, in one undo step: what was answered prints on the table (該当なし of the others does not), the
// 建築基準関係規定 rows no longer say 未入力 (the set's 未完 count drops by them), the scope becomes 範囲内; one undo gives
// it all back.
TEST_F(OtherLaw1H, AnsweringPrintsOnTheOutlineAndUndoesInOneStep) {
  api::CommandApi api(*modeler);
  const json before = ok(api, "check_drawing_set", {{"purpose", "submit"}});
  const std::string outlineBefore = modeler->document().settings().projectOutline;
  const json set = {
      {"apps",
       {{"water", {{"status", "applied"}, {"doc", "第12号"}, {"date", "2027-01-10"}}},
        {"sewer", {{"status", "obtained"}, {"doc", "排水設備計画確認 第3号"}}},
        {"septic", {{"status", "none"}}},
        {"fill", {{"status", "none"}}},
        {"development", {{"status", "none"}}},
        {"river_basin", {{"status", "none"}}},
        {"road", {{"status", "needed"}, {"note", "乗入れ 1 か所"}}},
        {"recycle", {{"status", "none"}}}}},
      {"scope", {{"method", "timber_frame"}, {"farmland", "no"}, {"hazard", "none"}}}};
  const json laws = ok(api, "other_laws", {{"set", set}});
  EXPECT_EQ(laws.value("verdict", ""), "範囲内") << laws.at("scope").dump();
  EXPECT_TRUE(laws.at("unanswered_standard_related").empty());
  const auto rows = otherRows(modeler->document());
  EXPECT_EQ(rows.at("給水装置工事の申込み").first, "申請・届出済み　第12号　2027-01-10");
  EXPECT_EQ(rows.at("浄化槽の設置").first, "該当なし");
  ASSERT_TRUE(rows.count("道路管理者以外の者の行う工事の承認（乗入れ・歩道の切下げ）"));
  EXPECT_EQ(rows.at("道路管理者以外の者の行う工事の承認（乗入れ・歩道の切下げ）").first, "要（未申請）（乗入れ 1 か所）");
  EXPECT_EQ(rows.at("道路管理者以外の者の行う工事の承認（乗入れ・歩道の切下げ）").second, "その他");
  EXPECT_FALSE(rows.count("対象建設工事の届出（分別解体等）"));  // 該当なし of one not 建築基準関係規定
  EXPECT_EQ(rows.size(), 7u);
  for (const auto& [label, cell] : rows) EXPECT_EQ(cell.first.find("未入力"), std::string::npos) << label;
  const json after = ok(api, "check_drawing_set", {{"purpose", "submit"}});
  EXPECT_EQ(after.value("errors", -1), 0);
  EXPECT_FALSE(modelFinding(after, "other_law_unanswered"));
  EXPECT_FALSE(modelFinding(after, "check_scope_unanswered"));
  EXPECT_EQ(after.at("check_scope").value("verdict", ""), "範囲内");
  EXPECT_EQ(after.value("unfinished", -1), before.value("unfinished", -1) - 6);
  EXPECT_EQ(after.value("warnings", -1), before.value("warnings", -1) - 2);
  ASSERT_TRUE(modeler->undo());
  EXPECT_EQ(modeler->document().settings().projectOutline, outlineBefore);
  EXPECT_EQ(ok(api, "other_laws", json::object()).value("verdict", ""), "未回答");
}

// Outside 新築・一戸建ての住宅・木造軸組 is 「判定の範囲外」 (never 範囲内); 市街化調整区域 and 農地 ask for the permission's
// record first (都市計画法 第43条・農地法 第4条): recorded, it is printed as entered (入力どおり), not judged.
TEST(OtherLaw1, OutsideTheScopeIsNeverInsideAndPermissionsAreRecorded) {
  doc::Modeler m;
  api::CommandApi api(m);
  ok(api, "set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}, {"structure", "木造軸組工法"}, {"work_kind", "new"}}}});
  ok(api, "other_laws", {{"set", {{"scope", {{"farmland", "no"}, {"hazard", "none"}, {"city_planning", "urbanization"}}}}}});
  json laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(laws.value("verdict", ""), "範囲内") << laws.at("scope").dump();
  EXPECT_EQ(stateOf(laws, "method"), "範囲内");  // 計画概要の構造 says 軸組
  // 工事種別 is the outline's own field: set from here, read there.
  ok(api, "other_laws", {{"set", {{"scope", {{"work_kind", "extension"}}}}}});
  EXPECT_EQ(doc::projectOutline(m.document()).at("work_kind"), "extension");
  laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(laws.value("verdict", ""), "判定の範囲外");
  EXPECT_EQ(stateOf(laws, "work_kind"), "判定の範囲外");
  ok(api, "other_laws", {{"set", {{"scope", {{"work_kind", "new"}, {"hazard", "sediment"}}}}}});
  laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(laws.value("verdict", ""), "判定の範囲外");
  for (const auto& q : laws.at("scope"))
    if (q.value("key", "") == "hazard") EXPECT_NE(q.value("basis", "").find("第80条の3"), std::string::npos);
  ok(api, "other_laws", {{"set", {{"scope", {{"hazard", "none"}, {"use", "other"}}}}}});
  EXPECT_EQ(ok(api, "other_laws", json::object()).value("verdict", ""), "判定の範囲外");
  ok(api, "other_laws", {{"set", {{"scope", {{"use", ""}, {"city_planning", "control"}}}}}});
  laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(stateOf(laws, "use"), "範囲内");  // the outline's 主要用途 again
  EXPECT_EQ(stateOf(laws, "city_planning"), "記録が要る");
  EXPECT_EQ(laws.value("verdict", ""), "未回答");
  ok(api, "other_laws", {{"set", {{"apps", {{"development", {{"status", "obtained"}, {"doc", "第43条許可 第7号"}}}}}}}});
  laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(stateOf(laws, "city_planning"), "入力どおり");
  EXPECT_EQ(laws.value("verdict", ""), "範囲内");
  ok(api, "other_laws", {{"set", {{"scope", {{"farmland", "yes"}}}}}});
  EXPECT_EQ(stateOf(ok(api, "other_laws", json::object()), "farmland"), "記録が要る");
  ok(api, "other_laws", {{"set", {{"apps", {{"farmland", {{"status", "applied"}}}}}}}});
  EXPECT_EQ(stateOf(ok(api, "other_laws", json::object()), "farmland"), "入力どおり");
  // A use that is not only a house is not read as one.
  ok(api, "set_project_outline", {{"items", {{"main_use", "一戸建ての住宅（事務所兼用）"}}}});
  EXPECT_EQ(stateOf(ok(api, "other_laws", json::object()), "use"), "未回答");
}

// What it cannot read is refused naming it, and nothing changes.
TEST(OtherLaw1, WrongAnswersChangeNothing) {
  doc::Modeler m;
  api::CommandApi api(m);
  ok(api, "other_laws", {{"set", {{"apps", {{"water", {{"status", "applied"}}}}}}}});
  const std::string kept = m.document().settings().projectOutline;
  for (const json& bad : {json{{"apps", {{"water", {{"status", "done"}}}}}}, json{{"apps", {{"gas", {{"status", "none"}}}}}},
                          json{{"scope", {{"hazard", "flood"}}}}, json{{"scope", {{"work_kind", "demolish"}}}},
                          json{{"apps", {{"water", {{"status", "applied"}, {"doc", "a\nb"}}}}}}, json{{"other", 1}}}) {
    const json r = call(api, "other_laws", {{"set", bad}});
    EXPECT_FALSE(r.value("ok", true)) << bad.dump();
    EXPECT_EQ(m.document().settings().projectOutline, kept) << bad.dump();
  }
  // null or an empty status takes an answer away.
  ok(api, "other_laws", {{"set", {{"apps", {{"water", nullptr}}}}}});
  for (const auto& a : ok(api, "other_laws", json::object()).at("apps"))
    if (a.value("key", "") == "water") EXPECT_EQ(a.value("status", "x"), "");
}
