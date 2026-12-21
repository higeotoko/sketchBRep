#pragma once
// Lane otherlaw1 (docs/lanes/otherlaw1.md): the applications and notices outside the permit that the designer keeps (one
// checklist: needed / applied / obtained / none, the document's number and date), the ones that are 建築基準関係規定
// (建築基準法施行令 第9条) marked, and the scope of the app's checks (新築・一戸建ての住宅・木造軸組: anything else is
// 「判定の範囲外」, never a pass). A record the person keeps: the app never judges whether an application is needed or was
// granted. The law's words were read on e-Gov (law API v2, 2026-12-21; revisions in the lane's notes).

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

// One row of the checklist.
struct OtherLawItem {
  std::string key;    // water, sewer, septic, fill, development, river_basin, farmland, road, road_use, recycle, asbestos,
                      // buried, felling, other
  std::string name;   // what is applied for or notified (「給水装置工事の申込み」)
  std::string basis;  // the law's article (「水道法 第16条」)
  bool standardRelated = false;  // 建築基準関係規定 (施行令 第9条): checked by the permit; unanswered keeps the set 未完
  std::string item9;  // the item of 令第9条 (「第七号」), empty when not one
  std::string hint;   // when it applies, in the law's words (short)
};
const std::vector<OtherLawItem>& otherLawItems();
// status value -> label: needed 要（未申請）, applied 申請・届出済み, obtained 許可・受理済み, none 該当なし.
const std::vector<std::pair<std::string, std::string>>& otherLawStatuses();
std::string otherLawStatusLabel(const std::string& status);

// One question of the scope. `outlineKey`: the answer is the project outline's own field (工事種別・区域区分), written there;
// otherwise it is kept in the record (key other_laws, "scope").
struct ScopeQuestion {
  std::string key, label, outlineKey;
  std::vector<std::pair<std::string, std::string>> choices;  // value -> label (the outline field's own for outlineKey)
  std::string hint;
};
const std::vector<ScopeQuestion>& scopeQuestions();

struct OtherLawsState {
  struct Row {
    OtherLawItem item;
    std::string status, doc, date, note;  // as given ("" status: not answered)
    bool answered() const { return !status.empty(); }
    std::string text() const;  // 「申請・届出済み　第12号　2027-01-10」, 「未入力」 when not answered
  };
  std::vector<Row> rows;
  struct Scope {
    std::string key, label;
    std::string value, valueLabel;  // the answer ("" none)
    std::string from;               // where the answer came from: 回答 / 計画概要の主要用途 / 計画概要の構造 ...
    // 範囲内 / 判定の範囲外 / 未回答 / 記録が要る (another permission first: 都市計画法・農地法) / 入力どおり (recorded, not judged)
    std::string state;
    std::string basis;  // why (the law's article for 判定の範囲外 and 記録が要る)
  };
  std::vector<Scope> scope;
  std::string verdict;  // 範囲内 / 判定の範囲外 / 未回答
  std::vector<std::string> unansweredStandard;  // names of the 建築基準関係規定 rows not answered
};
OtherLawsState otherLaws(const Document& document);
// The JSON object kept in the project outline (key other_laws): {"apps": {key: {status, doc, date, note}}, "scope": {key: value}}.
extern const char* const kOtherLawsKey;
// A patch over the record (`patch`: {"apps": {key: {status, doc, date, note} | null}, "scope": {key: value}}; "" or null
// takes an answer away). Fills `record` (the new record, JSON text) and `outline` (outline fields to set: work_kind,
// city_planning). An error names what is wrong (unknown key, status, too long).
std::string mergeOtherLaws(const Document& document, const std::string& patchJson, std::string* record,
                           std::map<std::string, std::string>* outline);
// The table 「その他の申請・届出」 of the application and kept sets (after the 計画概要): every 建築基準関係規定 row
// (「未入力」 when not answered: the set stays 未完) and every other row answered, except 該当なし. Columns: 申請・届出,
// 状態 (as given: 状態・書類の番号・日付・注), 根拠 (short), 区分 (建築基準関係規定（令第9条第七号） / その他).
draw::Table otherLawsTable(const Document& document);
// The sources read (e-Gov, the revisions), one line.
extern const char* const kOtherLawsCitation;

}  // namespace sbr::doc
