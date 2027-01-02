#pragma once
// Lane route1 (docs/lanes/structurecalc.md): the entry of the allowable-stress calculation (許容応力度計算). Which way of showing the
// structure safe a timber house needs (建築基準法 第20条第1項, 施行令 第36条・第81条), step by step with the articles; which
// 仕様規定 a calculation takes away (each only by its own ただし書), which stay, and what the app's checks say of each. The
// size is the one structureRoute (OtherLaws.h) reads. An entry, never a verdict that the house complies: what the person has
// not given stays 未評価, and a rule is taken away only when every condition of its article is answered.

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace sbr::doc {

class Document;

// What the judgement reads. Pure values: the boundaries are tested without a model.
struct RouteFacts {
  std::optional<double> storeys;  // 地階を除く階数
  std::optional<double> heightM;  // 高さ（令第2条第1項第六号）
  std::optional<double> areaM2;   // 延べ面積（令第2条第1項第四号。自動車車庫なども入る：外せるのは法第52条の時だけ）
  double areaAtLeastM2 = 0;       // the storeys read, when the whole is not known
  int basements = 0;
  std::string storeysFrom, heightFrom, areaFrom;
  std::string method;  // timber_frame / other / "" (other_laws scope)
  std::string use;     // detached / other / ""
  std::string hazard;  // none / sediment / disaster / both / ""
  std::string otherStructure = {};  // the 計画概要's 構造 when it names more than 木造軸組 (鉄骨造、木造一部鉄筋コンクリート造 ...)
};

struct RouteStep {
  std::string question, value, limit;
  std::string answer;  // 当てはまる / 当てはまらない / 未入力 / 要確認
  std::string basis;
};

struct RouteJudgement {
  std::string scope;      // 対象 / 対象外 / 未評価 / 要確認
  std::string clause;     // 法第20条第1項: 第一号 / 第二号 / 第三号 / 第四号 ("" when not known)
  bool atLeast = false;   // a value not known could make it a severer one
  std::string method;     // spec_rules / allowable_stress / allowable_stress_plus / lateral_capacity / time_history / ""
  std::string methodLabel, basis;
  std::string reason;     // the whole of it, in one or two sentences
  std::string article6;   // 法第6条第1項 の号 by the size ("" not known)
  std::vector<RouteStep> steps;
  std::vector<std::string> missing;
};
RouteJudgement judgeStructuralRoute(const RouteFacts& facts);

// The calculation the person means to do, and the answers a rule's ただし書 asks for (the person's, from the calculation:
// nothing here is worked out by the app). Yes / no / not answered.
struct RouteInputs {
  // "" 決めていない / none 仕様規定だけ / allowable_stress 令第82条各号・第82条の4 / notice_1899 ＋層間変形角・偏心率 /
  // article46_2 令第46条第2項第一号（材料・柱脚＋1899号）
  std::string calc;
  std::optional<bool> stress, joints, column, foundation, drift, eccentricityMeasure, clt, timber, base;
  std::optional<double> eccentricity, wallShare, wallCapacity;
  std::string source;
  bool empty() const;
};
struct RouteInputField {
  std::string key, label, hint;
  bool number = false;
  std::string unit;
};
const std::vector<RouteInputField>& routeInputFields();
const std::vector<std::pair<std::string, std::string>>& routeCalcs();  // value -> label
std::optional<bool> routeAnswer(const RouteInputs& in, const std::string& key);     // a yes / no field
std::optional<double> routeNumber(const RouteInputs& in, const std::string& key);  // a number field
RouteInputs routeInputsFromJson(const std::string& json);
// A patch over the record ({key: value | null}); an error in words, or "" with `merged`.
std::string mergeRouteInputs(const std::string& recordJson, const std::string& patchJson, std::string* merged);

struct RouteCondition {
  std::string text;
  std::string state;  // 合う / 合わない / 未確認
};
struct RouteRule {
  std::string key, article, title, what;
  std::string group;     // waivable_by_allowable_stress / waivable_by_notice_1899 / remains
  std::string withCalc;  // 外せる / 残る (許容応力度計算, 令第82条)
  std::string with1899;  // 外せる / 条件つきで外せる / 残る (＋1899号)
  std::string now;       // 外れる（入力どおり）/ 残る / 残る（外す条件が未確認）/ 残る（外す条件に合わない）/ 当てはまらない / 当てはまるか未確認
  bool waived = false;
  std::string basis;     // the ただし書 that takes it away, or why it stays
  std::vector<RouteCondition> conditions;
};
std::vector<RouteRule> structuralRouteRules(const RouteFacts& facts, const RouteInputs& inputs);
std::string routeGroupLabel(const std::string& group);

// What the app's checks say of one rule, in their own words.
struct RouteAnswer {
  std::string source;  // permit_checks 工程 7 / check_frame BRC-01 / ...
  std::string state, text;
};
struct RouteRuleAnswers {
  std::string key;
  std::string state;  // 規定外・要確認あり / 未入力・未評価あり / 点検の範囲では外れなし（参考）/ 入力済み（中身は照らしていない）/ 参考 / 点検なし（人が確かめる）
  std::vector<RouteAnswer> answers;
};
std::vector<RouteRuleAnswers> structuralRouteAnswers(const Document& document);

RouteFacts routeFacts(const Document& document);
RouteInputs routeInputs(const Document& document);
extern const char* const kStructuralRouteKey;  // in the other_laws record of the project outline
std::string structuralRouteJson(const Document& document);
// What a calculation adds (令第82条各号, 令第82条の4, 1899号), and what this list leaves out.
const std::vector<std::pair<std::string, std::string>>& routeAddedChecks();
const std::vector<std::string>& routeNotes();
extern const char* const kStructuralRouteCitation;

}  // namespace sbr::doc
