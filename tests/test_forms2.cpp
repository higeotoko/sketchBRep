// Lane forms2 (docs/lanes/forms2.md): the forms' 案 — what the model and the inputs suggest for an item the person decides
// (第二面 3ト・5ト the 設計図書 from the sheet list, 第四面 7 法第61条 from the fire inputs, the heights from the model), written
// on the sheet with 「（案）」 until the person confirms it (the project outline's field); the 概要書 第三面 with the
// 付近見取図 beside the 配置図; check_drawing_set telling 未入力 from 案（未確認）.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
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

std::string metres(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.3f m", mm / 1000.0);
  return b;
}
const doc::PermitFormFace* faceOf(const std::vector<doc::PermitFormFace>& faces, const std::string& title) {
  for (const auto& f : faces)
    if (f.title == title) return &f;
  return nullptr;
}
// The words written in an item of a face (the first row whose label ends with `item`), "" when none.
std::string written(const doc::PermitFormFace& face, const std::string& item) {
  for (const auto& row : face.table.rows)
    if (row[0].size() >= item.size() && row[0].compare(row[0].size() - item.size(), item.size(), item) == 0) return row[1];
  return {};
}
bool proposedHas(const doc::PermitFormFace& face, const std::string& what) {
  return std::any_of(face.proposed.begin(), face.proposed.end(), [&](const auto& p) { return p.item.find(what) != std::string::npos; });
}
bool missingHas(const doc::PermitFormFace& face, const std::string& what) {
  return std::any_of(face.missing.begin(), face.missing.end(), [&](const std::string& s) { return s.find(what) != std::string::npos; });
}

class Forms2H : public testing::Test {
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
doc::Modeler* Forms2H::modeler = nullptr;
}  // namespace

// 例題H gives no 最高の高さ・軒の高さ in its outline: the model's (as the elevations measure them: shadowMeasure) are written
// as 案 on 第三面 13・第四面 9・第六面 3 and the 概要書 第二面, not 未入力; 第四面 7 is 案 「適用を受けない」 (法第22条区域, not a
// 防火地域・準防火地域); 3ト・5ト are 案 of the drawing list. Every 案 says what confirms it (an outline field and its value).
TEST_F(Forms2H, TheModelAndTheInputsGiveProposals) {
  const doc::Document& d = modeler->document();
  const auto measure = doc::shadowMeasure(d);
  ASSERT_TRUE(measure.heightMm && measure.eaveMm);
  const auto faces = doc::permitApplicationFaces(d);
  const auto* third = faceOf(faces, "確認申請書（第三面）");
  const auto* fourth = faceOf(faces, "確認申請書（第四面）");
  const auto* sixth = faceOf(faces, "確認申請書（第六面）");
  const auto* second = faceOf(faces, "確認申請書（第二面）");
  const auto* summary2 = faceOf(faces, "建築計画概要書（第二面）");
  ASSERT_TRUE(third && fourth && sixth && second && summary2);
  EXPECT_EQ(written(*third, "【イ．最高の高さ】"), metres(*measure.heightMm) + "（案）");
  EXPECT_EQ(written(*fourth, "【イ．最高の高さ】"), metres(*measure.heightMm) + "（案）");
  EXPECT_EQ(written(*fourth, "【ロ．最高の軒の高さ】"), metres(*measure.eaveMm) + "（案）");
  EXPECT_EQ(written(*sixth, "【ロ．最高の軒の高さ】"), metres(*measure.eaveMm) + "（案）");
  EXPECT_EQ(written(*summary2, "【イ．最高の高さ】"), metres(*measure.heightMm) + "（案）");
  EXPECT_FALSE(missingHas(*third, "最高の高さ"));
  EXPECT_TRUE(proposedHas(*third, "最高の高さ"));
  EXPECT_TRUE(proposedHas(*fourth, "最高の軒の高さ"));
  const std::string article61 = written(*fourth, "【7．建築基準法第61条の規定の適用】");
  EXPECT_NE(article61.find("■建築基準法第61条の規定の適用を受けない（案）"), std::string::npos) << article61;
  EXPECT_TRUE(proposedHas(*fourth, "第61条"));
  EXPECT_FALSE(missingHas(*fourth, "第61条"));
  EXPECT_TRUE(proposedHas(*second, "作成又は確認した設計図書"));
  EXPECT_TRUE(proposedHas(*second, "工事と照合する設計図書"));
  EXPECT_NE(written(*second, "【ト．作成又は確認した設計図書】").find("（案）"), std::string::npos);
  for (const auto& face : faces)
    for (const auto& p : face.proposed) {
      EXPECT_FALSE(p.key.empty()) << face.title << " " << p.item;
      EXPECT_FALSE(p.keyValue.empty()) << face.title << " " << p.item;
      EXPECT_EQ(p.key.rfind("form_", 0), 0u) << p.key;
    }
  // The Word forms write the person's values only: a 案 is not put in them (the rows list it).
  const doc::PermitFormTransfer t = doc::permitFormTransfer(d, true);
  EXPECT_FALSE(t.values.count("building_height"));
  EXPECT_TRUE(std::any_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r.state == "案（未確認）"; }));
}

// check_drawing_set: form_fields_missing is the 未入力 only; form_fields_proposed the 案 (with the set_project_outline that
// confirms each). Confirming one (the outline field, one undo step) writes it as given: no 「（案）」, not listed.
TEST_F(Forms2H, CheckTellsMissingFromProposedAndConfirmingWritesIt) {
  api::CommandApi api(*modeler);
  const auto check = [&] {
    const json r = json::parse(api.execute(json{{"command", "check_drawing_set"}, {"args", {{"purpose", "submit"}}}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump().substr(0, 300);
    return r.value("result", json::object());
  };
  const json before = check();
  EXPECT_EQ(before.value("errors", -1), 0);
  ASSERT_TRUE(before.contains("form_fields_missing"));
  ASSERT_TRUE(before.contains("form_fields_proposed"));
  ASSERT_FALSE(before.at("form_fields_proposed").empty());
  std::set<std::string> missing;
  for (const auto& s : before.at("form_fields_missing")) missing.insert(s.get<std::string>());
  json height;
  for (const auto& p : before.at("form_fields_proposed")) {
    ASSERT_TRUE(p.contains("item") && p.contains("value") && p.contains("set_project_outline")) << p.dump();
    EXPECT_FALSE(missing.count(p.at("item").get<std::string>())) << p.dump();
    if (p.at("item").get<std::string>().find("第三面 【13．建築物の高さ等】 【イ．最高の高さ】") != std::string::npos) height = p;
  }
  ASSERT_FALSE(height.is_null()) << before.at("form_fields_proposed").dump().substr(0, 800);
  const json confirm = height.at("set_project_outline");
  ASSERT_TRUE(confirm.contains("form_building_height"));
  const json r = json::parse(api.execute(json{{"command", "set_project_outline"}, {"args", {{"items", confirm}}}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 300);
  const auto faces = doc::permitApplicationFaces(modeler->document());
  const auto* third = faceOf(faces, "確認申請書（第三面）");
  ASSERT_TRUE(third);
  EXPECT_EQ(written(*third, "【イ．最高の高さ】"), confirm.at("form_building_height").get<std::string>() + " m");
  EXPECT_FALSE(proposedHas(*third, "最高の高さ"));
  const json after = check();
  EXPECT_LT(after.at("form_fields_proposed").size(), before.at("form_fields_proposed").size());
  EXPECT_EQ(after.at("form_fields_missing").size(), before.at("form_fields_missing").size());
  ASSERT_TRUE(modeler->undo());
}

// The 概要書 第三面 (第三号様式: 付近見取図 above, 配置図 below) has both: 例題H gives its vicinity map's place. Side by side
// when they fit the A3; 例題H's 配置図 (its words take most of the paper) is followed by 「建築計画概要書（第三面・付近見取図）」.
TEST_F(Forms2H, TheSummaryThirdFaceHasTheVicinityMapAndTheSitePlan) {
  doc::DrawingSetSpec spec;
  spec.purpose = "submit";
  const auto set = doc::drawingSet(modeler->document(), spec);
  ASSERT_TRUE(set) << set.error();
  std::vector<std::size_t> at;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].rfind("建築計画概要書（第三面", 0) == 0) at.push_back(i);
  ASSERT_FALSE(at.empty());
  ASSERT_LE(at.size(), 2u);
  EXPECT_EQ(set->names[at.front()], "建築計画概要書（第三面）");
  if (at.size() == 2) {
    EXPECT_EQ(at.back(), at.front() + 1) << "the map right after the 配置図";
    EXPECT_EQ(set->names[at.back()], "建築計画概要書（第三面・付近見取図）");
  }
  std::string words;
  for (std::size_t i : at) {
    for (const auto& item : set->sheets[i].items) words += item.text + "｜";
    EXPECT_FALSE(set->sheets[i].overflows) << set->names[i];
  }
  EXPECT_NE(words.find("付近見取図"), std::string::npos);
  EXPECT_NE(words.find("国土地理院"), std::string::npos) << "the map's 出典";
  EXPECT_NE(words.find("敷地境界"), std::string::npos) << "the 配置図";
}

// 第四面 7 from the fire inputs, as 案: 法第22条区域・指定なし → 適用を受けない; a 準防火地域 building chosen 準耐火 (令第136条の2
// 第二号イ: b_107_2) → 準耐火建築物; no 防火地域 given → nothing (未入力). Given (form_building_article61): written, no 案.
TEST(Forms2, Article61FollowsTheFireInputs) {
  doc::Modeler m;
  const auto fourth = [&] {
    for (const auto& f : doc::permitApplicationFaces(m.document()))
      if (f.title == "確認申請書（第四面）") return f;
    return doc::PermitFormFace{};
  };
  const std::string item = "【7．建築基準法第61条の規定の適用】";
  EXPECT_TRUE(missingHas(fourth(), "第61条"));
  ASSERT_TRUE(m.setProjectOutline({{"fire_zone", "none"}}));
  EXPECT_NE(written(fourth(), item).find("■建築基準法第61条の規定の適用を受けない（案）"), std::string::npos) << written(fourth(), item);
  ASSERT_TRUE(m.setProjectOutline({{"fire_zone", "quasi_fire"}}));
  api::CommandApi api(m);
  const json r = json::parse(api.execute(json{{"command", "set_fire_envelope"}, {"args", {{"building", "b_107_2"}, {"source", "架空の設計図書"}}}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 300);
  EXPECT_NE(written(fourth(), item).find("■準耐火建築物（案）"), std::string::npos) << written(fourth(), item);
  EXPECT_TRUE(proposedHas(fourth(), "第61条"));
  ASSERT_TRUE(m.setProjectOutline({{"form_building_article61", "quasi_fireproof"}}));
  const auto given = fourth();
  EXPECT_NE(written(given, item).find("■準耐火建築物"), std::string::npos);
  EXPECT_EQ(written(given, item).find("（案）"), std::string::npos);
  EXPECT_FALSE(proposedHas(given, "第61条"));
}
