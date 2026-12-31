// Lane permitread2 (docs/lanes/permitread2.md): the rows of the 基礎・地盤説明書 the 規則 asks for by name and the sheet did not have
// (第1条の3 表二（一）: 「支持地盤の種別及び位置」「基礎の底部に作用する荷重の数値及びその算出方法」「木ぐい及び常水面の位置」; 表二（十七）, the 指定建築材料 of
// 法第37条: the kind, the part and 「品質が適合する日本産業規格又は日本農林規格及び当該規格に適合することを証する事項」). The load is the contact pressure's
// (GroundStress.h), said 未入力 with what is missing when the weights are not given: nothing is put in for them.
#include <set>
#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/PileSheets.h"

namespace sbr::doc {

namespace {
// The concrete and the bars of the foundation: the standard they meet is read from the words given with the bars (配筋の「鉄筋の種類」
// and 「資料」: a phrase that begins with JIS, up to 「、」「。」「）」 or the end), never put in from the grade's name.
std::string standardIn(const std::string& words, const std::string& number) {
  const std::size_t at = words.find(number);
  if (at == std::string::npos) return {};
  std::size_t to = words.size();
  for (const char* stop : {"、", "。", "）", ")", "・", ";", "；"}) to = std::min(to, words.find(stop, at));
  return words.substr(at, to - at);
}

void addDesignatedMaterialRows(const Document& document, std::vector<FoundationRow>& rows) {
  const std::string part = "指定建築材料（法第37条）", exempt = "特例により添付不要（令第10条第3号・第4号）";
  const bool notAttached = attachmentExemption(document).state == "適用";
  std::set<std::string> said;  // docs/lanes/codereview18.md: every foundation's bars; the same words once
  for (const Object& o : document.objects()) {
    const auto stored = o.attributes.find("foundation_plan");
    if (stored == o.attributes.end()) continue;
    const auto manifest = nlohmann::json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || !manifest.at("inputs").is_object()) continue;
    const auto bars = manifest.at("inputs").value("rebar", nlohmann::json());
    if (!bars.is_object() || bars.empty()) continue;  // (the sheet says already that the bars are not given)
    const std::string grade = bars.value("grade", std::string()), source = bars.value("source", std::string());
    const auto row = [&](const std::string& material, const std::string& standard, const char* example) {
      if (!said.insert(material + "|" + standard).second) return;
      const std::string where = said.insert("*" + material).second ? "基礎の" : "基礎（" + o.name + "）の";
      const std::string missing = notAttached ? exempt : std::string("適合する日本産業規格 未入力（基礎の配筋の「資料」に書く。例「") + example + "」）";
      rows.push_back({part, where + material, standard.empty() ? missing : "適合する規格 " + standard,
                      "規則第1条の3 表二（十七）：種別・使う部分・適合する JIS と、それを証する事項",
                      !standard.empty() ? "入力済み" : notAttached ? "対象外" : "未入力"});
    };
    row("コンクリート", standardIn(source, "JIS A"), "JIS A 5308");
    const std::string bar = standardIn(grade, "JIS G");
    row("鉄筋" + (grade.empty() ? std::string() : " " + grade), bar.empty() ? standardIn(source, "JIS G") : bar,
        "JIS G 3112");
  }
}
}  // namespace

void addFoundationLoadRows(const Document& document, FoundationGroundStudy& study) {
  if (!study.hasFoundation) return;
  std::vector<FoundationRow> added;
  // 「支持地盤の種別及び位置」: the depth is read in the soil's words (「砂質地盤（GL－0.5 m）」); a soil alone is the kind without the place.
  if (const std::string& soil = study.ground.soil; !soil.empty()) {
    const bool deep = soil.find("GL") != std::string::npos || soil.find("ＧＬ") != std::string::npos || soil.find("深さ") != std::string::npos ||
                      soil.find("以深") != std::string::npos;
    added.push_back({"地盤", "支持地盤の位置", deep ? soil : std::string("未入力（土質・地盤の種類の欄に深さを添える。例「砂質地盤（GL－0.5 m）」）"), "",
                     deep ? "" : "未入力"});
  }
  const auto report = nlohmann::json::parse(groundStressReport(document), nullptr, false);
  if (report.is_object())
    for (const auto& r : report.value("rows", nlohmann::json::array())) {
      if (r.value("part", std::string()) != "接地圧" || r.value("item", std::string()).rfind("全体の平均", 0) != 0) continue;
      const std::string term = r.value("item", std::string()).find("短期") != std::string::npos ? "短期" : "長期";
      added.push_back({"地盤", "基礎の底部に作用する荷重の数値・算出方法（" + term + "）", r.value("value", std::string()), r.value("basis", std::string()),
                       r.value("state", std::string())});
    }
  if (pilePlans(document).empty())
    added.push_back({"地盤", "木ぐい・常水面の位置", "モデルに基礎ぐいの計画なし（木ぐいなし。常水面の位置は木ぐいを使う時に書く）", "", "対象外"});
  const auto after = std::find_if(study.rows.begin(), study.rows.end(), [](const FoundationRow& r) { return r.part != "地盤"; });
  study.rows.insert(after, added.begin(), added.end());
  addDesignatedMaterialRows(document, study.rows);
}

}  // namespace sbr::doc
