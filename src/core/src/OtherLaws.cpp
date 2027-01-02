// Lane otherlaw1 (docs/lanes/otherlaw1.md): the applications and notices outside the permit, and the scope of the checks.
#include "sbr/doc/OtherLaws.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <map>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"  // lane otherlaw2: the storeys and the height
#include "sbr/doc/StructuralRoute.h"  // lane route1: the calculation meant and its conditions

namespace sbr::doc {

const char* const kOtherLawsKey = "other_laws";
const char* const kOtherLawsCitation =
    "建築基準法施行令 第9条・第80条の3（e-Gov、2026-11-24 施行の版）、建築基準法 第39条（同）、水道法 第16条（2025-07-01 の版）、"
    "下水道法 第10条（2026-08-17 の版）、浄化槽法 第3条の2・第5条（2026-12-18 の版）、宅地造成及び特定盛土等規制法 第12条・"
    "第27条・第30条（2025-06-01 の版）、都市計画法 第29条・第43条（2026-11-24 の版）、特定都市河川浸水被害対策法 第10条、農地法 "
    "第4条・第5条、道路法 第24条、道路交通法 第77条、建設リサイクル法 第10条・同法施行令 第2条、大気汚染防止法 第18条の15、"
    "文化財保護法 第93条、森林法 第10条の8、建築基準法 第20条第1項（2026-11-24 の版）（e-Gov 法令 API v2、2026-12-21 に読んだ）";

const std::vector<OtherLawItem>& otherLawItems() {
  static const std::vector<OtherLawItem> items = {
      {"water", "給水装置工事の申込み", "水道法 第16条", true, "第七号",
       "給水装置の構造及び材質が政令で定める基準に適合していないときは、給水契約の申込を拒み得る（水道事業者）"},
      {"sewer", "排水設備の設置（下水道）", "下水道法 第10条第1項・第3項", true, "第八号",
       "公共下水道の排水区域内の土地は、遅滞なく排水設備を設置する。設置・構造は政令で定める技術上の基準による"},
      {"septic", "浄化槽の設置", "浄化槽法 第3条の2第1項（届出は第5条第1項）", true, "第十五号",
       "設置の届出（第5条第1項）は、建築基準法第6条第1項の確認を申請すべき時は要らない（同項ただし書）"},
      {"fill", "宅地造成等・特定盛土等の工事の許可・届出",
       "宅地造成及び特定盛土等規制法 第12条第1項・第16条第1項・第30条第1項・第35条第1項（届出は第27条第1項）", true, "第九号",
       "宅地造成等工事規制区域・特定盛土等規制区域の内の工事（盛土・切土の規模は同法施行令 第3条）"},
      {"development", "開発許可・市街化調整区域の建築の許可", "都市計画法 第29条第1項・第43条第1項", true, "第十二号",
       "市街化調整区域のうち開発許可を受けた区域以外では、都道府県知事の許可を受けなければ建築物を新築してはならない（第43条）"},
      {"river_basin", "特定都市河川流域の雨水の排水設備（条例の基準）", "特定都市河川浸水被害対策法 第10条", true, "第十六号",
       "特定都市河川流域で、雨水の排水設備に貯留・浸透の機能を条例で求める時"},
      {"farmland", "農地の転用の許可・届出", "農地法 第4条第1項・第5条第1項", false, "",
       "農地を農地以外のものにする者は、都道府県知事等の許可を受けなければならない"},
      {"road", "道路管理者以外の者の行う工事の承認（乗入れ・歩道の切下げ）", "道路法 第24条", false, "",
       "道路に関する工事は、道路管理者の承認を受けて行う"},
      {"road_use", "道路の使用の許可（足場・工事車両）", "道路交通法 第77条第1項", false, "",
       "道路において工事若しくは作業をしようとする者は、所轄警察署長の許可を受ける"},
      {"recycle", "対象建設工事の届出（分別解体等）", "建設リサイクル法 第10条第1項（規模は同法施行令 第2条第1項）", false, "",
       "工事に着手する日の七日前までに都道府県知事に届け出る（新築は床面積の合計 500 m²、解体は 80 m² の工事）"},
      {"asbestos", "解体等工事の事前調査と説明（石綿）", "大気汚染防止法 第18条の15第1項", false, "",
       "建築物等を解体し、改造し、又は補修する作業を伴う建設工事の元請業者が調べて説明する"},
      {"buried", "周知の埋蔵文化財包蔵地の発掘の届出", "文化財保護法 第93条第1項", false, "",
       "周知の埋蔵文化財包蔵地を発掘しようとする場合は、六十日前に届け出る"},
      {"felling", "伐採及び伐採後の造林の届出", "森林法 第10条の8第1項", false, "",
       "地域森林計画の対象となっている民有林の立木を伐採する時"},
      {"other", "その他の申請・届出", "（注に書く）", false, "", "地区計画の届出は「地区計画・建築協定」で扱う"}};
  return items;
}

const std::vector<std::pair<std::string, std::string>>& otherLawStatuses() {
  static const std::vector<std::pair<std::string, std::string>> s = {
      {"needed", "要（未申請）"}, {"applied", "申請・届出済み"}, {"obtained", "許可・受理済み"}, {"none", "該当なし"}};
  return s;
}
std::string otherLawStatusLabel(const std::string& status) {
  for (const auto& [k, v] : otherLawStatuses())
    if (k == status) return v;
  return status;
}

namespace {
const ProjectOutlineField* outlineField(const std::string& key) {
  for (const ProjectOutlineField& f : projectOutlineFields())
    if (f.key == key) return &f;
  return nullptr;
}
}  // namespace

const std::vector<ScopeQuestion>& scopeQuestions() {
  static const std::vector<ScopeQuestion> q = [] {
    std::vector<ScopeQuestion> out = {
        {"work_kind", "工事種別", "work_kind", {}, "新築のほか（増築・改築・用途変更・大規模の修繕・模様替）は照合しません"},
        {"use", "主要用途", "",
         {{"detached", "一戸建ての住宅"}, {"other", "一戸建ての住宅以外（長屋・共同住宅・兼用住宅など）"}},
         "計画概要の主要用途が「一戸建ての住宅」なら、そのまま答えになります"},
        {"method", "構造・工法", "",
         {{"timber_frame", "木造軸組工法"}, {"other", "それ以外（枠組壁工法・鉄骨造・RC造・混構造など）"}},
         "計画概要の構造に「軸組」「在来」とあれば、そのまま答えになります"},
        {"city_planning", "区域区分", "city_planning", {}, "市街化調整区域は都市計画法の許可を記録します"},
        {"farmland", "農地", "", {{"no", "農地ではない"}, {"yes", "農地（転用する）"}}, "農地なら農地法の許可・届出を記録します"},
        {"hazard", "災害関係の区域", "",
         {{"none", "指定なし"}, {"sediment", "土砂災害特別警戒区域"}, {"disaster", "災害危険区域"}, {"both", "両方"}},
         "区域の内は照合しません（建築基準法施行令 第80条の3、建築基準法 第39条）"}};
    for (ScopeQuestion& s : out)
      if (!s.outlineKey.empty())
        if (const ProjectOutlineField* f = outlineField(s.outlineKey)) s.choices = f->choices;
    return out;
  }();
  return q;
}

std::string OtherLawsState::Row::text() const {
  if (status.empty()) return "未入力";
  std::string t = otherLawStatusLabel(status);
  if (!doc.empty()) t += "　" + doc;
  if (!date.empty()) t += "　" + date;
  if (!note.empty()) t += "（" + note + "）";
  return t;
}

namespace {
nlohmann::json recordOf(const Document& document) {
  const nlohmann::json all = nlohmann::json::parse(document.settings().projectOutline, nullptr, false);
  if (all.is_object() && all.contains(kOtherLawsKey) && all.at(kOtherLawsKey).is_object()) return all.at(kOtherLawsKey);
  return nlohmann::json::object();
}
std::string textAt(const nlohmann::json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
std::string labelOf(const ScopeQuestion& q, const std::string& value) {
  for (const auto& [k, v] : q.choices)
    if (k == value) return v;
  return value;
}
bool oneLine(const std::string& s) {
  return s.size() <= 300 && s.find('\n') == std::string::npos && s.find('\r') == std::string::npos;
}
}  // namespace

// Lane otherlaw2: 建築基準法 第20条第1項 (e-Gov 法令 API v2, revision 325AC0000000201_20261124_508AC0000000023, read
// 2026-12-21): 第二号 「木造の建築物（地階を除く階数が四以上であるもの又は高さが十六メートルを超えるものに限る。）」, 第三号
// 「第六条第一項第一号又は第二号に掲げる建築物（木造の建築物にあつては、地階を除く階数が三以上であるもの又は延べ面積が三百平方
// メートルを超えるものに限る。）」 — その構造方法は「構造耐力上主要な部分ごとに応力度が許容応力度を超えないことを確かめることその他の
// 政令で定める基準に従つた構造計算」 で確かめる（第三号イ）。
namespace {
std::optional<double> numberIn(const std::string& s) {
  if (s.empty()) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str()) return std::nullopt;
  return v;
}
std::string fixed(double v, int digits) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
StructureCalculationRecord calculationOf(const nlohmann::json& record) {
  StructureCalculationRecord c;
  if (record.contains("structure_calc") && record.at("structure_calc").is_object()) {
    const auto& j = record.at("structure_calc");
    c.title = textAt(j, "title");
    c.by = textAt(j, "by");
    c.date = textAt(j, "date");
  }
  return c;
}
}  // namespace

std::string StructureRouteState::routeKey() const {
  return route == StructureRoute::CalculationAttached ? "calculation_attached"
         : route == StructureRoute::AppAllowableStress ? "app_allowable_stress"
                                                        : "wall_quantity";
}
std::string StructureRouteState::rowState() const {
  if (route == StructureRoute::CalculationAttached) return "構造計算書による（入力どおり）";
  if (needsCalculation) return "判定の範囲外";
  return {};
}
std::string StructureRouteState::cellWord() const {
  if (route == StructureRoute::CalculationAttached) return "参考（構造計算書）";
  if (needsCalculation) return "参考（範囲外）";
  return {};
}
std::string StructureRouteState::sentence() const {
  const std::string what = "壁量・四分割・N値・柱の小径・横架材のアプリの照合は参考で、適否を表しません。";
  if (route == StructureRoute::CalculationAttached)
    return "構造計算書による（入力どおり）：「" + calculation.title + "」（" + calculation.by +
           (calculation.date.empty() ? "" : "、" + calculation.date) + "）。" + what;
  if (needsCalculation)
    return "判定の範囲外（許容応力度計算が要る：建築基準法 第20条第1項" + clause + "。" + reasons + "）。" + what +
           "構造計算書を添える時は、その名前・番号と作成者を記録します。";
  return {};
}

StructureRouteState structureRoute(const Document& document) {
  return document.keptButDevices<StructureRouteState>("structure_route", [&] {
    StructureRouteState s;
    s.calculation = calculationOf(recordOf(document));
    if (s.calculation.given()) s.route = StructureRoute::CalculationAttached;
    const auto given = projectOutline(document);
    const auto outline = [&](const char* key) { return given.count(key) ? given.at(key) : std::string(); };
    const ShadowMeasure measure = shadowMeasure(document);
    // The larger of the outline's (as the person confirmed it) and the model's: a difference never makes the scope smaller.
    std::optional<double> storeys = numberIn(outline("form_building_above"));
    std::string storeysFrom = "計画概要の地上階数";
    if (measure.known && measure.storeys > 0 && (!storeys || measure.storeys > *storeys + 1e-9))
      storeysFrom = storeys ? "モデルのレベル（計画概要の地上階数 " + fixed(*storeys, 0) + " より多い）" : "モデルのレベル",
      storeys = measure.storeys;
    std::optional<double> height = numberIn(outline("form_building_height"));
    std::string heightFrom = "計画概要の最高の高さ";
    if (measure.heightMm && (!height || *measure.heightMm / 1000.0 > *height + 1e-6))
      heightFrom = height ? "モデル（地盤面から。計画概要の最高の高さ " + fixed(*height, 2) + " m より高い）" : "モデル（地盤面から）",
      height = *measure.heightMm / 1000.0;
    const AreaTable areas = areaTable(document);
    const std::optional<double> area = areas.legalTotal > 0 ? std::optional<double>(areas.legalTotal / 1e6) : std::nullopt;
    std::vector<std::string> measured, second, third;
    if (storeys) {
      measured.push_back("地上 " + fixed(*storeys, 0) + " 階（" + storeysFrom + "）");
      if (*storeys >= 4 - 1e-9) second.push_back("地上 " + fixed(*storeys, 0) + " 階");
      else if (*storeys >= 3 - 1e-9) third.push_back("地上 " + fixed(*storeys, 0) + " 階");
    }
    if (height) {
      measured.push_back("高さ " + fixed(*height, 2) + " m（" + heightFrom + "）");
      if (*height > 16.0 + 1e-9) second.push_back("高さ " + fixed(*height, 2) + " m");
    }
    if (area) {
      measured.push_back("延べ面積 " + fixed(*area, 2) + " m²（面積の表）");
      if (*area > 300.0 + 1e-9) third.push_back("延べ面積 " + fixed(*area, 2) + " m²");
    }
    const auto join = [](const std::vector<std::string>& v) {
      std::string out;
      for (const auto& x : v) out += (out.empty() ? "" : "・") + x;
      return out;
    };
    s.measured = join(measured);
    s.storeys = storeys, s.storeysFrom = storeysFrom, s.heightM = height, s.heightFrom = heightFrom;  // lane route1
    if (!second.empty()) {
      s.needsCalculation = true;
      s.clause = "第二号";
      s.reasons = join(second);
    } else if (!third.empty()) {
      s.needsCalculation = true;
      s.clause = "第三号";
      s.reasons = join(third);
    }
    return s;
  });
}

void structureTableAsReference(draw::Table& table, const StructureRouteState& route) {
  if (!route.reference()) return;
  const std::string word = route.cellWord();
  std::vector<std::size_t> columns;
  for (std::size_t c = 0; c < table.headers.size(); ++c) {
    const std::string& h = table.headers[c];
    if (h == "照合" || h == "判定" || h == "令43条1項" || h.rfind("令43条6項", 0) == 0) columns.push_back(c);
  }
  for (auto& row : table.rows)
    for (std::size_t c : columns)
      if (c < row.size() && !row[c].empty()) row[c] = word;
  table.notes.insert(table.notes.begin(), route.sentence());
}

OtherLawsState otherLaws(const Document& document) {
  OtherLawsState out;
  const nlohmann::json record = recordOf(document);
  const nlohmann::json apps = record.contains("apps") ? record.at("apps") : nlohmann::json::object();
  const nlohmann::json scope = record.contains("scope") ? record.at("scope") : nlohmann::json::object();
  for (const OtherLawItem& item : otherLawItems()) {
    OtherLawsState::Row row;
    row.item = item;
    if (apps.is_object() && apps.contains(item.key)) {
      const nlohmann::json& a = apps.at(item.key);
      row.status = textAt(a, "status");
      row.doc = textAt(a, "doc");
      row.date = textAt(a, "date");
      row.note = textAt(a, "note");
    }
    if (item.standardRelated && !row.answered()) out.unansweredStandard.push_back(item.name);
    out.rows.push_back(row);
  }
  const auto rowOf = [&](const std::string& key) -> const OtherLawsState::Row& {
    return *std::find_if(out.rows.begin(), out.rows.end(), [&](const auto& r) { return r.item.key == key; });
  };
  const auto given = projectOutline(document);
  const auto outlineOr = [&](const char* key) { return given.count(key) ? given.at(key) : std::string(); };
  for (const ScopeQuestion& q : scopeQuestions()) {
    OtherLawsState::Scope s;
    s.key = q.key;
    s.label = q.label;
    if (!q.outlineKey.empty()) {
      s.value = outlineOr(q.outlineKey.c_str());
      if (!s.value.empty()) s.from = "計画概要の" + q.label;
    } else {
      s.value = textAt(scope, q.key.c_str());
      if (!s.value.empty()) s.from = "回答";
    }
    // Only the positive reading of what the outline says in the form's own words: anything else is asked.
    if (s.value.empty() && q.key == "use") {
      const std::string use = outlineOr("main_use");
      if (use.find("一戸建ての住宅") != std::string::npos && use.find("兼") == std::string::npos &&
          use.find("併") == std::string::npos) {
        s.value = "detached";
        s.from = "計画概要の主要用途「" + use + "」";
      }
    }
    if (s.value.empty() && q.key == "method") {
      const std::string st = outlineOr("structure");
      if (st.find("軸組") != std::string::npos || st.find("在来") != std::string::npos) {
        s.value = "timber_frame";
        s.from = "計画概要の構造「" + st + "」";
      }
    }
    s.valueLabel = s.value.empty() ? std::string() : labelOf(q, s.value);
    if (s.value.empty()) {
      s.state = "未回答";
    } else if (q.key == "work_kind") {
      s.state = s.value == "new" ? "範囲内" : "判定の範囲外";
      if (s.value != "new") s.basis = "照合の範囲は新築（docs/406 その 15）";
    } else if (q.key == "use") {
      s.state = s.value == "detached" ? "範囲内" : "判定の範囲外";
      if (s.value != "detached") s.basis = "照合の範囲は一戸建ての住宅";
    } else if (q.key == "method") {
      s.state = s.value == "timber_frame" ? "範囲内" : "判定の範囲外";
      if (s.value != "timber_frame") s.basis = "照合の範囲は木造軸組工法";
    } else if (q.key == "city_planning") {
      if (s.value == "control") {
        s.state = rowOf("development").answered() ? "入力どおり" : "記録が要る";
        s.basis = "都市計画法 第43条第1項・第29条第1項：許可は入力どおりに書き、判定しない";
      } else {
        s.state = "範囲内";
      }
    } else if (q.key == "farmland") {
      if (s.value == "yes") {
        s.state = rowOf("farmland").answered() ? "入力どおり" : "記録が要る";
        s.basis = "農地法 第4条第1項・第5条第1項：許可・届出は入力どおりに書き、判定しない";
      } else {
        s.state = "範囲内";
      }
    } else if (q.key == "hazard") {
      s.state = s.value == "none" ? "範囲内" : "判定の範囲外";
      if (s.value == "sediment") s.basis = "建築基準法施行令 第80条の3（土砂災害特別警戒区域内の居室を有する建築物の構造方法）";
      if (s.value == "disaster") s.basis = "建築基準法 第39条（災害危険区域の条例の制限）";
      if (s.value == "both") s.basis = "建築基準法施行令 第80条の3・建築基準法 第39条";
    }
    out.scope.push_back(s);
  }
  // Lane otherlaw2: the size by 建築基準法 第20条第1項 (二号・三号: an allowable-stress calculation) — out of the app's
  // checks until a structural calculation is recorded (then as entered).
  {
    const StructureRouteState route = structureRoute(document);
    OtherLawsState::Scope s;
    s.key = "structure_scale";
    s.label = "規模（建築基準法 第20条第1項）";
    s.value = route.measured;
    s.valueLabel = route.measured.empty() ? "モデルから読めない" : route.measured;
    s.from = "計画概要とモデル";
    if (route.route == StructureRoute::CalculationAttached) {
      s.state = "入力どおり";
      s.basis = route.sentence();
    } else if (route.needsCalculation) {
      s.state = "判定の範囲外";
      s.basis = "許容応力度計算が要る（建築基準法 第20条第1項" + route.clause + "：" + route.reasons + "）";
    } else {
      s.state = "範囲内";
    }
    out.scope.push_back(s);
  }
  const auto any = [&](const char* state) {
    return std::any_of(out.scope.begin(), out.scope.end(), [&](const auto& s) { return s.state == state; });
  };
  out.verdict = any("判定の範囲外") ? "判定の範囲外" : (any("未回答") || any("記録が要る")) ? "未回答" : "範囲内";
  return out;
}

std::string mergeOtherLaws(const Document& document, const std::string& patchJson, std::string* recordText,
                           std::map<std::string, std::string>* outline) {
  const nlohmann::json patch = nlohmann::json::parse(patchJson, nullptr, false);
  if (!patch.is_object()) return "形が違います（{\"apps\": {...}, \"scope\": {...}}）";
  nlohmann::json record = recordOf(document);
  if (!record.contains("apps") || !record.at("apps").is_object()) record["apps"] = nlohmann::json::object();
  if (!record.contains("scope") || !record.at("scope").is_object()) record["scope"] = nlohmann::json::object();
  for (const auto& [key, value] : patch.items())
    if (key != "apps" && key != "scope" && key != "structure_calc" && key != kStructuralRouteKey) return "知らない項目 " + key + "（apps・scope・structure_calc・structural_route だけ）";
  // Lane otherlaw2: the record of an attached structural calculation (名前・番号, 作成者, 日付), as the person gives it.
  if (patch.contains("structure_calc")) {
    const nlohmann::json& c = patch.at("structure_calc");
    if (c.is_null()) {
      record.erase("structure_calc");
    } else {
      if (!c.is_object()) return "structure_calc は {title, by, date} です";
      nlohmann::json entry = nlohmann::json::object();
      for (const auto& [field, v] : c.items()) {
        if (field != "title" && field != "by" && field != "date") return "structure_calc に " + field + " はありません";
        if (!v.is_string()) return "structure_calc." + field + " は字で入れます";
        if (!oneLine(v.get<std::string>())) return "structure_calc." + field + " は1行、100 字までです";
        if (!v.get<std::string>().empty()) entry[field] = v.get<std::string>();
      }
      if (!entry.empty() && (!entry.contains("title") || !entry.contains("by")))
        return "構造計算書の記録は、名前・番号（title）と作成者（by）の両方を入れます";
      if (entry.empty()) record.erase("structure_calc");
      else record["structure_calc"] = entry;
    }
  }
  // Lane route1: the calculation meant and the answers of its conditions (StructuralRoute.h).
  if (patch.contains(kStructuralRouteKey)) {
    std::string merged;
    if (const std::string error = mergeRouteInputs(record.value(kStructuralRouteKey, nlohmann::json::object()).dump(),
                                                   patch.at(kStructuralRouteKey).dump(), &merged);
        !error.empty())
      return error;
    record[kStructuralRouteKey] = nlohmann::json::parse(merged);
    if (record[kStructuralRouteKey].empty()) record.erase(kStructuralRouteKey);
  }
  if (patch.contains("apps")) {
    if (!patch.at("apps").is_object()) return "apps は {項目: {status, doc, date, note}} です";
    for (const auto& [key, value] : patch.at("apps").items()) {
      const auto& items = otherLawItems();
      if (std::none_of(items.begin(), items.end(), [&](const auto& i) { return i.key == key; }))
        return "申請・届出の項目に " + key + " はありません";
      if (value.is_null() || (value.is_object() && textAt(value, "status").empty())) {
        record["apps"].erase(key);
        continue;
      }
      if (!value.is_object()) return key + " は {status, doc, date, note} です";
      nlohmann::json entry = nlohmann::json::object();
      for (const auto& [field, v] : value.items()) {
        if (field != "status" && field != "doc" && field != "date" && field != "note") return key + " に " + field + " はありません";
        if (!v.is_string()) return key + "." + field + " は字で入れます";
        const std::string s = v.get<std::string>();
        if (!oneLine(s)) return key + "." + field + " は1行、100 字までです";
        if (field == "status") {
          const auto& st = otherLawStatuses();
          if (std::none_of(st.begin(), st.end(), [&](const auto& p) { return p.first == s; }))
            return key + ".status は needed・applied・obtained・none のどれかです";
        }
        if (!s.empty()) entry[field] = s;
      }
      record["apps"][key] = entry;
    }
  }
  if (patch.contains("scope")) {
    if (!patch.at("scope").is_object()) return "scope は {問い: 答え} です";
    for (const auto& [key, value] : patch.at("scope").items()) {
      const auto& qs = scopeQuestions();
      const auto q = std::find_if(qs.begin(), qs.end(), [&](const auto& s) { return s.key == key; });
      if (q == qs.end()) return "照合の範囲の問いに " + key + " はありません";
      const std::string v = value.is_string() ? value.get<std::string>() : std::string();
      if (!value.is_null() && !value.is_string()) return key + " は字で入れます";
      if (!v.empty() && std::none_of(q->choices.begin(), q->choices.end(), [&](const auto& c) { return c.first == v; })) {
        std::string list;
        for (const auto& c : q->choices) list += (list.empty() ? "" : "・") + c.first;
        return q->label + " は " + list + " のどれかです";
      }
      if (!q->outlineKey.empty()) {
        (*outline)[q->outlineKey] = v;
      } else if (v.empty()) {
        record["scope"].erase(key);
      } else {
        record["scope"][key] = v;
      }
    }
  }
  if (record["apps"].empty()) record.erase("apps");
  if (record["scope"].empty()) record.erase("scope");
  *recordText = record.dump();
  return {};
}

draw::Table otherLawsTable(const Document& document) {
  draw::Table t;
  t.title = "その他の申請・届出";
  t.headers = {"申請・届出", "状態", "根拠", "区分"};
  // The 根拠 as short as the A3 takes (the checklist's own is the full one).
  static const std::map<std::string, std::string> shortBasis = {
      {"water", "水道法 第16条"}, {"sewer", "下水道法 第10条"}, {"septic", "浄化槽法 第3条の2・第5条"},
      {"fill", "宅地造成及び特定盛土等規制法"}, {"development", "都市計画法 第29条・第43条"},
      {"river_basin", "特定都市河川浸水被害対策法 第10条"}, {"farmland", "農地法 第4条・第5条"}, {"road", "道路法 第24条"},
      {"road_use", "道路交通法 第77条"}, {"recycle", "建設リサイクル法 第10条"}, {"asbestos", "大気汚染防止法 第18条の15"},
      {"buried", "文化財保護法 第93条"}, {"felling", "森林法 第10条の8"}, {"other", ""}};
  for (const OtherLawsState::Row& r : otherLaws(document).rows) {
    if (!r.item.standardRelated && (!r.answered() || r.status == "none")) continue;
    const bool other = r.item.key == "other" && !r.note.empty();
    OtherLawsState::Row shown = r;
    if (other) shown.note.clear();  // its name is the note
    t.rows.push_back({other ? r.note : r.item.name, shown.text(), shortBasis.at(r.item.key),
                      r.item.standardRelated ? "建築基準関係規定（令第9条" + r.item.item9 + "）" : "その他"});
  }
  t.notes = {"状態は設計者の記録です（要否と許可の有無を、この表では判定していません）。建築基準関係規定は建築基準法施行令 第9条の規定。"};
  return t;
}

}  // namespace sbr::doc
