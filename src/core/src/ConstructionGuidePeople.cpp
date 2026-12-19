// Lane persona1b (docs/lanes/persona1b.md, the persona check F-04): the help's 「木造の手引き」 for people. The help showed the
// AI's guide as it is: the kinds' ids (blocking・eave_beam), the records' places (docs/lanes/nobori2.md, レーン posts、docs/453
// D-16), the owner's answers with their dates and the AI's tool names (set_construction_overrides, generate_frame の
// sections.hip_rafter). Here the same tables with the roles' names, the sections' names, the notes less those words, and
// none of the AI's instructions (they stay in guideMarkdown, which the AI reads).

#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionGuide.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;

std::string text(const json& v) { return v.is_string() ? v.get<std::string>() : v.dump(); }
std::string cell(const std::string& s) {
  std::string out;
  for (char c : s) out += c == '|' ? std::string("\\|") : c == '\n' || c == '\r' ? std::string(" ") : std::string(1, c);
  return out;
}

// Words for the makers, not the users: a record's place, a lane, the owner's answer, an id like D-16, a tool or key.
bool makersWords(const std::string& s) {
  static const std::regex words(R"(docs/|レーン|オーナー|まとめ役|\b[A-Z]{1,3}-\d|[a-z]+_[a-z_]+|[a-z]+\.[a-z_]+|\bgenerate_|\bset_)");
  return std::regex_search(s, words);
}

// Splits `s` at the top level (not inside （…）) after each of the separators.
std::vector<std::string> split(const std::string& s, const std::vector<std::string>& separators) {
  std::vector<std::string> out;
  std::string part;
  int depth = 0;
  for (std::size_t i = 0; i < s.size();) {
    if (s.compare(i, 3, "（") == 0) ++depth;
    if (s.compare(i, 3, "）") == 0 && depth > 0) --depth;
    bool cut = false;
    if (depth == 0)
      for (const std::string& sep : separators)
        if (s.compare(i, sep.size(), sep) == 0) {
          part += sep;
          i += sep.size();
          out.push_back(part);
          part.clear();
          cut = true;
          break;
        }
    if (cut) continue;
    // One UTF-8 character.
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    part += s.substr(i, n);
    i += n;
  }
  if (!part.empty()) out.push_back(part);
  return out;
}

std::string cleaned(const std::string& note);

// The contents of each top-level （…）: its clauses with makers' words left out; the brackets go when nothing is left.
std::string cleanBrackets(const std::string& s) {
  std::string out;
  for (std::size_t i = 0; i < s.size();) {
    if (s.compare(i, 3, "（") != 0) {
      const unsigned char c = static_cast<unsigned char>(s[i]);
      const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
      out += s.substr(i, n);
      i += n;
      continue;
    }
    int depth = 0;
    std::size_t j = i;
    for (; j < s.size();) {
      if (s.compare(j, 3, "（") == 0) ++depth;
      if (s.compare(j, 3, "）") == 0 && --depth == 0) break;
      const unsigned char c = static_cast<unsigned char>(s[j]);
      j += c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    }
    if (j >= s.size()) {  // not closed: as it is
      out += s.substr(i);
      break;
    }
    const std::string inside = s.substr(i + 3, j - i - 3);
    std::string kept;
    for (std::string clause : split(inside, {"、", "。"})) {
      const std::string body = cleanBrackets(clause);
      if (makersWords(body)) continue;
      kept += body;
    }
    while (kept.size() >= 3 && (kept.compare(kept.size() - 3, 3, "、") == 0 || kept.compare(kept.size() - 3, 3, "。") == 0))
      kept.erase(kept.size() - 3);
    if (!kept.empty()) out += "（" + kept + "）";
    i = j + 3;
  }
  return out;
}

std::string cleaned(const std::string& note) {
  std::string out;
  for (const std::string& sentence : split(note, {"。"})) {
    const std::string body = cleanBrackets(sentence);
    if (makersWords(body)) continue;  // a sentence that tells the AI how (変える入口：generate_frame の…)
    out += body;
  }
  return out;
}

}  // namespace

std::string guideMarkdownForPeople(const std::string& system, const std::string& overrides) {
  const json data = json::parse(guideData(system, overrides));
  const auto& sections = data.at("sections").at("entries");
  const auto sectionName = [&](const std::string& id) {
    if (!sections.contains(id)) return id;
    const json& s = sections.at(id);
    std::string name = text(s.at("name"));
    if (s.value("kind", std::string()) == "rectangle") name += "（" + text(s.at("width")) + "×" + text(s.at("depth")) + "）";
    if (s.value("kind", std::string()) == "sheet") name += "（厚 " + text(s.at("thickness")) + "）";
    return name;
  };
  std::ostringstream out;
  out << "# " << text(data.at("title")) << "\n\n" << cleaned(text(data.at("notice"))) << "\n\n";
  if (data.contains("overrides")) out << "このプロジェクトで値を上書きしています。以下は上書き後の値です。\n\n";

  out << "## 部材の役割と、初めの断面（目安・mm）\n\n";
  out << "架構を作る時に使う断面です。スパン・荷重から決めた物ではありません（断面の確かめは別に要ります）。\n\n";
  out << "| 役割 | 初めの断面 | 選べる断面 | 備考 |\n|---|---|---|---|\n";
  for (const auto& [id, r] : data.at("roles").at("entries").items()) {
    std::string choices;
    for (const auto& s : r.at("sections")) choices += (choices.empty() ? "" : "、") + sectionName(s.get<std::string>());
    out << "| " << cell(text(r.at("name"))) << " | " << cell(sectionName(r.at("default_section").get<std::string>())) << " | "
        << cell(choices) << " | " << cell(cleaned(text(r.at("note")))) << " |\n";
  }

  out << "\n## 断面の一覧（目安・mm）\n\n| 名称 | 幅 | せい | 厚み | 材料 |\n|---|---|---|---|---|\n";
  for (const auto& [id, s] : sections.items())
    out << "| " << cell(text(s.at("name"))) << " | " << text(s.value("width", json("—"))) << " | " << text(s.value("depth", json("—")))
        << " | " << text(s.value("thickness", json("—"))) << " | " << cell(text(s.at("material_class"))) << " |\n";

  out << "\n## 初めの値（高さ・勾配など）\n\n| 項目 | 初めの値 | 単位 | 備考 |\n|---|---|---|---|\n";
  for (const auto& [id, p] : data.at("presets").at("entries").items()) {
    std::string value = text(p.at("value")), unit = text(p.at("unit"));
    if (unit == "formula") {  // a sum of other values: said in words
      value = "ほかの値から計算";
      unit.clear();
    }
    out << "| " << cell(text(p.at("name"))) << " | " << cell(value) << " | " << cell(unit) << " | " << cell(cleaned(text(p.at("note"))))
        << " |\n";
  }

  out << "\n## 架構のチェック（木造 › 架構チェック）\n\n"
         "判定は 満たす・満たさない・未評価・対象外。形の確かめで、接合の耐力・構造の安全は評価しません。\n\n";
  for (const auto& [id, rule] : data.at("checks").at("entries").items())
    out << "- **" << id << " " << cell(text(rule.at("name"))) << "**：" << cell(cleaned(text(rule.at("scope")))) << "\n";

  out << "\n## 壁量計算の表\n\n";
  const auto& wall = data.at("wall_tables");
  out << "根拠：" << cell(text(wall.at("basis"))) << "／施行：" << cell(text(wall.at("effective_from"))) << "／表の確認日："
      << cell(text(wall.at("checked_on"))) << "\n\n";
  for (const auto& note : wall.at("notes")) out << "- " << cell(cleaned(text(note))) << "\n";
  out << "\n| 壁の仕様 | 壁倍率 | 条件 |\n|---|---|---|\n";
  for (const auto& [id, spec] : wall.at("entries").items())
    out << "| " << cell(text(spec.at("name"))) << " | " << cell(text(spec.at("ratio"))) << " | " << cell(cleaned(text(spec.at("conditions"))))
        << " |\n";
  return out.str();
}

}  // namespace sbr::construction
