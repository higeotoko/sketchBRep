// Lane route1 (docs/lanes/structurecalc.md). See StructuralRoute.h. The law's words were read on e-Gov (law API v2) and the notices on
// MLIT's site on 2026-12-24; the sources are in kStructuralRouteCitation and the lane's notes.
#include "sbr/doc/StructuralRoute.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/OtherLaws.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr double kEps = 1e-9;

std::string fixed(double v, int digits) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
// A value just over a limit must not be shown as the limit itself (300.004 m² is over 300): more digits then.
std::string beside(double v, double limit, int digits) {
  for (int d = digits; d < 7; ++d)
    if (std::fabs(v - limit) <= kEps || fixed(v, d) != fixed(limit, d)) return fixed(v, d);
  return fixed(v, 7);
}
std::string joined(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const auto& x : v) out += (out.empty() ? "" : sep) + x;
  return out;
}
}  // namespace

const char* const kStructuralRouteKey = "structural_route";
const char* const kStructuralRouteCitation =
    "建築基準法 第6条・第20条（325AC0000000201、2026-11-24 施行版）、建築基準法施行令 第36条・第36条の2・第37条〜第49条・第80条の3・"
    "第81条・第82条〜第82条の6（325CO0000000338、2026-11-24 施行版）：e-Gov 法令 API v2。昭56建告1100号 第一〜第六（令6国交告447号・"
    "令7国交告215号・令7国交告976号）、昭62建告1898号・1899号、平12建告1347号・1349号・1459号・1460号、平28国交告691号（令5国交告229号・"
    "令6国交告964号）、平19国交告593号：国土交通省。2026-12-24 に読んだ。";

RouteJudgement judgeStructuralRoute(const RouteFacts& f) {
  RouteJudgement j;
  std::vector<std::string> over[4];  // [1]〜[3]: the reasons of 第一号〜第三号
  bool unknown[4] = {};              // [k]: a value 第k号 asks for is not known
  // The area read so far is enough to be over, never enough to be under.
  const std::optional<double> area = f.areaM2 ? f.areaM2 : f.areaAtLeastM2 > 300.0 + kEps ? std::optional<double>(f.areaAtLeastM2) : std::nullopt;

  const auto size = [&](int clause, const char* question, const std::optional<double>& value, double limit, bool orMore, int digits,
                        const std::string& unit, const std::string& from, const std::string& basis) {
    RouteStep s;
    s.question = question;
    s.limit = fixed(limit, 0) + unit + (orMore ? "以上" : " を超える");
    s.basis = basis;
    if (!value) {
      s.value = s.answer = "未入力";
      unknown[clause] = true;
    } else {
      const bool yes = orMore ? *value >= limit - kEps : *value > limit + kEps;
      s.value = beside(*value, limit, digits) + unit + (from.empty() ? "" : "（" + from + "）");
      s.answer = yes ? "当てはまる" : "当てはまらない";
      if (yes) over[clause].push_back(std::string(question) + " " + beside(*value, limit, digits) + unit);
    }
    j.steps.push_back(std::move(s));
  };
  const auto answered = [&](const char* question, const std::string& value, const char* good, const char* goodLabel, const char* otherLabel,
                            const char* basis) {
    j.steps.push_back({question, value.empty() ? "未入力" : value == good ? goodLabel : otherLabel, std::string(goodLabel) + "か",
                       value.empty() ? "未入力" : value == good ? "当てはまる" : "当てはまらない", basis});
  };
  answered("構造・工法", f.method, "timber_frame", "木造軸組工法", "それ以外", "令第40条（第3章第3節 木造の適用の範囲）。枠組壁工法などは令第80条の2の告示");
  answered("用途", f.use, "detached", "一戸建ての住宅", "それ以外",
           "木造の法第20条の号は用途では変わらない（階数・高さ・延べ面積で決まる）。用途はアプリの照合の範囲と法第6条第1項第一号");
  size(1, "高さ", f.heightM, 60, false, 2, " m", f.heightFrom, "法第20条第1項第一号");
  size(2, "地階を除く階数", f.storeys, 4, true, 0, " 階", f.storeysFrom, "法第20条第1項第二号（木造）");
  size(2, "高さ", f.heightM, 16, false, 2, " m", f.heightFrom, "法第20条第1項第二号（木造）");
  size(3, "地階を除く階数", f.storeys, 3, true, 0, " 階", f.storeysFrom, "法第20条第1項第三号（木造）");
  size(3, "延べ面積", area, 300, false, 2, " m²", f.areaFrom, "法第20条第1項第三号（木造）");
  j.steps.push_back({"地階", f.basements > 0 ? "あり（" + std::to_string(f.basements) + " 階）" : "なし", "地階があるか",
                     f.basements > 0 ? "要確認" : "当てはまらない",
                     "鉄筋コンクリート造の地階と木造の併用は、令第36条の2第四号・第五号（平19国交告593号 第六号）で第二号になる場合がある"});

  if (!f.storeys) j.missing.push_back("地階を除く階数（計画概要の地上階数か、モデルの階のレベル）");
  if (!f.heightM) j.missing.push_back("高さ（計画概要の最高の高さか、地盤面のレベルとモデル）");
  if (!f.areaM2) j.missing.push_back("延べ面積（各階の床面積：壁で閉じない階があると読めない）");
  if (f.method.empty()) j.missing.push_back("構造・工法の答え（その他の申請・届出と照合の範囲）");
  if (f.use.empty()) j.missing.push_back("主要用途の答え（同じ窓か計画概要）");
  // structaudit2: 混構造 and the like: 法第20条 and 令第36条の2 (平19国交告593号) sort them otherwise, and the chapters after this are of 木造軸組 only.
  if (!f.otherStructure.empty() && f.method != "other")
    j.missing.push_back("構造の確かめ（計画概要の構造が「" + f.otherStructure + "」で、構造・工法の答えの木造軸組工法だけではない。ほかの構造の部分があれば、号の分け方も計算も変わる。令第36条の2・平19国交告593号）");

  int clause = 0;
  for (int k = 1; k <= 3 && !clause; ++k)
    if (!over[k].empty()) clause = k;
  const bool sizeKnown = f.storeys && f.heightM && f.areaM2;
  if (!clause && sizeKnown) clause = 4;
  for (int k = 1; k < clause && clause < 4; ++k) j.atLeast |= unknown[k];
  static const char* const kClause[] = {"", "第一号", "第二号", "第三号", "第四号"};
  j.clause = kClause[clause];
  const std::string why = clause >= 1 && clause <= 3 ? joined(over[clause], "・") : std::string();

  switch (clause) {
    case 1:
      j.method = "time_history";
      j.methodLabel = "時刻歴応答解析などの構造計算と国土交通大臣の認定";
      j.basis = "法第20条第1項第一号・令第36条第1項・令第81条第1項";
      break;
    case 2:
      if (f.heightM && *f.heightM > 31.0 + kEps) {
        j.method = "lateral_capacity";
        j.methodLabel = "保有水平耐力計算か限界耐力計算（許容応力度計算より上）";
        j.basis = "法第20条第1項第二号・令第36条第2項・令第81条第2項第一号";
      } else {
        j.method = "allowable_stress_plus";
        j.methodLabel = "許容応力度等計算（層間変形角・剛性率・偏心率まで）か、それより上の計算";
        j.basis = "法第20条第1項第二号・令第36条第2項・令第81条第2項第二号・令第82条の6";
      }
      break;
    case 3:
      j.method = "allowable_stress";
      j.methodLabel = "許容応力度計算（令第82条各号と令第82条の4）が要る";
      j.basis = "法第20条第1項第三号・令第36条第3項・令第81条第3項";
      break;
    case 4:
      j.method = "spec_rules";
      j.methodLabel = "仕様規定だけでよい（許容応力度計算は任意）";
      j.basis = "法第20条第1項第四号イ・令第36条第3項（計算をする時は第四号ロ → 第三号イ → 令第81条第3項）";
      break;
    default: break;
  }

  std::vector<std::string> outside;
  if (clause >= 1 && clause <= 3) outside.push_back("規模が法第20条第1項" + j.clause + "（" + why + "）で、" + j.methodLabel);
  if (f.method == "other") outside.push_back("木造軸組工法ではない（仕様規定の一覧は令第3章第3節の軸組の物）");
  if (f.use == "other") outside.push_back("一戸建ての住宅ではない（アプリの照合の範囲の外）");
  if (!outside.empty()) {
    j.scope = "対象外";
    j.reason = "対象外：" + joined(outside, "。") + "。";
    if (clause == 3 && f.storeys && *f.storeys >= 3 - kEps && f.heightM && *f.heightM > 13.0 + kEps)
      j.reason += "3 階で高さ 13 m を超え 16 m 以下なので、壁量充足率比か剛性率 0.6 以上の確認も要る（昭56建告1100号 第五）。";
    if (j.atLeast) j.reason += "足りない値（" + joined(j.missing, "、") + "）によっては、もっと上の号になる。";
  } else if (!j.missing.empty()) {
    j.scope = "未評価";
    j.reason = "未評価：足りない物は " + joined(j.missing, "、") + "。" +
               (clause == 4 ? "規模だけなら法第20条第1項第四号（" + j.methodLabel + "）。" : "");
  } else if (f.basements > 0) {
    j.scope = "要確認";
    j.reason = "要確認：規模は法第20条第1項第四号だが、地階がある。地階が鉄筋コンクリート造なら木造との併用で、令第36条の2第四号・第五号"
               "（平19国交告593号 第六号）に当たるかを構造設計者が確かめる。";
  } else {
    j.scope = "対象";
    j.reason = "法第20条第1項第四号：" + j.methodLabel + "。地上 " + fixed(*f.storeys, 0) + " 階・高さ " + beside(*f.heightM, 16, 2) + " m・延べ面積 " +
               beside(*f.areaM2, 300, 2) + " m² は、どれも第三号・第二号の境目の内。";
  }

  // 法第6条第1項: 階数 there has no 「地階を除く」.
  const bool special = f.use == "other";
  const std::string first = special ? "（用途が別表第一（い）欄の特殊建築物でその床面積が 200 m² を超えるなら第一号）" : "";
  if ((f.storeys && *f.storeys + f.basements >= 2 - kEps) || (f.areaM2 && *f.areaM2 > 200.0 + kEps) || f.areaAtLeastM2 > 200.0 + kEps)
    j.article6 = "第二号" + first;
  else if (f.storeys && f.areaM2)
    j.article6 = "第三号" + first;
  return j;
}

// ---- the person's answers -------------------------------------------------------------------------------------------------

bool RouteInputs::empty() const {
  return calc.empty() && !stress && !joints && !column && !foundation && !drift && !eccentricityMeasure && !clt && !timber && !base &&
         !eccentricity && !wallShare && !wallCapacity && source.empty();
}
const std::vector<std::pair<std::string, std::string>>& routeCalcs() {
  static const std::vector<std::pair<std::string, std::string>> c = {
      {"none", "仕様規定だけ（計算をしない）"},
      {"allowable_stress", "許容応力度計算（令第82条各号・第82条の4）"},
      {"notice_1899", "許容応力度計算＋層間変形角・偏心率（昭62建告1899号）"},
      {"article46_2", "令第46条第2項第一号（集成材等の材料・柱脚の緊結＋1899号）"}};
  return c;
}
const std::vector<RouteInputField>& routeInputFields() {
  static const std::vector<RouteInputField> f = {
      {"stress", "許容応力度を全部の部材で確かめた", "令第82条各号（1899号 第一号）", false, ""},
      {"joints", "継手・仕口も確かめた", "令第82条第一号〜第三号：平12建告1460号のただし書", false, ""},
      {"column", "柱の座屈を確かめた", "平12建告1349号 第二の計算", false, ""},
      {"foundation", "基礎を構造計算で確かめた", "平12建告1347号 第二：令第82条第一号〜第三号の計算と、沈下・変形の確認", false, ""},
      {"drift", "層間変形角を確かめた", "令第82条の2：1/200 以内（損傷のおそれが無ければ 1/120）。または Co 0.3 以上の地震力で許容応力度を確かめた（1899号 第二号）",
       false, ""},
      {"eccentricity", "偏心率の最大（各階・各方向）", "令第82条の6第二号ロの式。0.15 以下（1899号 第三号）、0.3 以下（1100号 第四）", true, ""},
      {"eccentricity_measure", "偏心率 0.15 超の割増しの計算をした", "1899号 第三号ただし書のイ（Fe で割増し）かロ（ねじれを考える）。偏心率 0.3 以下の時だけ", false, ""},
      {"wall_share", "壁・筋かいが負担する水平力の比の最小", "地震力、各階・各方向：0.8 以上（1100号 第六）", true, ""},
      {"wall_capacity", "耐力壁の短期許容せん断耐力の最大", "13.72 kN/m 以下（1100号 第六）", true, "kN/m"},
      {"clt", "CLT パネル工法を使う", "水平力と鉛直力を負担する壁に直交集成板のパネルを使う工法は、1100号 第六の外", false, ""},
      {"timber", "柱・横架材が昭62建告1898号の材料", "令第46条第2項第一号イ（集成材・JAS 製材など）", false, ""},
      {"base", "柱脚が基礎か、布基礎に緊結した土台に緊結", "令第46条第2項第一号ロ", false, ""}};
  return f;
}
namespace {
std::optional<bool>* boolOf(RouteInputs& in, const std::string& key) {
  if (key == "stress") return &in.stress;
  if (key == "joints") return &in.joints;
  if (key == "column") return &in.column;
  if (key == "foundation") return &in.foundation;
  if (key == "drift") return &in.drift;
  if (key == "eccentricity_measure") return &in.eccentricityMeasure;
  if (key == "clt") return &in.clt;
  if (key == "timber") return &in.timber;
  if (key == "base") return &in.base;
  return nullptr;
}
std::optional<double>* numberOf(RouteInputs& in, const std::string& key) {
  if (key == "eccentricity") return &in.eccentricity;
  if (key == "wall_share") return &in.wallShare;
  if (key == "wall_capacity") return &in.wallCapacity;
  return nullptr;
}
}  // namespace
std::optional<bool> routeAnswer(const RouteInputs& in, const std::string& key) {
  RouteInputs copy = in;
  const auto* p = boolOf(copy, key);
  return p ? *p : std::nullopt;
}
std::optional<double> routeNumber(const RouteInputs& in, const std::string& key) {
  RouteInputs copy = in;
  const auto* p = numberOf(copy, key);
  return p ? *p : std::nullopt;
}
RouteInputs routeInputsFromJson(const std::string& text) {
  RouteInputs in;
  const json r = json::parse(text, nullptr, false);
  if (!r.is_object()) return in;
  for (const auto& [key, v] : r.items()) {
    if (key == "calc" && v.is_string()) in.calc = v.get<std::string>();
    else if (key == "source" && v.is_string()) in.source = v.get<std::string>();
    else if (auto* b = boolOf(in, key); b && v.is_boolean()) *b = v.get<bool>();
    else if (auto* n = numberOf(in, key); n && v.is_number()) *n = v.get<double>();
  }
  return in;
}
std::string mergeRouteInputs(const std::string& recordJson, const std::string& patchJson, std::string* merged) {
  json record = json::parse(recordJson, nullptr, false);
  if (!record.is_object()) record = json::object();
  const json patch = json::parse(patchJson, nullptr, false);
  if (patch.is_null()) {  // the whole of it taken away
    *merged = "{}";
    return {};
  }
  if (!patch.is_object()) return "構造の確かめ方の入力は {項目: 値} です";
  for (const auto& [key, v] : patch.items()) {
    RouteInputs probe;
    const bool isBool = boolOf(probe, key), isNumber = numberOf(probe, key);
    if (!isBool && !isNumber && key != "calc" && key != "source") return "構造の確かめ方の入力に " + key + " はありません";
    if (v.is_null() || (v.is_string() && v.get<std::string>().empty())) {
      record.erase(key);
      continue;
    }
    if (isBool) {
      if (!v.is_boolean()) return key + " は true か false です（わからない時は null）";
    } else if (isNumber) {
      const double top = key == "wall_share" ? 1.0 : key == "eccentricity" ? 10.0 : 1000.0;
      if (!v.is_number() || !std::isfinite(v.get<double>()) || v.get<double>() < 0 || v.get<double>() > top)
        return key + " は 0 以上 " + fixed(top, 0) + " 以下の数です";
    } else {
      if (!v.is_string()) return key + " は字で入れます";
      const std::string s = v.get<std::string>();
      if (key == "calc" && std::none_of(routeCalcs().begin(), routeCalcs().end(), [&](const auto& c) { return c.first == s; }))
        return "calc は none・allowable_stress・notice_1899・article46_2 のどれかです";
      if (s.size() > 300 || s.find('\n') != std::string::npos || s.find('\r') != std::string::npos) return key + " は1行、100 字までです";
    }
    record[key] = v;
  }
  *merged = record.dump();
  return {};
}

// ---- the rules ------------------------------------------------------------------------------------------------------------

namespace {
const char* const kMet = "合う";
const char* const kUnmet = "合わない";
const char* const kOpen = "未確認";
RouteCondition yes(const std::string& text, const std::optional<bool>& v, bool want = true) {
  return {text, !v ? kOpen : *v == want ? kMet : kUnmet};
}
bool all(const std::vector<RouteCondition>& c, const char* state) {
  return std::all_of(c.begin(), c.end(), [&](const auto& x) { return x.state == state; });
}
bool any(const std::vector<RouteCondition>& c, const char* state) {
  return std::any_of(c.begin(), c.end(), [&](const auto& x) { return x.state == state; });
}
// 昭62建告1899号 第一号〜第三号.
std::vector<RouteCondition> notice1899(const RouteInputs& in) {
  std::vector<RouteCondition> c = {yes("許容応力度（令第82条各号：1899号 第一号）", in.stress), yes("層間変形角（1899号 第二号）", in.drift)};
  std::string state = kOpen, value = in.eccentricity ? "、入力 " + beside(*in.eccentricity, *in.eccentricity > 0.2 ? 0.3 : 0.15, 2) : "";
  if (in.eccentricity) {
    if (*in.eccentricity <= 0.15 + kEps) state = kMet;
    else if (*in.eccentricity <= 0.3 + kEps) state = !in.eccentricityMeasure ? kOpen : *in.eccentricityMeasure ? kMet : kUnmet;
    else state = kUnmet;  // only ハ (保有水平耐力) then: outside this list
  }
  c.push_back({"偏心率 0.15 以下、または 0.3 以下で割増しの計算（1899号 第三号" + value + "）", state});
  return c;
}
}  // namespace

std::string routeGroupLabel(const std::string& group) {
  return group == "waivable_by_allowable_stress" ? "許容応力度計算で外せる"
         : group == "waivable_by_notice_1899"    ? "＋層間変形角・偏心率（1899号）で外せる"
                                                 : "計算をしても残る";
}

std::vector<RouteRule> structuralRouteRules(const RouteFacts& f, const RouteInputs& in) {
  std::vector<RouteRule> out;
  const bool calculates = in.calc == "allowable_stress" || in.calc == "notice_1899" || in.calc == "article46_2";
  const bool with1899 = in.calc == "notice_1899" || in.calc == "article46_2";
  const std::string kDurable = "耐久性等関係規定（令第36条第1項）：どの構造計算をしても残る";
  const std::string kNoProviso = "構造計算で外すただし書が無い（令第36条第3項）";

  const auto stays = [&](const char* key, const char* article, const char* title, const char* what, const std::string& basis) -> RouteRule& {
    RouteRule r;
    r.key = key, r.article = article, r.title = title, r.what = what, r.basis = basis;
    r.group = "remains";
    r.withCalc = r.with1899 = r.now = "残る";
    out.push_back(std::move(r));
    return out.back();
  };
  // `open`: the calculation the ただし書 asks for is the one the person does.
  const auto waivable = [&](const char* group, const char* key, const char* article, const char* title, const char* what, const std::string& basis,
                            bool open, std::vector<RouteCondition> conditions) -> RouteRule& {
    RouteRule& r = stays(key, article, title, what, basis);
    r.group = group;
    const bool first = r.group == "waivable_by_allowable_stress";
    r.withCalc = first ? "外せる" : "残る";
    r.with1899 = "外せる";
    r.conditions = std::move(conditions);
    if (open) {
      r.waived = !r.conditions.empty() && all(r.conditions, kMet);
      r.now = r.waived ? "外れる（入力どおり）" : any(r.conditions, kUnmet) ? "残る（外す条件に合わない）" : "残る（外す条件が未確認）";
    }
    return r;
  };
  const char* const kFirst = "waivable_by_allowable_stress";
  const char* const kSecond = "waivable_by_notice_1899";

  waivable(kFirst, "foundation_form", "令第38条第2項・第3項", "基礎の構造方法",
           "異なる構造方法の基礎を併用しない。地盤の許容応力度に合う形式で、立上り・底盤・根入れ・配筋を告示の仕様にする（平12建告1347号 第一）",
           "令第38条第4項：平12建告1347号 第二の構造計算（令第82条第一号〜第三号の計算と、沈下・変形の確認）で確かめた時は適用しない", calculates,
           {yes("基礎の構造計算（1347号 第二）", in.foundation)});
  waivable(kFirst, "column_size", "令第43条第1項", "柱の小径", "横架材の間の垂直距離に対する割合以上にする（平12建告1349号 第一の式）",
           "平12建告1349号 第一のただし書：第二の構造計算（柱の圧縮の応力度と座屈の許容応力度）で確かめた時を除く", calculates,
           {yes("柱の座屈の計算（1349号 第二）", in.column)});
  waivable(kFirst, "joint_form", "令第47条第1項（平12建告1460号）", "継手・仕口の告示の仕様",
           "筋かいの端部の金物、柱頭・柱脚の仕口（表一・表二か N 値計算）、その他の継手・仕口を告示の仕様にする",
           "平12建告1460号のただし書：令第82条第一号〜第三号の構造計算で確かめた時を除く。存在応力を伝える緊結（令第47条）は残る（下の行）", calculates,
           {yes("継手・仕口の計算（令第82条第一号〜第三号）", in.joints)});

  waivable(kSecond, "floor_bracing", "令第46条第3項", "床組・小屋ばり組の打付け、小屋組の振れ止め",
           "火打ち材か、板材の打付けなどの告示の仕様（平28国交告691号）にし、小屋組に振れ止めを設ける",
           "令第46条第3項ただし書：昭62建告1899号の構造計算で確かめた時を除く（水平構面も計算で確かめる）", with1899, notice1899(in));

  // 昭56建告1100号 第六 (令7国交告215号 で第五から移った), or 令第46条第2項第一号.
  const bool article46 = in.calc == "article46_2";
  std::vector<RouteCondition> second = notice1899(in), sixth = second;
  second.push_back(yes("柱・横架材の材料（令第46条第2項第一号イ、昭62建告1898号）", in.timber));
  second.push_back(yes("柱脚の緊結（令第46条第2項第一号ロ）", in.base));
  sixth.push_back({"地階を除く階数 3 以下", !f.storeys ? kOpen : *f.storeys <= 3 + kEps ? kMet : kUnmet});
  sixth.push_back({"壁・筋かいが負担する水平力の比 0.8 以上" + (in.wallShare ? "（入力 " + beside(*in.wallShare, 0.8, 2) + "）" : std::string()),
                   !in.wallShare ? kOpen : *in.wallShare >= 0.8 - kEps ? kMet : kUnmet});
  sixth.push_back({"耐力壁の短期許容せん断耐力 13.72 kN/m 以下" + (in.wallCapacity ? "（入力 " + beside(*in.wallCapacity, 13.72, 2) + "）" : std::string()),
                   !in.wallCapacity ? kOpen : *in.wallCapacity <= 13.72 + kEps ? kMet : kUnmet});
  sixth.push_back(yes("CLT パネル工法ではない", in.clt, false));
  const std::vector<RouteCondition>& wall = article46 ? second : sixth;
  waivable(kSecond, "wall_quantity", "令第46条第4項（昭56建告1100号 第二・第三）", "壁量", "地震と風の必要壁量より、軸組の長さ×倍率の合計を大きくする",
           "昭56建告1100号 第六：1899号の計算で確かめ、壁・筋かいの負担が 0.8 以上などの時は第二〜第四によらないことができる。"
           "令第82条の計算だけでは外れない。別の道：令第46条第2項第一号（材料・柱脚・1899号）",
           with1899, wall)
      .with1899 = "条件つきで外せる";
  {
    RouteRule& r = waivable(kSecond, "wall_balance", "令第46条第4項（昭56建告1100号 第四）", "壁の釣合い（四分割法）", "両端 1/4 の壁量充足率と壁率比 0.5 以上",
                            "壁量と同じ（1100号 第六か令第46条第2項第一号）。それとは別に、偏心率が各階・各方向とも 0.3 以下と計算で確かめた時も除く"
                            "（第四のただし書、令第82条の6第二号ロ）",
                            with1899, wall);
    r.with1899 = "条件つきで外せる";
    if (!r.waived && in.eccentricity && *in.eccentricity <= 0.3 + kEps) {
      r.conditions = {{"偏心率 0.3 以下（1100号 第四のただし書、入力 " + beside(*in.eccentricity, 0.3, 2) + "）", kMet}};
      r.waived = true;
      r.now = "外れる（入力どおり）";
    }
  }

  // ---- what stays
  stays("principle", "令第36条の3", "構造設計の原則", "柱・はり・床・壁を有効に配置し、水平力に釣合い良く耐え、剛性と靱性を持たせる", kDurable);
  stays("durable_parts", "令第37条", "構造部材の耐久", "腐食・腐朽・摩損のおそれのある所に、しにくい材料か防ぐ措置をする", kDurable);
  stays("foundation_basic", "令第38条第1項", "基礎の基本", "荷重を安全に地盤へ伝え、沈下・変形に対して安全にする", kDurable);
  stays("piles", "令第38条第5項・第6項", "基礎ぐい", "打撃などで設けるくいは、その力にも安全にする。木ぐいは常水面下（平家建の木造を除く）", kDurable + "。くいを使う時だけ");
  stays("cladding", "令第39条第1項・第2項", "屋根ふき材・外装材", "風圧・地震で脱落しない。告示の構造方法で留める（昭46建告109号）",
        "第1項は耐久性等関係規定、第2項は外すただし書が無い。計算をする時は、風圧の計算（令第82条の4）が足される");
  stays("ceiling", "令第39条第3項・第4項", "特定天井", "大臣が定める天井がある時の構造方法", "外すただし書が無い。特定天井がある時だけ");
  stays("timber_quality", "令第41条", "木材の品質", "節・腐れ・繊維の傾斜・丸身などによる耐力上の欠点が無い", kDurable);
  stays("sill", "令第42条", "土台と基礎", "最下階の柱の下に土台を設け、土台を基礎に緊結する",
        kNoProviso + "。第1項ただし書は、柱を基礎に緊結した時やだぼ継ぎ（平28国交告690号）など、納まりで決まる");
  {
    RouteRule& r = stays("column_135", "令第43条第2項", "3 階建ての 1 階の柱 13.5 cm", "地階を除く階数が 2 を超える建物の 1 階の柱",
                         "ただし書：緊結し、平12建告1349号 第二の計算で確かめた時を除く。2 階建てまでは当てはまらない");
    if (!f.storeys) r.now = "当てはまるか未確認";
    else if (*f.storeys <= 2 + kEps) r.now = r.withCalc = r.with1899 = "当てはまらない";
  }
  stays("column_notch", "令第43条第4項", "柱の欠き取り", "所要断面積の 1/3 以上を欠き取る所を補強する", kNoProviso);
  {
    RouteRule& r = stays("through_column", "令第43条第5項", "隅柱の通し柱", "階数 2 以上の隅柱は通し柱か、接合部を同等以上に補強",
                         "ただし書は接合部の補強だけ（構造計算の免除ではない）。階数には地階も入る");
    if (!f.storeys) r.now = "当てはまるか未確認";
    else if (*f.storeys + f.basements < 2 - kEps) r.now = r.withCalc = r.with1899 = "当てはまらない";
  }
  stays("slenderness", "令第43条第6項", "柱の有効細長比", "150 以下にする", kNoProviso);
  stays("beam_notch", "令第44条", "横架材の欠込み", "中央部付近の下側に、耐力上支障のある欠込みをしない", kNoProviso);
  stays("brace", "令第45条", "筋かい", "引張り 1.5×9 cm（鉄筋 9 mm）、圧縮 3×9 cm 以上。両端を柱と横架材に緊結し、欠込みをしない（たすき掛けは補強）", kNoProviso);
  // 令第46条第2項 takes 第1項 away, and with it the 軸組 of 第4項.
  const auto frame = [&](const char* key, const char* article, const char* title, const char* what, const std::string& basis) {
    RouteRule& r = stays(key, article, title, what, basis);
    if (!article46) return;
    r.conditions = second;
    r.waived = all(second, kMet);
    r.now = r.waived ? "外れる（入力どおり）" : any(second, kUnmet) ? "残る（外す条件に合わない）" : "残る（外す条件が未確認）";
  };
  frame("wall_layout", "令第46条第1項", "軸組の配置", "各階の張り間・桁行の両方向に、壁か筋かいの軸組を釣合い良く置く",
        "許容応力度計算や 1100号 第六では外れない。令第46条第2項第一号の道だけで外れる");
  frame("wall_form", "令第46条第4項（昭56建告1100号 第一）", "軸組の構造方法", "壁・筋かいを告示か大臣認定の仕様で作る",
        "1100号 第六が外すのは第二〜第四だけ。階数 2 以上か延べ 50 m² を超える時に当てはまる。令第46条第2項第一号の道では外れる");
  if (f.storeys && f.areaM2 && *f.storeys + f.basements < 2 - kEps && *f.areaM2 <= 50.0 + kEps)
    for (RouteRule& r : out)
      if (r.key == "wall_quantity" || r.key == "wall_balance" || r.key == "wall_form") {
        r.now = "当てはまらない";
        r.waived = false;
        r.basis = "階数 1・延べ 50 m² 以下なので、令第46条第4項は当てはまらない（第1項の配置は残る）";
      }
  stays("joint_basic", "令第47条", "継手・仕口の緊結", "存在応力を伝えるように緊結し、局部応力に添木で備え、ボルトに合う座金を使う",
        "外れるのは 1460号の仕様だけ。計算した力に耐える金物で緊結することは残る");
  stays("decay", "令第49条", "防腐・防蟻", "腐りやすい外壁の下地に防水紙、地面から 1 m 以内の柱・筋かい・土台に防腐（要れば防蟻）の措置", kDurable);
  {
    RouteRule& r = stays("landslide", "令第80条の3", "土砂災害特別警戒区域の外壁など", "区域内の居室のある建物の外壁・構造耐力上主要な部分を衝撃に耐える構造にする",
                         "外すただし書は門・塀で遮る時だけ");
    if (f.hazard.empty()) r.now = "当てはまるか未確認";
    else if (f.hazard != "sediment" && f.hazard != "both") r.now = r.withCalc = r.with1899 = "当てはまらない";
  }
  return out;
}

const std::vector<std::pair<std::string, std::string>>& routeAddedChecks() {
  static const std::vector<std::pair<std::string, std::string>> a = {
      {"令第82条第一号〜第三号", "固定・積載・積雪・風・地震の力で、部材・接合部の応力度が長期・短期の許容応力度を超えない"},
      {"令第82条第四号（平12建告1459号）", "床ばりなどのたわみで使用上の支障が起こらない"},
      {"令第82条の4", "屋根ふき材・外装材・屋外に面する帳壁の風圧の計算"},
      {"昭62建告1899号 第二号・第三号", "層間変形角と偏心率（壁量・四分割法や床組の仕様を外す時）"}};
  return a;
}
const std::vector<std::string>& routeNotes() {
  static const std::vector<std::string> n = {
      "どの確かめ方が要るかの入口で、適合の判定ではありません。「外れる（入力どおり）」は人の答えをそのまま使い、アプリは計算の中身を確かめていません。",
      "仕様規定は、法第20条の計算をするだけでは外れません。それぞれの条文のただし書の計算をした物だけが外れます（令第36条第3項）。",
      "茶室・あずまや、延べ 10 m² 以内の物置・納屋は木造の規定（令第40条〜第49条）の外です（令第40条ただし書）。この一覧では外していません。",
      "エキスパンションジョイントなど力を伝えない接し方の部分は、別の建築物として判定します（法第20条第2項・令第36条の4）。モデル 1 つを 1 棟として見ています。",
      "基礎の鉄筋コンクリートの規定（令第3章第6節）と条例は、この一覧に入れていません。"};
  return n;
}

// ---- the model ------------------------------------------------------------------------------------------------------------

RouteFacts routeFacts(const Document& document) {
  RouteFacts f;
  const StructureRouteState route = structureRoute(document);
  if (route.storeys && *route.storeys >= 1) f.storeys = route.storeys, f.storeysFrom = route.storeysFrom;
  if (route.heightM && *route.heightM > 0) f.heightM = route.heightM, f.heightFrom = route.heightFrom;
  const AreaTable areas = areaTable(document);
  f.areaAtLeastM2 = areas.legalTotal / 1e6;
  if (applicationFloorAreaKnown(areas)) f.areaM2 = f.areaAtLeastM2;
  f.areaFrom = f.areaM2 ? "面積の表" : "面積の表、読めた階だけ";
  const auto outline = projectOutline(document);
  if (const auto it = outline.find("form_building_below"); it != outline.end()) f.basements = std::max(0, std::atoi(it->second.c_str()));
  if (const auto it = outline.find("structure"); it != outline.end())
    for (const char* word : {"鉄骨", "鉄筋", "コンクリート", "ブロック", "組積", "石造", "混構造", "枠組", "2×4", "2x4", "ツーバイ", "CLT", "RC", "ＲＣ", "S造", "Ｓ造"})
      if (it->second.find(word) != std::string::npos) f.otherStructure = it->second;
  int marked = 0;
  for (const FloorLevel& l : document.settings().levels) marked += l.basement == "yes";
  f.basements = std::max(f.basements, marked);
  for (const auto& s : otherLaws(document).scope) {
    if (s.key == "method") f.method = s.value;
    if (s.key == "use") f.use = s.value;
    if (s.key == "hazard") f.hazard = s.value;
  }
  return f;
}

RouteInputs routeInputs(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains(kOtherLawsKey) || !all.at(kOtherLawsKey).is_object()) return {};
  return routeInputsFromJson(all.at(kOtherLawsKey).value(kStructuralRouteKey, json::object()).dump());
}

std::vector<RouteRuleAnswers> structuralRouteAnswers(const Document& document) {
  const std::vector<PermitCheck> walls = permitChecks(document, 7), foundation = permitChecks(document, 8);
  const FoundationGroundStudy ground = foundationGroundStudy(document);
  const StructuralSpecs specs = structuralSpecsOf(document);
  const draw::Table specTable = structuralSpecTable(document);
  json frame = json::object();
  std::string frameError;
  if (const auto made = construction::checkFrame(
          document, json{{"rules", {"BRC-01", "BRC-02", "TMB-03", "NOB-03", "NOB-04", "NOB-05", "SWAY-01"}}}.dump()))
    frame = json::parse(*made, nullptr, false);
  else
    frameError = made.error();

  std::vector<RouteRuleAnswers> out;
  const auto rule = [&](const char* key) { out.push_back({key, "", {}}); };
  const auto answer = [&](const std::string& source, const std::string& state, const std::string& text) {
    out.back().answers.push_back({source, state, text});
  };
  const auto permit = [&](const std::vector<PermitCheck>& rows, int stage, const std::function<bool(const std::string&)>& wanted) {
    for (const PermitCheck& r : rows)
      if (wanted(r.item)) answer("permit_checks 工程 " + std::to_string(stage), r.state, r.item + "：" + r.details.substr(0, r.details.find('\n')));
  };
  const auto has = [](const char* word) {
    return [word](const std::string& item) { return item.find(word) != std::string::npos; };
  };
  const auto ends = [](const std::string& word) {
    return [word](const std::string& item) { return item.size() >= word.size() && item.compare(item.size() - word.size(), word.size(), word) == 0; };
  };
  const auto frameRule = [&](const char* id, const char* name) {
    int pass = 0, fail = 0, open = 0;
    std::string first;
    const json rows = frame.is_object() ? frame.value("results", json::array()) : json::array();
    for (const auto& r : rows) {
      if (r.value("rule", std::string()) != id) continue;
      const std::string s = r.value("status", std::string());
      pass += s == "pass", fail += s == "fail", open += s == "not_evaluated";
      if (s == "fail" && fail == 1) first = r.value("message", std::string());
      if (s == "not_evaluated" && first.empty()) first = r.value("message", std::string());
    }
    if (pass + fail + open == 0) return;
    answer(std::string("check_frame ") + id, fail ? "要確認" : open ? "未評価" : "形は合っている",
           std::string(name) + "：合う " + std::to_string(pass) + "・合わない " + std::to_string(fail) + "・未評価 " + std::to_string(open) +
               (first.empty() ? "" : "。" + first));
  };
  const auto spec = [&](const char* item) {
    for (const auto& r : specTable.rows)
      if (r.size() > 3 && r[0].find(item) != std::string::npos) answer("構造詳細図（仕様）", r[3], r[0] + "：" + r[1]);
  };
  const auto given = [&](const char* item, const std::string& value) {
    answer("構造の仕様の入力", value.empty() ? "未入力" : "入力済み", std::string(item) + "：" + (value.empty() ? "未入力" : value));
  };

  rule("foundation_form");
  for (const FoundationRow& r : ground.rows)
    if (!r.result.empty() && r.result != "対象外" && r.result != "該当なし") answer("基礎・地盤の照合", r.result, r.part + " " + r.item + "：" + r.value);
  permit(foundation, 8, has("基礎の立上り"));
  for (const char* state : {"入力済み", "要確認", "未入力"})  // the plans' own rows (check_foundation)
    for (const PermitCheck& r : foundation)
      if (r.state == state && (r.details.find("土台から作った基礎") != std::string::npos || r.details.find("基礎を作り直します") != std::string::npos ||
                               r.details.find("手で直されています") != std::string::npos || r.item == "基礎"))
        answer("check_foundation", r.state, r.item + "：" + r.details.substr(0, r.details.find('\n')));
  rule("column_size");
  permit(walls, 7, has("柱の小径（令第43条第1項）"));
  rule("joint_form");
  permit(walls, 7, has("柱頭・柱脚の接合"));
  frameRule("NOB-05", "登り梁の端の緊結");
  rule("floor_bracing");
  given("床組・小屋ばり組・小屋組の振れ止め", specs.floorBracing);
  frameRule("SWAY-01", "小屋組の振れ止め");
  frameRule("NOB-03", "登り梁の屋根の火打ち");
  frameRule("NOB-04", "登り梁の振れ止め");
  rule("wall_quantity");
  permit(walls, 7, ends("の壁量"));
  permit(walls, 7, has("壁量の入力"));
  rule("wall_balance");
  permit(walls, 7, ends("の四分割"));
  rule("principle");
  rule("durable_parts");
  rule("foundation_basic");
  permit(foundation, 8, has("土台・柱の支え"));
  for (const FoundationRow& r : ground.rows)
    if (r.item == "長期許容応力度" || r.item == "沈下の検討") answer("基礎・地盤の照合", r.result.empty() ? "入力済み" : r.result, r.item + "：" + r.value);
  rule("piles");
  for (const FoundationRow& r : ground.rows)
    if (r.part.find("基礎ぐい") != std::string::npos && !r.result.empty()) answer("foundation_piles", r.result, r.part + " " + r.item + "：" + r.value);
  rule("cladding");
  spec("屋根ふき材");
  rule("ceiling");
  rule("timber_quality");
  rule("sill");
  permit(foundation, 8, has("土台・柱の支え"));
  rule("column_135");
  permit(walls, 7, has("令第43条第2項"));
  rule("column_notch");
  permit(walls, 7, has("柱の欠き取り"));
  given("柱の欠き取り", specs.columnNotch);
  rule("through_column");
  spec("隅柱の通し柱");
  frameRule("TMB-03", "通し柱が一本材か");
  rule("slenderness");
  spec("柱の有効細長比");
  rule("beam_notch");
  given("横架材の欠き込み", specs.beamNotch);
  rule("brace");
  frameRule("BRC-01", "筋かいの端の柱と横架材");
  frameRule("BRC-02", "筋かいの端の高さ");
  given("筋かいの欠き込み", specs.braceNotch);
  rule("wall_layout");
  permit(walls, 7, ends("の四分割"));
  rule("wall_form");
  spec("軸組等の構造方法");
  rule("joint_basic");
  spec("継手又は仕口の構造方法");
  rule("decay");
  spec("軸組が腐りやすい構造");
  spec("防腐又は防蟻");
  rule("landslide");

  if (!frameError.empty())
    for (auto& r : out)
      if (r.key == "brace" || r.key == "through_column" || r.key == "floor_bracing") r.answers.push_back({"check_frame", "未評価", frameError});
  // The worst of the checks' own words.
  static const std::vector<std::string> kBad = {"規定外", "参考値を外れる", "要確認"};
  static const std::vector<std::string> kReference = {"参考", "判定の範囲外", "構造計算書による（入力どおり）"};
  static const std::vector<std::string> kGood = {"参考値内", "規定内", "形の上で支えあり", "形は合っている", "計算値"};
  const auto in = [](const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); };
  for (auto& r : out) {
    int bad = 0, reference = 0, open = 0, good = 0, typed = 0;
    for (const auto& a : r.answers)
      (in(kBad, a.state)                                             ? bad
       : in(kReference, a.state) || a.state.rfind("参考（", 0) == 0 ? reference
       : in(kGood, a.state)                                          ? good
       : a.state == "入力済み" || a.state == "記録済み"              ? typed
                                                                     : open)++;
    r.state = r.answers.empty() ? "点検なし（人が確かめる）"
              : bad             ? "規定外・要確認あり"
              : open            ? "未入力・未評価あり"
              : good            ? "点検の範囲では外れなし（参考）"
              : typed           ? "入力済み（中身は照らしていない）"
                                : "参考";
  }
  return out;
}

std::string structuralRouteJson(const Document& document) {
  const RouteFacts facts = routeFacts(document);
  const RouteInputs inputs = routeInputs(document);
  const RouteJudgement j = judgeStructuralRoute(facts);
  const auto value = [](const std::optional<double>& v) { return v ? json(*v) : json(); };
  json steps = json::array();
  for (const auto& s : j.steps)
    steps.push_back({{"question", s.question}, {"value", s.value}, {"limit", s.limit}, {"answer", s.answer}, {"basis", s.basis}});
  json given = {{"calc", inputs.calc}, {"source", inputs.source}}, fields = json::array();
  for (const auto& f : routeInputFields()) {
    if (f.number) given[f.key] = value(routeNumber(inputs, f.key));
    else if (const auto b = routeAnswer(inputs, f.key)) given[f.key] = *b;
    else given[f.key] = nullptr;
    fields.push_back({{"key", f.key}, {"label", f.label}, {"hint", f.hint}, {"type", f.number ? "number" : "boolean"}, {"unit", f.unit}});
  }
  json out = {{"scope", j.scope}, {"clause", j.clause}, {"at_least", j.atLeast}, {"method", j.method}, {"method_label", j.methodLabel},
              {"basis", j.basis}, {"reason", j.reason}, {"article6_clause", j.article6}, {"steps", steps}, {"missing", j.missing},
              {"facts", {{"storeys", value(facts.storeys)}, {"height_m", value(facts.heightM)}, {"floor_area_m2", value(facts.areaM2)},
                         {"floor_area_read_m2", facts.areaAtLeastM2}, {"basements", facts.basements}, {"method", facts.method},
                         {"use", facts.use}, {"hazard", facts.hazard}}},
              {"inputs", given}, {"input_fields", fields}, {"notes", routeNotes()}, {"source", kStructuralRouteCitation}};
  const std::vector<RouteRuleAnswers> answers = structuralRouteAnswers(document);
  json rules = json::array(), waived = json::array(), remaining = json::array();
  for (const RouteRule& r : structuralRouteRules(facts, inputs)) {
    json conditions = json::array(), checks = json::array();
    for (const auto& c : r.conditions) conditions.push_back({{"text", c.text}, {"state", c.state}});
    std::string state;
    for (const auto& a : answers)
      if (a.key == r.key) {
        state = a.state;
        for (const auto& x : a.answers) checks.push_back({{"source", x.source}, {"state", x.state}, {"text", x.text}});
      }
    if (r.waived) waived.push_back(r.key);
    else if (r.now != "当てはまらない") remaining.push_back(r.key);
    rules.push_back({{"key", r.key}, {"article", r.article}, {"title", r.title}, {"what", r.what}, {"group", r.group},
                     {"group_label", routeGroupLabel(r.group)}, {"with_allowable_stress", r.withCalc}, {"with_notice_1899", r.with1899},
                     {"now", r.now}, {"waived", r.waived}, {"basis", r.basis}, {"conditions", conditions}, {"check_state", state},
                     {"checks", checks}});
  }
  out["rules"] = rules;
  out["waived_now"] = waived;
  out["remaining_now"] = remaining;
  out["added_by_calculation"] = json::array();
  for (const auto& [article, what] : routeAddedChecks()) out["added_by_calculation"].push_back({{"article", article}, {"what", what}});
  return out.dump();
}

}  // namespace sbr::doc
