#pragma once
// Lane otherlaw1 (docs/lanes/otherlaw1.md): the applications and notices outside the permit that the designer keeps (one
// checklist: needed / applied / obtained / none, the document's number and date), the ones that are 建築基準関係規定
// (建築基準法施行令 第9条) marked, and the scope of the app's checks (新築・一戸建ての住宅・木造軸組: anything else is
// 「判定の範囲外」, never a pass). A record the person keeps: the app never judges whether an application is needed or was
// granted. The law's words were read on e-Gov (law API v2, 2026-12-21; revisions in the lane's notes).

#include <map>
#include <optional>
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

// Lane otherlaw2 (docs/lanes/otherlaw2.md): how the structure is shown safe. The ONE value the structure checks read
// (permit_checks stage 7 and the 横架材 rows of stage 8, the sheets' 照合・判定 columns of 壁量・四分割・N値・柱の小径・
// 横架材, check_structure): with any route but WallQuantity, or a building that needs an allowable-stress calculation
// (建築基準法 第20条第1項第二号・第三号), they show 「参考」 only, never OK or NG.
enum class StructureRoute {
  WallQuantity,         // 壁量の道: the app's comparisons (壁量・四分割・N値・柱の小径・横架材) as they are
  CalculationAttached,  // 構造計算書: a structural calculation attached (its record), printed as entered, never judged
  AppAllowableStress,   // アプリの許容応力度計算: not offered yet — a later lane adds it here (and its own rows)
};
struct StructureCalculationRecord {  // as the person entered it from the engineer's book (never typed by the app)
  std::string title, by, date;       // 構造計算書の名前・番号 / 作成者（構造設計者・登録）/ 日付
  bool given() const { return !title.empty() && !by.empty(); }
};
struct StructureRouteState {
  StructureRoute route = StructureRoute::WallQuantity;
  bool needsCalculation = false;  // 法第20条第1項第二号・第三号（木造）
  std::string clause;             // 「第二号」/「第三号」 (empty: neither)
  std::string reasons;            // 「地上 3 階」「延べ面積 312.40 m²」「高さ 16.40 m」 (what makes it so)
  std::string measured;           // the figures read (storeys, area, height) and where from, for the reader
  std::optional<double> storeys, heightM;  // lane route1: the same figures as numbers (地階を除く階数, m)
  std::string storeysFrom, heightFrom;
  StructureCalculationRecord calculation;
  bool reference() const { return route != StructureRoute::WallQuantity || needsCalculation; }
  std::string routeKey() const;   // wall_quantity / calculation_attached / app_allowable_stress
  std::string rowState() const;   // 判定の範囲外 / 構造計算書による（入力どおり） / "" (the app's own)
  std::string cellWord() const;   // the sheets' 照合 cells: 参考（範囲外）/ 参考（構造計算書） / ""
  std::string sentence() const;   // the whole of it, with 法第20条 (empty for the app's own)
};
StructureRouteState structureRoute(const Document& document);
// A structure table (壁量計算表・四分割・柱頭柱脚金物算定表・横架材の検討表・柱の小径) as the route says: its 照合・判定 cells
// (columns 「照合」「判定」「令43条1項」「令43条6項…」) say cellWord, and the sentence is its first note. Nothing when the
// route is the app's own.
void structureTableAsReference(draw::Table& table, const StructureRouteState& route);
// The JSON object kept in the project outline (key other_laws): {"apps": {key: {status, doc, date, note}}, "scope": {key: value}}.
extern const char* const kOtherLawsKey;
// A patch over the record (`patch`: {"apps": {key: {status, doc, date, note} | null}, "scope": {key: value},
// "structure_calc": {title, by, date} | null (lane otherlaw2)}; "" or null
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
