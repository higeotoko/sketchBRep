// Lane forms1 (docs/lanes/forms1.md): the 確認申請書 (施行規則 別記第二号様式 第一面〜第六面) and the 建築計画概要書 (別記第三号様式)
// as sheets of the application and kept sets, filled from the values of the Word forms; check_drawing_set lists what is empty.
#include <gtest/gtest.h>

#include <algorithm>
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
// An example house as its script makes it (tools/examples/example_*_calls.json through the command API; the drawing,
// export and check steps skipped), as test_bugfix1_examples.cpp makes it.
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


bool isForm(const std::string& name) { return name.rfind("確認申請書", 0) == 0 || name.rfind("建築計画概要書", 0) == 0; }
std::string sheetWords(const doc::DrawingSet& set, std::size_t i) {
  std::string all;
  for (const auto& item : set.sheets[i].items) all += item.text + "｜";
  return all;
}
// The sheets of a set whose name begins with `name` (a face split over pages is 「…（1/2）」 ...).
std::vector<std::size_t> sheetsOf(const doc::DrawingSet& set, const std::string& name) {
  std::vector<std::size_t> out;
  for (std::size_t i = 0; i < set.names.size(); ++i)
    if (set.names[i].rfind(name, 0) == 0) out.push_back(i);
  return out;
}

class Forms1H : public testing::Test {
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
doc::Modeler* Forms1H::modeler = nullptr;
}  // namespace

// The application set (submit) and the kept set (keep) of 例題H begin with the forms' faces, in the 様式's order (第五面 per
// storey); the whole set (all) has none. Every face's sheets are laid out (words on them).
TEST_F(Forms1H, TheApplicationAndKeptSetsBeginWithTheForms) {
  const std::vector<std::string> faces = {"確認申請書（第一面）", "確認申請書（第二面）", "確認申請書（第三面）", "確認申請書（第四面）",
                                          "確認申請書（第五面・1階）", "確認申請書（第五面・2階）", "確認申請書（第六面）",
                                          "建築計画概要書（第一面）", "建築計画概要書（第二面）", "建築計画概要書（第三面）"};
  for (const char* purpose : {"submit", "keep"}) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto set = doc::drawingSet(modeler->document(), spec);
    ASSERT_TRUE(set) << set.error();
    std::size_t last = 0;
    for (const auto& face : faces) {
      const auto at = sheetsOf(*set, face);
      ASSERT_FALSE(at.empty()) << purpose << ": " << face;
      EXPECT_GE(at.front(), last) << purpose << ": " << face << " in the 様式's order";
      last = at.front();
      for (std::size_t i : at) EXPECT_GT(set->sheets[i].items.size(), 4u) << purpose << ": " << set->names[i];
    }
    // Before every drawing: the forms come after the cover and the list only.
    std::size_t firstForm = set->names.size(), firstDrawing = set->names.size();
    for (std::size_t i = 0; i < set->names.size(); ++i) {
      const bool front = set->names[i].rfind("表紙", 0) == 0 || set->names[i].rfind("図面リスト", 0) == 0;
      if (isForm(set->names[i])) firstForm = std::min(firstForm, i);
      else if (!front) firstDrawing = std::min(firstDrawing, i);
    }
    EXPECT_LT(firstForm, firstDrawing) << purpose;
  }
  doc::DrawingSetSpec all;
  const auto whole = doc::drawingSet(modeler->document(), all);
  ASSERT_TRUE(whole);
  EXPECT_EQ(std::count_if(whole->names.begin(), whole->names.end(), isForm), 0) << "the whole set as before";
}

// The forms are filled from the outline and the model as the Word forms are (permitFormTransfer): 例題H's 建築主, 地名地番 and
// 構造 on the sheets; the 延べ面積 as the papers write it (the storeys as written, added: 122.13 m², lane persona5 の申し送り),
// not the total cut once (122.14). Each item left 「未入力」 is listed (check_drawing_set's form_fields_missing), and nothing
// listed is filled.
TEST_F(Forms1H, TheFormsAreFilledAndWhatIsEmptyIsListed) {
  const doc::Document& d = modeler->document();
  const doc::PermitFormTransfer t = doc::permitFormTransfer(d, true);
  ASSERT_TRUE(t.values.count("floor_area"));
  EXPECT_EQ(t.values.at("floor_area"), "122.13 ㎡");
  EXPECT_EQ(t.values.at("detail_floor_total"), "122.13 ㎡");
  const auto faces = doc::permitApplicationFaces(d);
  ASSERT_GE(faces.size(), 9u);
  std::size_t marked = 0, listed = 0;
  for (const auto& face : faces) {
    for (const auto& row : face.table.rows) {
      ASSERT_EQ(row.size(), 2u) << face.title;
      if (row[1].find("未入力") != std::string::npos) ++marked;
    }
    listed += face.missing.size();
  }
  EXPECT_EQ(marked, listed) << "every 未入力 on the forms is listed, and only those";
  EXPECT_GT(listed, 0u) << "例題H leaves some (申請先, 主要構造部 ...)";

  doc::DrawingSetSpec spec;
  spec.purpose = "submit";
  const auto set = doc::drawingSet(d, spec);
  ASSERT_TRUE(set);
  const auto second = sheetsOf(*set, "確認申請書（第二面）"), third = sheetsOf(*set, "確認申請書（第三面）");
  ASSERT_FALSE(second.empty());
  ASSERT_FALSE(third.empty());
  std::string secondWords, thirdWords;
  for (std::size_t i : second) secondWords += sheetWords(*set, i);
  for (std::size_t i : third) thirdWords += sheetWords(*set, i);
  EXPECT_NE(secondWords.find("架空 建築主H"), std::string::npos) << secondWords.substr(0, 600);
  EXPECT_NE(thirdWords.find("122.13 ㎡"), std::string::npos);
  EXPECT_EQ(thirdWords.find("122.14"), std::string::npos);
  EXPECT_NE(thirdWords.find("木造"), std::string::npos);
  EXPECT_NE(thirdWords.find("74.77 %"), std::string::npos) << "the 容積率 as the 計画概要 writes it";

  api::CommandApi api(*modeler);
  const json r = json::parse(api.execute(json{{"command", "check_drawing_set"}, {"args", {{"purpose", "submit"}}}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 400);
  const json result = r.at("result");
  EXPECT_EQ(result.value("errors", -1), 0);
  ASSERT_TRUE(result.contains("form_fields_missing"));
  EXPECT_EQ(result.at("form_fields_missing").size(), listed);
  bool firstFace = false;
  for (const auto& s : result.at("form_fields_missing")) firstFace |= s.get<std::string>().find("建築主事等又は指定確認検査機関") != std::string::npos;
  EXPECT_TRUE(firstFace) << "the 申請先 of 第一面 is not in 例題H's outline";
  // The whole set's check does not list the forms (it has none).
  const json w = json::parse(api.execute(json{{"command", "check_drawing_set"}, {"args", {{"purpose", "all"}, {"limit", 1}}}}.dump()));
  EXPECT_FALSE(w.at("result").contains("form_fields_missing"));
}

// Given the 第一面's 申請先 and 日付 (two outline fields of their own), the sheet writes them and lists them no more.
TEST(Forms1, TheFirstFacesAddresseeAndDateAreGiven) {
  doc::Modeler m;
  const auto first = [&] {
    for (const auto& f : doc::permitApplicationFaces(m.document()))
      if (f.title == "確認申請書（第一面）") return f;
    return doc::PermitFormFace{};
  };
  const auto missingHas = [](const doc::PermitFormFace& f, const std::string& what) {
    return std::any_of(f.missing.begin(), f.missing.end(), [&](const std::string& s) { return s.find(what) != std::string::npos; });
  };
  ASSERT_EQ(first().title, "確認申請書（第一面）");
  EXPECT_TRUE(missingHas(first(), "建築主事等又は指定確認検査機関"));
  EXPECT_TRUE(missingHas(first(), "申請の年月日"));
  ASSERT_TRUE(m.setProjectOutline({{"form_application_to", "架空確認検査機関"}, {"form_application_date", "2027-05-10"}, {"client", "架空 建築主"}}));
  const auto f = first();
  EXPECT_FALSE(missingHas(f, "建築主事等又は指定確認検査機関"));
  EXPECT_FALSE(missingHas(f, "申請の年月日"));
  std::string words;
  for (const auto& row : f.table.rows) words += row[0] + "＝" + row[1] + "｜";
  EXPECT_NE(words.find("架空確認検査機関"), std::string::npos) << words;
  EXPECT_NE(words.find("2027年5月10日"), std::string::npos) << words;
  EXPECT_NE(words.find("申請者氏名＝架空 建築主"), std::string::npos) << words;
}
