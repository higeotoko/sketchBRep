// Lane persona5 (docs/lanes/persona5.md): the cut line's check (区切りの点検 cutcheck.md): C-3 (the AI's hint and its JSON keys on
// A-36 柱頭柱脚金物算定表), C-6 (「法規の適合は未評価」 on the application set's sections and elevations) and C-4 (the 容積率
// not from the 延べ面積 the papers write).
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
// An example house as its script makes it (made once for the suite, opened by each test: ExampleHouse.h, lane perf4).
void example(doc::Modeler& m, const std::string& name) { test::exampleHouse(m, name); }

// What a person reading the papers or the screen should not meet (U-05): the AI's tool names, JSON, the repository's files.
struct Leaks {
  std::set<std::string> tools;
  explicit Leaks(doc::Modeler& m) {
    const json schema = json::parse(api::CommandApi(m).schemaJson(), nullptr, false);
    std::function<void(const json&)> walk = [&](const json& v) {
      if (v.is_object()) {
        for (const auto& [k, x] : v.items()) {
          if ((k == "name" || k == "command") && x.is_string() && x.get<std::string>().find('_') != std::string::npos) tools.insert(x.get<std::string>());
          walk(x);
        }
      } else if (v.is_array()) {
        for (const auto& x : v) walk(x);
      }
    };
    walk(schema);
  }
  // "" when clean; else what it is and the words round it.
  std::string of(const std::string& text) const {
    const auto around = [&](std::size_t at) {
      const std::size_t from = at > 90 ? at - 90 : 0;
      return "…" + text.substr(from, 200) + "…";
    };
    static const std::regex path(R"((^|[^A-Za-z0-9])(docs|tools|assets|src|tests)/|[A-Za-z0-9_]\.(md|cpp|py|sbr)\b)");
    static const std::regex jsonText(R"(\{"|":\s*[\[\{"0-9tfn])");
    std::smatch m;
    if (std::regex_search(text, m, path)) return "a file: " + around(static_cast<std::size_t>(m.position()));
    if (std::regex_search(text, m, jsonText)) return "JSON: " + around(static_cast<std::size_t>(m.position()));
    static const std::regex word(R"([a-z][a-z0-9]*(_[a-z0-9]+)+)");
    for (std::sregex_iterator it(text.begin(), text.end(), word), end; it != end; ++it) {
      const auto at = static_cast<std::size_t>(it->position());
      const bool inWord = (at > 0 && (std::isalnum(static_cast<unsigned char>(text[at - 1])) || text[at - 1] == '/' || text[at - 1] == '.'));
      if (!inWord && tools.count(it->str())) return "the tool " + it->str() + ": " + around(at);
    }
    return std::string();
  }
};


// The words of the papers a person reads that are the AI's: its hints (「（AI は …）」「AI では …」), and the JSON keys and the
// tools' names (any snake_case word, and the 併用の壁's keys spec・spec2・combined).
std::string aiWords(const std::string& text, const Leaks& leaks) {
  if (auto why = leaks.of(text); !why.empty()) return why;
  const auto around = [&](std::size_t at) {
    const std::size_t from = at > 90 ? at - 90 : 0;
    return "…" + text.substr(from, 200) + "…";
  };
  // cutcheck2: the internal plan's names (「ロードマップ A1-2」) are not the paper's words either
  for (const char* hint : {"AI は", "AI では", "（AI", "AI の", "ロードマップ"})
    if (const auto at = text.find(hint); at != std::string::npos) return std::string("a hint: ") + around(at);
  static const std::regex key(R"((^|[^A-Za-z0-9_./-])(spec2?|combined|[a-z][a-z0-9]*(_[a-z0-9]+)+)($|[^A-Za-z0-9_]))");
  std::smatch m;
  // cutcheck2: a key after a tool's name was put in words (「（基礎計画 の rebar）」): a lone ASCII word in a Japanese aside
  static const std::regex lone(R"(の ([a-z][a-z0-9]*)）)");
  if (std::regex_search(text, m, lone)) return "a key " + m.str(1) + ": " + around(static_cast<std::size_t>(m.position(1)));
  if (std::regex_search(text, m, key)) return "a key " + m.str(2) + ": " + around(static_cast<std::size_t>(m.position(2)));
  return std::string();
}

class Persona5Examples : public testing::TestWithParam<const char*> {};
}  // namespace

// C-3 (N2-01 の残り) and C-6 (S-6 の残り): on the application set (submit) and the kept set (keep) of two example houses with
// a 併用の壁 (G, H), no paper says the AI's hints, keys or tools; the application set has no 「法規の適合は未評価」 (nor the height
// tables' 「法規適合は未評価」), the kept set keeps it (the aside is the application set's only), and 「接道は未評価」 stays on
// the application set wherever the kept set has it (docs/406 その 9).
TEST_P(Persona5Examples, ThePapersOfBothSetsSayNoAiWordsAndTheApplicationNoAsides) {
  doc::Modeler m;
  example(m, GetParam());
  const Leaks leaks(m);
  ASSERT_GT(leaks.tools.size(), 100u);
  std::string found;
  bool keptAside = false, keptRoad = false, submittedRoad = false;
  for (const char* purpose : {"submit", "keep"}) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.cache = doc::sharedDrawingSetCache();  // lane perf4: as the app makes it (the views the two sets share made once)
    const auto set = doc::drawingSet(m.document(), spec);
    ASSERT_TRUE(set) << set.error();
    const bool submit = std::string(purpose) == "submit";
    const auto look = [&](const std::string& where, const std::string& text) {
      if (const auto why = aiWords(text, leaks); !why.empty()) found += std::string(purpose) + " " + where + "：" + why + "\n";
      const bool aside = text.find("法規の適合は未評価") != std::string::npos || text.find("法規適合は未評価") != std::string::npos;
      if (submit && aside) found += std::string(purpose) + " " + where + "：the aside: " + text.substr(0, 300) + "\n";
      if (!submit && aside) keptAside = true;
      if (text.find("接道は未評価") != std::string::npos) (submit ? submittedRoad : keptRoad) = true;
    };
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      for (const auto& item : set->sheets[i].items) look(set->names[i], item.text);
      for (const auto& n : set->sheets[i].notes) look(set->names[i] + "（注）", n);
      // Lane plainelev1: the words the elevations and the sections no longer print are kept with the sheet (check_drawing_set tells them).
      if (!submit)
        for (const auto& n : set->sheets[i].asideNotes)
          keptAside |= n.find("法規の適合は未評価") != std::string::npos || n.find("法規適合は未評価") != std::string::npos;
    }
    for (const auto& n : set->notes) look("組の注", n);
  }
  EXPECT_TRUE(found.empty()) << found;
  EXPECT_TRUE(keptAside) << "the kept set keeps 「法規の適合は未評価」";
  if (keptRoad) EXPECT_TRUE(submittedRoad) << "「接道は未評価」 stays on the application set";
}

INSTANTIATE_TEST_SUITE_P(Persona5, Persona5Examples, testing::Values("g", "h"));

// C-4: 例題H's 容積率 is the 延べ面積 the papers write (the storeys as written, added: 122.13 m²) over the site as written, by the
// papers' rule (小数第3位を切り上げ): 74.77 %, on the 表紙, the 計画概要 and the 面積の表 of both sets and on the 工程's rows; never
// the figure from the unrounded total cut once (74.78 %).
TEST(Persona5Ratio, TheFloorAreaRatioIsTheWrittenTotalOverTheWrittenSite) {
  doc::Modeler m;
  example(m, "h");
  const doc::Document& d = m.document();
  const doc::AreaTable areas = doc::areaTable(d);
  ASSERT_TRUE(areas.ratioKnown);
  ASSERT_LT(std::abs(areas.ratioTotal - areas.legalTotal), 1.0) << "例題H leaves nothing out of the 容積率";
  ASSERT_TRUE(d.settings().siteBoundary);
  const auto site = d.siteBoundaryGeometry(d.settings().siteBoundary->outline);
  ASSERT_TRUE(site);
  const double written = doc::permitTotalFloorArea(d, areas);
  const std::string right = doc::permitRatioText(doc::permitRatioPercent(d, written * 1e6, site->areaMm2));
  const std::string wrong = doc::permitRatioText(doc::permitRatioPercent(d, areas.ratioTotal, site->areaMm2));
  ASSERT_NE(right, wrong) << "例題H is the house where the two differ (cutcheck C-4: 74.77 / 74.78)";
  std::string found;
  int rightOnes = 0;
  for (const char* purpose : {"submit", "keep"}) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.cache = doc::sharedDrawingSetCache();  // lane perf4: as the app makes it (the views the two sets share made once)
    const auto set = doc::drawingSet(d, spec);
    ASSERT_TRUE(set) << set.error();
    for (std::size_t i = 0; i < set->sheets.size(); ++i)
      for (const auto& item : set->sheets[i].items) {
        if (item.text.find(wrong) != std::string::npos) found += std::string(purpose) + " " + set->names[i] + "：" + item.text + "\n";
        if (item.text.find(right) != std::string::npos) ++rightOnes;
      }
  }
  for (int stage = 1; stage <= 12; ++stage)
    for (const doc::PermitCheck& c : doc::permitChecks(d, stage)) {
      const std::string plan = std::to_string(stage) + " " + c.item + "：" + c.details;
      if (c.details.find(wrong) != std::string::npos) found += "工程 " + plan.substr(0, 400) + "\n";
    }
  EXPECT_TRUE(found.empty()) << "the 容積率 " << wrong << " (not " << right << ") on:\n" << found;
  EXPECT_GE(rightOnes, 6) << right << " on the 表紙, the 計画概要 and the 面積の表 of the two sets";
}
