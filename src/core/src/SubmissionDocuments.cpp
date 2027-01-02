// Lane mcpgap1 (docs/lanes/mcpgap1.md): the papers to hand in, for the window and for permit_intake_review.
#include "sbr/doc/SubmissionDocuments.h"

#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Schedules.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <regex>
#include <tuple>

namespace sbr::doc {
namespace {

struct Requirement {
  std::string name;
  std::string files;     // patterns of the names
  std::string drawings;
  std::string notes;
  bool conditional = false;
  bool feeWorksheet = false;
};

std::vector<Requirement> requirements() {
  return {
    {"確認申請書", "確認申請書", {}, "Word様式の第二号様式"},
    {"建築計画概要書", "建築計画概要書", {}, "Word様式の第三号様式"},
    {"意匠・設備受付チェックシート", "(意匠.*設備|設備.*意匠).*チェック", {},
     "市の書式（三号物件以外）"},
    {"構造受付チェックシート", "構造.*チェック", {}, "市の書式。構造の申請ルートを確認"},
    {"確認申請手数料算定表", "手数料.*算定", {},
     "確認申請書 第三面11欄イの申請部分と照合。金額・加算は市の手数料表で確認", false, true},
    {"建築協定等手続状況届出書", "建築協定.*(届出|手続)", {}, "市の書式。協定等の該当状況を記入"},
    {"図面一式", "図面一式|確認申請図", {}, "一式のファイル候補。個別図の有無は内容と照合"},
    {"付近見取図", "付近見取図", "付近見取図", "地図・敷地の位置を確認"},
    {"配置図", "配置図", "^配置図", "道路・境界・地盤面を確認"},
    {"各階平面図", "平面図", "平面図$", "申請する各階がそろっているか確認"},
    {"立面図", "立面図", "立面図$", "高さ・地盤を各面で照合"},
    {"断面図", "断面図", "断面図$", "高さ・地盤・道路を各図と照合"},
    {"求積図", "求積図|面積計算", "求積図", "敷地・建築面積・各階の床面積を確認"},
    {"構造図・構造計算書", "伏図|軸組図|接合部|耐力壁|構造計算|壁量", "耐力壁配置図|壁量", "申請ルートに応じて必要図書を確認"},
    {"使用建築材料・機械換気の図書", "使用建築材料|機械換気|換気設備", "換気|仕上げ",
     "市の書式、仕上げ・換気設備の図書を確認"},
    {"省エネの根拠図書・適判書類", "省エネ|断熱|設計内容説明|適合判定", "省エネ|断熱",
     "仕様基準・性能基準、適判の要否を確認", true},
    {"適判・消防・その他の添付書類", "適合性判定|消防同意|許可|認定|委任状", {},
     "構造適判、消防同意、委任状、許可・認定などは案件に応じて確認", true},
  };
}

std::vector<std::string> matches(const std::vector<std::string>& names, const std::string& pattern) {
  std::vector<std::string> found;
  if (pattern.empty()) return found;
  const std::regex wanted(pattern);
  for (const auto& name : names)
    if (std::regex_search(name, wanted)) found.push_back(name);
  return found;
}

std::string grouped(int yen) {
  std::string s = std::to_string(yen);
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return s;
}

// The fee worksheet's cell and what is behind it.
std::pair<std::string, std::string> feeCell(const Document& document, bool wholeFloorForFee) {
  const auto outline = projectOutline(document);
  const auto kind = outline.find("work_kind");
  if (kind == outline.end() || kind->second != "new") return {"工事種別・申請部分を確認", {}};
  if (!wholeFloorForFee) return {"単一棟の申請範囲を確認", {}};
  const auto fee = intakeReview(document, nullptr, {}, true).fee;
  const bool noRegion = fee.state == "地域データ無し（未確認）";
  std::string detail;
  if (noRegion) detail = "敷地の地域に手数料のデータがありません。地名地番を入れるか、計画概要の「地域のデータ」で地域を選びます";
  if (fee.known) detail = fee.bracket + "（" + fee.state + "）。" + fee.note;
  const auto area = areaTable(document);
  if (!applicationFloorAreaKnown(area)) return {"床面積の根拠を確認", detail};
  char m2[40];
  std::snprintf(m2, sizeof m2, "%.2f ㎡", permitTotalFloorArea(document, area));
  const std::string part = std::string("申請部分 ") + m2;
  if (noRegion) return {part + "・手数料は地域データ無し（未確認）", detail};
  if (!fee.known || fee.state != "候補") return {part + "（候補）", detail};
  return {part + "・手数料 " + grouped(fee.fee) + "円（候補）", detail};
}

}  // namespace

std::vector<SubmissionRow> submissionRows(const Document& document, const std::optional<std::vector<std::string>>& sheets,
                                          const std::string& sheetsError, const std::optional<std::vector<std::string>>& files,
                                          bool wholeFloorForFee) {
  auto items = requirements();
  // Lane district2: the district's papers (届出書・緑化率の適合証明・形態意匠の認定) when the site is inside and asks for them.
  for (const auto& s : districtSubmissions(document))
    items.push_back({s.name, s.files, s.drawings, s.notes + (s.url.empty() ? std::string() : " " + s.url), true});
  std::vector<SubmissionRow> rows;
  for (const auto& item : items) {
    SubmissionRow row;
    row.name = item.name;
    row.note = item.notes;
    row.conditional = item.conditional;
    if (sheets) row.sheets = matches(*sheets, item.drawings);
    if (files) row.files = matches(*files, item.files);
    if (item.feeWorksheet) {
      std::tie(row.model, row.modelDetail) = feeCell(document, wholeFloorForFee);
    } else if (item.drawings.empty()) {
      row.model = "提出ファイルで確認";
    } else if (!sheetsError.empty()) {
      row.model = "図面一式を確認できません";
      row.modelDetail = sheetsError;
    } else if (!sheets) {
      row.model = "未照合";
    } else {
      row.model = row.sheets.empty() ? "該当図面なし" : std::to_string(row.sheets.size()) + "枚の候補";
    }
    row.delivery = !files ? "未照合"
                   : row.files.empty() ? (item.conditional ? "該当時に確認" : "候補ファイルなし")
                                       : std::to_string(row.files.size()) + "件の候補";
    rows.push_back(std::move(row));
  }
  return rows;
}

std::optional<std::vector<std::string>> submissionFiles(const std::string& folder) {
  std::error_code error;
  std::filesystem::directory_iterator it(std::filesystem::u8path(folder), error);
  if (error) return std::nullopt;
  std::vector<std::string> names;
  for (; !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
    std::error_code kind;
    if (!it->is_regular_file(kind) || kind) continue;
    std::string ending = it->path().extension().u8string();
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ending == ".pdf" || ending == ".docx" || ending == ".xlsx" || ending == ".doc" || ending == ".xls")
      names.push_back(it->path().filename().u8string());
  }
  if (error) return std::nullopt;  // docs/lanes/codereview18.md: the folder read halfway is not the folder
  std::sort(names.begin(), names.end());
  return names;
}

}  // namespace sbr::doc
