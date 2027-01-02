// Lane post2 (docs/lanes/structurecalc.md): see sbr/doc/PostCheck.h. The axial force itself is in PostAxial.cpp.
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/WindLoad.h"
#include "sbr/doc/MemberCheck.h"  // allowableFactor, bucklingFactor

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionValues.h"
#include "sbr/doc/SillCheck.h"  // lane struct1: the 土台's Fcv

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string num(double v, int decimals) {
  char text[64];
  const double k = std::pow(10.0, decimals);
  std::snprintf(text, sizeof text, "%.*f", decimals, std::round(v * k) / k + 0.0);  // never 「-0」
  return text;
}
double cut(double v, int decimals) {
  const double k = std::pow(10.0, decimals);
  return std::round(v * k) / k;
}
void once(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const auto& t : list) out += (out.empty() ? "" : "／") + t;
  return out;
}
std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string stringIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
json inputOf(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  return all.is_object() && all.contains("post_check") && all.at("post_check").is_object() ? all.at("post_check") : json::object();
}

// One number a person can give for a column: its limits and its name on the screen.
struct ColumnValue {
  const char *key, *name;
  double low, high;
};
const std::vector<ColumnValue>& columnValues() {
  static const std::vector<ColumnValue> list = {
      {"gp_kn", "固定荷重＋積載荷重の軸力 kN", 0, 1e5},      {"s_kn", "積雪荷重の軸力 kN", 0, 1e5},
      {"k_kn", "地震時に壁が柱へ入れる圧縮 kN", 0, 1e5},      {"w_kn", "暴風時に壁が柱へ入れる圧縮 kN", 0, 1e5},
      {"roof_press_kn", "屋根を押す風の軸力 kN", 0, 1e5},
      {"k_foot_kn", "めり込み用の地震時の圧縮 kN", 0, 1e5},   {"w_foot_kn", "めり込み用の暴風時の圧縮 kN", 0, 1e5},
      {"length_x_mm", "X 方向の座屈長さ mm", 100, 20000},     {"length_y_mm", "Y 方向の座屈長さ mm", 100, 20000},  // structaudit2: not metres
      {"wind_width_mm", "風を受ける幅 mm", 0, 20000},         {"section_factor", "断面の残りの割合（欠き込み）", 0.05, 1},
      {"foot_area_mm2", "柱脚のめり込みの面積 mm²", 1, 1e7}};
  return list;
}
bool lateralName(const std::string& load) { return load == "k"; }

std::vector<std::string> keysOf(const ColumnAxial& c) {
  const std::string storey = "@" + std::to_string(c.storey);
  std::vector<std::string> out;
  for (const auto& id : {c.key, c.id})
    if (!id.empty()) out.push_back("member:" + id + storey);
  for (const auto& id : {c.key, c.id})
    if (!id.empty()) out.push_back("member:" + id);
  out.push_back("role:" + c.kind + storey);
  out.push_back("role:" + c.kind);
  return out;
}
struct Given {
  double value = 0;
  std::string source;
};
std::optional<Given> givenFor(const json& input, const std::vector<std::string>& keys, const char* what) {
  const json all = input.value("columns", json::object());
  for (const auto& key : keys)
    if (all.contains(key))
      if (const auto v = numberIn(all.at(key), what)) return Given{*v, stringIn(all.at(key), "source")};
  return std::nullopt;
}
bool wetFor(const json& input, const std::vector<std::string>& keys) {
  const json all = input.value("columns", json::object());
  for (const auto& key : keys)
    if (all.contains(key) && all.at(key).contains("wet")) return all.at(key).at("wet").get<bool>();
  return false;
}

struct Case {
  const char *id, *label, *formula;
  bool shortTerm, snowTime;
  double s;
  const char* lateral;  // "" | "k" | "w"
};
// 令第82条第二号の表. The region not known: the 多雪区域's rows, and those that are only its are 未評価.
std::vector<Case> casesFor(const std::string& region) {
  if (region == "general")
    return {{"long_always", "長期・常時", "G＋P", false, false, 0, ""},
            {"short_snow", "短期・積雪時", "G＋P＋S", true, true, 1, ""},
            {"short_wind", "短期・暴風時", "G＋P＋W", true, false, 0, "w"},
            {"short_quake", "短期・地震時", "G＋P＋K", true, false, 0, "k"}};
  return {{"long_always", "長期・常時", "G＋P", false, false, 0, ""},
          {"long_snow", "長期・積雪時", "G＋P＋0.7S", false, true, 0.7, ""},
          {"short_snow", "短期・積雪時", "G＋P＋S", true, true, 1, ""},
          {"short_wind", "短期・暴風時", "G＋P＋0.35S＋W", true, false, 0.35, "w"},  // S left out is the lighter
          {"short_quake", "短期・地震時", "G＋P＋0.35S＋K", true, false, 0.35, "k"}};
}

// Lane struct1: Fcv of the beam a column stands on, by the timber given for its role (as check_beams takes it).
std::optional<SillBearing> beamBearing(const std::vector<std::pair<std::string, BeamTimberChoice>>& given, const std::string& kind) {
  const std::string role = kind == "purlin" || kind == "ridge" || kind == "sloped_beam" ? "roof_beam" : kind;
  for (const std::string& key : {role, std::string("default")})
    for (const auto& [name, choice] : given)
      if (name == key) {
        const auto* row = choice.row.empty() ? nullptr : timberStrengthRow(choice.row);
        const auto fcv = row ? bearingStrengthFcv(*row, choice.lamina, choice.bearingClass) : std::nullopt;
        if (!fcv) return std::nullopt;  // its own choice, without a Fcv: not another's
        return SillBearing{*fcv, "構造・材料の入力の梁の材：" + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade)};
      }
  return std::nullopt;
}

struct Force {  // one load of one column: what is known of it, and what is not
  double kn = 0;
  std::string from;
  std::vector<std::string> missing;
};
struct Tally {
  bool over = false, open = false;
  double worst = -1;
  json row = nullptr;
  std::vector<std::string> missing;
  void take(json& c, std::optional<double> ratio, const std::vector<std::string>& lacks) {
    // Nothing that is missing can make it less (every load presses): over stays over.
    const bool o = ratio && *ratio > 1 + 1e-9;
    c["status"] = o ? "over" : lacks.empty() && ratio ? "within" : "not_evaluated";
    c["missing"] = lacks;
    c["ratio"] = ratio ? json(cut(*ratio, 3)) : json(nullptr);
    over = over || o, open = open || c["status"] == "not_evaluated";
    if (c["status"] == "not_evaluated")
      for (const auto& m : lacks) once(missing, m);
    if (ratio && *ratio > worst) worst = *ratio, row = {{"case", c["case"]}, {"label", c["label"]}, {"ratio", c["ratio"]}, {"status", c["status"]}};
  }
  std::string status() const { return over ? "over" : open ? "not_evaluated" : "within"; }
};
// A column that is pulled up (N under 0): no 圧縮 there, and the 引抜き of 柱頭・柱脚 and 土台とアンカー is worked for the walls' push (short term)
// alone: the pull of the loads that always act is looked at apart (lane structfig1).
// The sum is in no law's text.
const char* const kBothStresses =
    "N/(A·fk)＋M/(Z·fb) ≦ 1 は法令の本文に無い式です。圧縮と曲げの応力度を、それぞれの許容応力度に対する割合で足します（公の計算例と同じ形：JIS A 3301 を用いた木造校舎に関する技術資料 別冊 構造計算書 7.4 柱の面外風圧力に対する検定 "
    "https://www.nier.go.jp/shisetsu/pdf/gijyutsu_sub.pdf 、2027-01-02 に読んだ）";
constexpr double kPulledKn = 1e-3;
constexpr const char* kPulledAlways = "柱を引き上げる力（張り出した梁のてこ）が、壁の力の無い時（長期・積雪時）に出ます。柱頭・柱脚の金物の、その時の検定（「柱頭・柱脚と筋かい端部」）が未評価です。長期の許容引張耐力は法令の本文に値が無いので、金物ごとに出典つきで入れます（ta_long_kn）";
constexpr const char* kPulledFt = "柱の材の引張りの基準強度 Ft（柱の材を告示の行で選ぶか、自分の値の ft と出典で入れます）";
constexpr const char* kPulledNet = "引張りを受ける柱の、ほぞ・金物の穴を引いた断面の割合（section_factor。穴が無ければ 1）";
constexpr double kMaxSlenderness = 150;  // 令第43条第6項
}  // namespace

double bearingFactor(bool sill, bool shortTerm, bool snow, bool wet) {
  const double k = sill ? (shortTerm ? 2.0 : 1.5) : shortTerm ? (snow ? 1.6 : 2.0) : (snow ? 1.43 : 1.1);
  return k / 3 * (wet ? 0.7 : 1.0);
}
double faceWindMomentKnm(double q, double cf, double widthMm, double lengthMm) { return q * cf * widthMm / 1000 * lengthMm * lengthMm / 1e6 / 8 / 1000; }

std::map<std::string, PostLateral> lateralFromJointChecks(const std::string& text) {
  std::map<std::string, PostLateral> out;
  const json all = json::parse(text, nullptr, false);
  if (!all.is_object() || !all.contains("columns")) return out;
  for (const auto& c : all.at("columns")) {
    double most = 0;
    for (const auto& k : c.value("cases", json::array())) {
      double pull = k.value("own_foot_kn", 0.0);
      if (k.contains("upper_press_kn")) pull += k.at("upper_press_kn").get<double>();  // lane structaudit3: the α (earthquake's or wind's) that presses more
      else
        for (const auto& u : k.value("upper", json::array())) pull += u.value("kn", 0.0);
      most = std::max(most, -pull);
    }
    // joint1 works from the walls' 許容せん断耐力: the most the walls can put in, for the earthquake and the wind alike.
    if (c.contains("column") && c.at("column").is_string()) out["member:" + c.at("column").get<std::string>() + "@" + std::to_string(c.value("storey", 1))] = {most, most, {}, {}};
  }
  return out;
}

Result<std::string> postCheckText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  const json e = json::parse(edit, nullptr, false);
  if (!e.is_object()) return R::failure("柱の軸力と座屈の入力は object です（snow・column_timber・live・wind・bearing・tenon・columns）");
  json all = inputOf(document);
  const auto line = [](const std::string& s) { return !s.empty() && s.size() <= 300 && s.find('\n') == std::string::npos; };
  const auto known = [](const json& j, const std::vector<std::string>& keys, const std::string& where) -> std::string {
    for (const auto& [k, v] : j.items())
      if (std::find(keys.begin(), keys.end(), k) == keys.end()) return where + "に「" + k + "」という項目はありません";
    return {};
  };
  const auto within = [](const json& j, const char* key, double low, double high) {
    const auto v = numberIn(j, key);
    return v && std::isfinite(*v) && *v >= low && *v <= high;
  };
  if (const auto w = known(e, {"snow", "column_timber", "live", "wind", "bearing", "tenon", "columns"}, "柱の軸力と座屈の入力"); !w.empty()) return R::failure(w);
  for (const char* part : {"snow", "column_timber", "live", "wind", "tenon"}) {
    if (!e.contains(part)) continue;
    const json& j = e.at(part);
    const std::string name = part;
    if (j.is_null() || (j.is_object() && j.empty())) {
      all.erase(name);
      continue;
    }
    if (!j.is_object()) return R::failure(name + " は object です");
    if (name == "snow") {
      if (const auto w = known(j, {"region", "depth_cm", "unit_n_m2_cm", "source"}, "積雪"); !w.empty()) return R::failure(w);
      if (j.contains("region") && j.at("region") != "general" && j.at("region") != "heavy") return R::failure("積雪：region は general（多雪区域でない）か heavy（多雪区域）です");
      if (j.contains("depth_cm") && !within(j, "depth_cm", 0.1, 1000)) return R::failure("積雪：垂直積雪量は 0 より大きく 1,000 cm 以下です");
      if (j.contains("depth_cm") && *numberIn(j, "depth_cm") < 5) return R::failure("積雪：垂直積雪量は cm で入れます（5 cm 未満は、m の値を入れた時に多い間違いです）");
      if (j.contains("unit_n_m2_cm") && !within(j, "unit_n_m2_cm", stringIn(j, "region") == "heavy" ? 0.1 : 20, 100))
        return R::failure("積雪：単位荷重は 1 cm ごとに 20 N/㎡ 以上、100 以下です（令第86条第2項。異なる定めは多雪区域だけ）");
      if ((j.contains("depth_cm") || j.contains("unit_n_m2_cm")) && !line(stringIn(j, "source"))) return R::failure("積雪：値の出典（特定行政庁の規則・細則）が要ります（1行、100 字まで）");
    } else if (name == "column_timber") {
      if (const auto w = known(j, {"row", "fc", "ft", "fb", "source"}, "柱の材"); !w.empty()) return R::failure(w);
      if (j.contains("row")) {
        const auto* row = timberStrengthRow(stringIn(j, "row"));
        if (!row || row->fc <= 0) return R::failure("柱の材：「" + stringIn(j, "row") + "」は、圧縮の基準強度のある行ではありません（beam_timber の table の id）");
        if (j.contains("fc") || j.contains("ft") || j.contains("fb")) return R::failure("柱の材：行か、自分の値と出典か、どちらか一方を入れます");
      } else {
        if (!within(j, "fc", 0.1, 200) || (j.contains("ft") && !within(j, "ft", 0.1, 200)) || (j.contains("fb") && !within(j, "fb", 0.1, 200))) return R::failure("柱の材：fc・ft・fb は 0 より大きく 200 以下の N/mm² です（fc は要ります）");
        if (!line(stringIn(j, "source"))) return R::failure("柱の材：基準強度の出典が要ります（1行、100 字まで）");
      }
    } else {
      if (name == "live") {
        if (const auto w = known(j, {"n_m2", "source"}, "床の積載"); !w.empty()) return R::failure(w);
        if (!within(j, "n_m2", 100, 20000)) return R::failure("床の積載：n_m2 は 100 以上 20,000 以下の N/㎡ です（100 未満は、kN/㎡ の値を入れた時に多い間違いです）");
      } else if (name == "wind") {
        if (const auto w = known(j, {"q_n_m2", "cf", "increase", "source"}, "面外の風"); !w.empty()) return R::failure(w);
        if (!within(j, "q_n_m2", 100, 20000)) return R::failure("面外の風：速度圧 q_n_m2 は 100 以上 20,000 以下の N/㎡ です（100 未満は、kN/㎡ の値を入れた時に多い間違いです）");
        if (j.contains("cf") && !within(j, "cf", 0.1, 3)) return R::failure("面外の風：風力係数 cf は 0.1〜3 です");
        if (j.contains("increase") && !within(j, "increase", 1, 3)) return R::failure("面外の風：割増し increase は 1〜3 です");
      } else {
        if (const auto w = known(j, {"area_mm2", "source"}, "ほぞ穴"); !w.empty()) return R::failure(w);
        if (!within(j, "area_mm2", 0, 1e6)) return R::failure("ほぞ穴：area_mm2 は 0 以上の mm² です（穴が無い時は 0）");
      }
      if (!line(stringIn(j, "source"))) return R::failure((name == "live" ? "床の積載" : name == "wind" ? "面外の風" : "ほぞ穴") + std::string("：出典が要ります（1行、100 字まで）"));
    }
    all[name] = j;
  }
  if (e.contains("bearing")) {
    const json& j = e.at("bearing");
    if (j.is_null()) all.erase("bearing");
    else {
      if (!j.is_object()) return R::failure("めり込みの材（bearing）は {sill, beam} の object です");
      if (const auto w = known(j, {"sill", "beam"}, "めり込みの材"); !w.empty()) return R::failure(w);
      for (const auto& [k, v] : j.items()) {
        const std::string name = k == "sill" ? "めり込みの材（土台）" : "めり込みの材（梁）";
        if (v.is_null() || (v.is_object() && v.empty())) {
          if (all.contains("bearing")) all["bearing"].erase(k);
          continue;
        }
        if (!v.is_object()) return R::failure(name + "は {fcv, source} の object です");
        if (const auto w = known(v, {"fcv", "source"}, name); !w.empty()) return R::failure(w);
        if (!within(v, "fcv", 0.1, 100)) return R::failure(name + "：めり込みの基準強度 fcv は 0 より大きく 100 以下の N/mm² です");
        if (!line(stringIn(v, "source"))) return R::failure(name + "：基準強度の出典が要ります（1行、100 字まで）");
        all["bearing"][k] = v;
      }
      if (all.contains("bearing") && all.at("bearing").empty()) all.erase("bearing");
    }
  }
  if (e.contains("columns")) {
    const json& j = e.at("columns");
    if (j.is_null()) all.erase("columns");
    else {
      if (!j.is_object()) return R::failure("柱ごとの入力（columns）は {鍵: {...}} の object です");
      std::set<std::string> members;
      for (const auto& o : document.objects()) {
        const auto kind = o.attributes.find("kind");
        if (kind != o.attributes.end() && kind->second != "column" && kind->second != "through_column") continue;
        members.insert(o.id);
        if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end()) members.insert(k->second);
      }
      for (const auto& [key, v] : j.items()) {
        const bool kept = all.contains("columns") && all.at("columns").contains(key);
        if (v.is_null() || (v.is_object() && v.empty())) {
          if (kept) all["columns"].erase(key);
          continue;
        }
        const auto colon = key.find(':');
        const std::string whole = colon == std::string::npos ? "" : key.substr(colon + 1), bare = whole.substr(0, whole.rfind('@'));
        const std::string at = whole.size() > bare.size() ? whole.substr(bare.size() + 1) : "1";
        const bool storeyOk = !at.empty() && at.size() <= 2 && at.find_first_not_of("0123456789") == std::string::npos;
        const bool role = key.rfind("role:", 0) == 0 && (bare == "column" || bare == "through_column") && storeyOk;
        const bool member = key.rfind("member:", 0) == 0 && (kept || members.count(whole) || (members.count(bare) && storeyOk));
        if (!role && !member) return R::failure("柱ごとの入力「" + key + "」：member:<柱の id か frame_key> か role:column・role:through_column（後ろに @階 の番号を付けられます）で書きます");
        const std::string name = "柱ごとの入力「" + key + "」";
        if (!v.is_object()) return R::failure(name + "は object です");
        std::vector<std::string> names{"wet", "source"};
        for (const auto& c : columnValues()) names.push_back(c.key);
        if (const auto w = known(v, names, name); !w.empty()) return R::failure(w);
        for (const auto& c : columnValues())
          if (v.contains(c.key) && !within(v, c.key, c.low, c.high)) return R::failure(name + "：" + c.name + " は " + num(c.low, c.low == 0.05 ? 2 : 0) + "〜" + num(c.high, 0) + " の数です");
        if (v.contains("wet") && !v.at("wet").is_boolean()) return R::failure(name + "：wet は true か false です");
        if (v.size() == (v.contains("source") ? 1u : 0u)) return R::failure(name + "に値がありません");
        if (!line(stringIn(v, "source"))) return R::failure(name + "：出典（どの計算・どの図か）が要ります（1行、100 字まで）");
        all["columns"][key] = v;
      }
      if (all.contains("columns") && all.at("columns").empty()) all.erase("columns");
    }
  }
  return R(all.dump());
}

Status setPostCheck(Modeler& modeler, const std::string& text) {
  return modeler.setProjectOutlineData("post_check", text, "", "", "柱の軸力と座屈の入力");
}

std::string postChecks(const Document& document, const PostSources& sources) {
  json input = inputOf(document);
  const json own = input;
  // Lane link1: the snow and the columns' timber typed in 柱と梁の検定 (member1, the same shape) stand here too.
  if (const json members = json::parse(document.settings().memberCheck, nullptr, false); members.is_object())
    for (const char* key : {"snow", "column_timber"})
      if (!input.contains(key) && members.contains(key)) input[key] = members.at(key);
  const ColumnAxials axials = columnAxials(document);
  // Lane struct1: read as 柱と梁の検定 reads them (one function: only a confirmed value decides the region; glulam bends the weaker way).
  const MemberSnow snow = snowFrom(document, input.dump(), "柱の軸力と座屈");
  // (a 通し柱 of another 構造材料 than the 柱: its own, structaudit1)
  const ColumnTimber ofColumns = columnTimberFrom(document, input.dump(), "柱の軸力と座屈"), ofThrough = columnTimberFrom(document, input.dump(), "柱の軸力と座屈", "through_column");
  const auto cases = casesFor(snow.region);
  const auto sillTimber = sillBearing(document);
  const auto beamTimbers = beamTimberOf(document);
  std::optional<double> sillFcv;
  const json wind = input.value("wind", json::object());
  const auto q = numberIn(wind, "q_n_m2") ? numberIn(wind, "q_n_m2") : sources.windQNm2;
  const std::string openness = windLoadInputsOf(document).openness;  // lane structfig1
  const double cf = numberIn(wind, "cf").value_or(windWallCf(openness)), increase = numberIn(wind, "increase").value_or(1.0);
  const auto tenon = numberIn(input.value("tenon", json::object()), "area_mm2");
  const json zero{{"within", 0}, {"over", 0}, {"not_evaluated", 0}};
  json out{{"notice", "参考値です。構造計算書ではなく、適合・合格の判定ではありません"},
           {"columns", json::array()},
           {"bearings", json::array()},
           {"member_forces", json::object()},
           {"counts", {{"columns", zero}, {"bearings", zero}}},
           {"input", own}};
  std::vector<std::string> missing;

  // A load that did not arrive could be any column's: no G + P of the model is sure then.
  const double gap = std::abs(axials.applied.g + axials.applied.p - axials.arrived.g - axials.arrived.p);
  double liftGap = 0;
  for (std::size_t w = 0; w < 4; ++w) liftGap = std::max(liftGap, std::abs(axials.applied.liftM2[w] - axials.arrived.liftM2[w]));
  const bool lost = gap >= 1.0 || liftGap >= 0.01 || std::abs(axials.applied.snowM2 - axials.arrived.snowM2) >= 0.01 || std::abs(axials.applied.floorM2 - axials.arrived.floorM2) >= 0.01;
  for (const ColumnAxial& c : axials.columns) {
    const auto keys = keysOf(c);
    const ColumnTimber& timber = c.kind == "through_column" ? ofThrough : ofColumns;
    const std::string key = "member:" + (c.key.empty() ? c.id : c.key) + "@" + std::to_string(c.storey);
    const std::string name = c.kind == "through_column" ? "通し柱" : "柱";
    const std::string place = std::to_string(c.storey) + " 階 " + name + "（X " + num(c.x, 0) + "・Y " + num(c.y, 0) + "）";
    const auto given = [&](const char* what) { return givenFor(input, keys, what); };
    const bool wet = wetFor(input, keys);

    // the loads
    Force gp, s;
    const double modelGp = (c.sum.g + (std::max)(0.0, c.sum.p)) / 1000;  // a live load that lifts by the lever may not be there
    if (const auto v = given("gp_kn")) gp = {v->value, "given", {}};
    else {
      gp = {modelGp, "model", c.missing};
      if (lost) once(gp.missing, "軸力の流れ（梁に載せた荷重の一部が、柱の足まで着いていません。gp_kn で入れます）");
    }
    if (const auto v = given("s_kn")) s = {v->value, "given", {}};
    else if (c.sum.snowM2 <= 1e-9) s = {0, "model", {}};
    else if (snow.load) s = {c.sum.snowM2 * snow.load->perM2 / 1000, "model", {}};
    else s = {0, "", {snow.missing}};
    // Lane structfig1 (docs/406 その 41): the wind that presses the roof down, by the same way as the roof's weight. -1: every way of the wind.
    const auto roofPress = [&](int axis) -> Force {
      if (const auto v = given("roof_press_kn")) return {v->value, "given", {}};
      double most = 0;
      for (std::size_t way = 0; way < 4; ++way)
        if (axis < 0 || static_cast<int>(way / 2) == axis) most = std::max(most, c.sum.pressM2[way]);
      if (most <= 1e-9 && axials.roofRead) return {0, "model", {}};
      if (!axials.roofRead) return {0, "", {"屋根を押す風の軸力（モデルに屋根がありません。屋根を描くか、柱ごとの値の「屋根を押す風 kN」で入れます）"}};
      if (!q) return {0, "", {"速度圧 q（wind：令第87条の計算から）"}};
      return {most * *q / 1000, "model", {}};
    };
    // The least the vertical loads alone can come to: a live load or a snow that lifts by the lever is there, one that presses is not needed for it.
    const auto least = [&](const Case& k) {
      const double snowKn = given("s_kn") || !snow.load ? 0 : (std::min)(0.0, c.sum.snowM2) * snow.load->perM2 / 1000;
      return (gp.from == "given" ? gp.kn : (c.sum.held() + (std::min)(0.0, c.sum.p)) / 1000) + k.s * snowKn;
    };
    const PostLateral* port = nullptr;
    for (const auto& k : keys)
      if (const auto it = sources.lateral.find(k); it != sources.lateral.end() && !port) port = &it->second;
    // Lane structfig1: has the 引抜き's chapter judged the 金物 for this case's vertical loads? The wind on a face pulls nothing by itself: G + P (+ 0.35S).
    const auto jointOpen = [&](const Case& k) {
      const std::string id = *k.id ? k.id : k.s > 0 ? "long_snow" : "long_always";
      for (const auto& name : keys)
        if (const auto it = sources.jointsJudged.find(name); it != sources.jointsJudged.end() && it->second.count(id)) return false;
      return true;
    };
    const auto lateral = [&](const std::string& load, bool foot) -> Force {
      const bool k = lateralName(load);
      if (foot) {
        if (const auto v = given(k ? "k_foot_kn" : "w_foot_kn")) return {v->value, "given", {}};
      }
      if (const auto v = given(k ? "k_kn" : "w_kn")) return {v->value, "given", {}};
      if (port) {
        if (foot && (k ? port->kFootKn : port->wFootKn)) return {std::max(0.0, *(k ? port->kFootKn : port->wFootKn)), "lane", {}};
        if (k ? port->kKn : port->wKn) return {std::max(0.0, *(k ? port->kKn : port->wKn)), "lane", {}};
      }
      return {0, "", {k ? "地震時に壁が柱へ入れる圧縮（k_kn：接合部・鉛直構面の計算から）" : "暴風時に壁が柱へ入れる圧縮（w_kn：接合部・鉛直構面の計算から）"}};
    };
    // N of one combination
    const auto total = [&](const Case& k, bool foot, std::vector<std::string>& lacks, std::string& text, int windAxis = -1) {
      double n = gp.kn;
      text = "N ＝ " + num(gp.kn, 2);
      for (const auto& m : gp.missing) once(lacks, m);
      if (k.s > 0) {
        n += k.s * s.kn;
        text += " ＋ " + (k.s == 1 ? std::string() : num(k.s, 2) + "×") + num(s.kn, 2);
        for (const auto& m : s.missing) once(lacks, m);
        if (snow.region.empty() && k.s < 1) once(lacks, snow.regionMissing + "（令第86条第2項）");
      }
      if (*k.lateral) {
        const Force l = lateral(k.lateral, foot);
        n += l.kn;
        text += " ＋ " + num(l.kn, 2);
        for (const auto& m : l.missing) once(lacks, m);
      }
      bool pressed = false;
      if ((std::string(k.lateral) == "w" || windAxis >= 0) && n > -kPulledKn) {  // (a column that is pulled gets no help from it)
        const Force roof = roofPress(windAxis);
        n += roof.kn;
        pressed = roof.kn > 0;
        if (pressed) text += " ＋ 屋根を押す風 " + num(roof.kn, 2);
        for (const auto& m : roof.missing) once(lacks, m);
      }
      text += (*k.lateral || k.s > 0 || pressed ? " ＝ " + num(n, 2) : std::string()) + " kN";
      return n;
    };

    // the section
    const auto gx = given("length_x_mm"), gy = given("length_y_mm");
    const double lx = gx ? gx->value : c.freeX, ly = gy ? gy->value : c.freeY;
    const double sx = lx / (c.widthX / std::sqrt(12.0)), sy = ly / (c.widthY / std::sqrt(12.0)), slender = std::max(sx, sy);
    const double eta = bucklingFactor(slender);
    const auto keep = given("section_factor");
    const double area = c.widthX * c.widthY * (keep ? keep->value : 1.0);
    const std::string slenderText = "λ ＝ " + num(sx >= sy ? lx : ly, 0) + " ÷ (" + num(sx >= sy ? c.widthX : c.widthY, 0) + "/√12) ＝ " + num(slender, 1) + "、座屈の低減 η ＝ " + num(eta, 3);

    json row{{"id", c.id}, {"key", key}, {"kind", c.kind}, {"name", name}, {"storey", c.storey}, {"at", {cut(c.x, 1), cut(c.y, 1)}}, {"place", place},
             {"section", num(c.widthX, 0) + "×" + num(c.widthY, 0)}, {"width_x_mm", cut(c.widthX, 1)}, {"width_y_mm", cut(c.widthY, 1)}, {"length_mm", cut(c.lengthMm, 1)}, {"free_x_mm", cut(lx, 1)}, {"free_y_mm", cut(ly, 1)},
             {"slenderness", cut(slender, 2)}, {"buckling_factor", cut(eta, 4)}, {"wet", wet}, {"slenderness_text", slenderText}};
    json parts = json::array();
    std::string sum;
    for (const auto& p : c.parts) {
      parts.push_back({{"from", p.from}, {"id", p.id}, {"z_mm", cut(p.zMm, 1)}, {"g_kn", cut(p.load.g / 1000, 3)}, {"p_kn", cut(p.load.p / 1000, 3)}, {"snow_m2", cut(p.load.snowM2, 3)}});
      sum += (sum.empty() ? "" : " ＋ ") + p.from + " " + num((p.load.g + p.load.p) / 1000, 2);
    }
    row["axial"] = {{"g_kn", cut(c.sum.g / 1000, 3)}, {"p_kn", cut(c.sum.p / 1000, 3)}, {"gp_kn", cut(gp.kn, 3)}, {"snow_m2", cut(c.sum.snowM2, 3)},
                    {"open_kn", cut((std::max)(0.0, c.sum.gapG) / 1000, 3)}, {"press_cf_m2", axials.roofRead ? json{cut(c.sum.pressM2[0], 4), cut(c.sum.pressM2[1], 4), cut(c.sum.pressM2[2], 4), cut(c.sum.pressM2[3], 4)} : json(nullptr)},
                    {"lift_cf_m2", axials.liftKnown ? json{cut(c.sum.liftM2[0], 4), cut(c.sum.liftM2[1], 4), cut(c.sum.liftM2[2], 4), cut(c.sum.liftM2[3], 4)} : json(nullptr)},
                    {"s_kn", s.missing.empty() ? json(cut(s.kn, 3)) : json(nullptr)}, {"parts", parts}, {"from", gp.from}, {"missing", gp.missing},
                    {"text", (gp.from == "given" ? "入力の G＋P " + num(gp.kn, 2) + " kN（出典：" + given("gp_kn")->source + "）。モデルから：" : std::string("G＋P ＝ ")) +
                                 (sum.empty() ? "0" : sum) + " ＝ " + num(modelGp, 2) + " kN"}};
    json force{{"source", gp.from == "given" ? "入力" : "柱の軸力の集計（post2）"}};
    if (gp.missing.empty()) force["gp"] = {{"n_kn", cut(gp.kn, 3)}};
    if (s.missing.empty()) force["s"] = {{"n_kn", cut(s.kn, 3)}};
    for (const char* l : {"k", "w"})
      if (const Force f = lateral(l, false); f.missing.empty()) {
        const Force roof = lateralName(l) ? Force{} : roofPress(-1);  // W: the walls' and the roof's
        if (roof.missing.empty()) force[l] = {{"n_kn", cut(f.kn + roof.kn, 3)}, {"walls_kn", cut(f.kn, 3)}, {"roof_kn", cut(roof.kn, 3)}};
      }
    out["member_forces"][key] = force;

    Tally tally;
    json rows = json::array();
    const auto check = [&](const Case& k, json c1, double n, std::vector<std::string> lacks, std::string text, double mKnm, double zMm3, double depth) {
      c1["n_kn"] = cut(n, 3);
      std::optional<double> ratio;
      const bool pulled = n < -kPulledKn, vertical = !*k.lateral;
      const bool mayLift = vertical && !pulled && least(k) < -kPulledKn;  // the live load or the snow lifts it, though G alone presses
      if (mayLift) {
        if (jointOpen(k)) once(lacks, kPulledAlways);
        c1["lift_kn"] = cut(-least(k), 3);
      }
      if (pulled && !lacks.empty()) {  // what is missing may press it down again: neither 圧縮 nor 引張り is said
        if (vertical) once(lacks, kPulledAlways);
        text += "。分かっている分だけでは、引き上げる側 " + num(-n, 2) + " kN";
      } else if (pulled) {
        // No 圧縮 and so no ratio of it. With the walls' push known the 引抜き's chapters have the same G in their T; for the vertical loads alone
        // the timber's own 引張り is here, the 土台 and its bolts in SillCheck.h, and the 金物 in JointCheck.h.
        const double up = -(vertical ? (std::min)(n, least(k)) : n);
        c1["kind"] = "tension", c1["pull_kn"] = cut(up, 3);
        text += "。引張り " + num(up, 2) + " kN（圧縮の検定は無し" + (up > -n + kPulledKn ? "。引き上げる積載・積雪も足した値）" : "）");
        if (!vertical) {
          c1["status"] = "not_needed", c1["missing"] = json::array(), c1["ratio"] = nullptr;
          c1["text"] = text + "。引抜きは「柱頭・柱脚と筋かい端部」と「土台とアンカーボルト」で、壁の引抜き力に足して見ます";
          rows.push_back(c1);
          return;
        }
        c1["lift_kn"] = cut(up, 3);
        const double factor = allowableFactor(k.shortTerm, k.snowTime, wet);
        double sum = 0;
        bool whole = true;  // every part of the sum is known
        if (!keep) once(lacks, kPulledNet);
        if (!timber.why.empty()) once(lacks, timber.why), whole = false;
        else if (timber.ft <= 0) once(lacks, kPulledFt), whole = false;
        else {
          const double ft = factor * timber.ft, stress = up * 1000 / area;
          sum = stress / ft;
          c1["tension"] = {{"stress", cut(stress, 3)}, {"allowable", cut(ft, 3)}, {"ratio", cut(sum, 3)}};
          text += "。σt ＝ T/A ＝ " + num(stress, 2) + "、ft ＝ " + num(factor, 3) + "×" + num(timber.ft, 1) + " ＝ " + num(ft, 2) + " N/mm²、比 " + num(cut(sum, 3), 2);
        }
        if (zMm3 > 0) {
          if (timber.why.empty() && timber.fb <= 0) once(lacks, "柱の材の曲げの基準強度 Fb"), whole = false;
          else if (timber.why.empty()) {
            const double fb = factor * timber.fbAt(depth), bend = mKnm * 1e6 / zMm3;
            c1["bending"] = {{"stress", cut(bend, 3)}, {"allowable", cut(fb, 3)}, {"ratio", cut(bend / fb, 3)}};
            text += "。σb ＝ M/Z ＝ " + num(bend, 2) + "、fb ＝ " + num(fb, 2) + "、比 " + num(cut(bend / fb, 3), 2);
            sum += bend / fb;
            if (whole) c1["combined"] = cut(sum, 3), text += "。合わせて " + num(cut(sum, 3), 2);
          }
        } else if (jointOpen(k)) once(lacks, kPulledAlways);
        if (whole || sum > 1 + 1e-9) ratio = sum;  // a part alone tells only that it is over
      } else {
        once(lacks, timber.why);
      }
      if (!pulled && timber.why.empty()) {
        const double factor = allowableFactor(k.shortTerm, k.snowTime, wet), fk = eta * factor * timber.fc, stress = n * 1000 / area;
        ratio = stress / fk;
        c1["compression"] = {{"stress", cut(stress, 3)}, {"allowable", cut(fk, 3)}, {"ratio", cut(*ratio, 3)}};
        text += "。σc ＝ N/A ＝ " + num(stress, 2) + "、fk ＝ η·fc ＝ " + num(eta, 3) + "×" + num(factor, 3) + "×" + num(timber.fc, 1) + " ＝ " + num(fk, 2) + " N/mm²、比 " + num(cut(*ratio, 3), 2);
        if (zMm3 > 0) {
          if (timber.fb <= 0) once(lacks, "柱の材の曲げの基準強度 Fb");
          else {
            const double fb = factor * timber.fbAt(depth), bend = mKnm * 1e6 / zMm3;
            c1["bending"] = {{"stress", cut(bend, 3)}, {"allowable", cut(fb, 3)}, {"ratio", cut(bend / fb, 3)}};
            text += "。σb ＝ M/Z ＝ " + num(bend, 2) + "、fb ＝ " + num(fb, 2) + "、比 " + num(cut(bend / fb, 3), 2);
            *ratio += bend / fb;
            c1["combined"] = cut(*ratio, 3);
            text += "。合わせて " + num(cut(*ratio, 3), 2);  // (as the tables, which round what is kept)
          }
        }
      }
      if (mayLift) {  // the timber's 引張り at that time, beside its 圧縮 at the other
        if (!keep) once(lacks, kPulledNet);
        if (timber.why.empty() && timber.ft <= 0) once(lacks, kPulledFt);
        else if (timber.why.empty()) {
          const double factor = allowableFactor(k.shortTerm, k.snowTime, wet), ft = factor * timber.ft, stress = -least(k) * 1000 / area;
          double sum = stress / ft;
          c1["tension"] = {{"stress", cut(stress, 3)}, {"allowable", cut(ft, 3)}, {"ratio", cut(sum, 3)}};
          if (zMm3 > 0 && timber.fb > 0) sum += mKnm * 1e6 / zMm3 / (factor * timber.fbAt(depth));
          text += "。引き上げる時は " + num(-least(k), 2) + " kN、σt ＝ " + num(stress, 2) + "、ft ＝ " + num(ft, 2) + " N/mm²、" + (zMm3 > 0 ? "曲げと合わせて " : "比 ") + num(cut(sum, 3), 2);
          ratio = (std::max)(ratio.value_or(0.0), sum);
        }
      }
      tally.take(c1, ratio, lacks);
      if (!lacks.empty()) text += (c1["status"] == "over" ? "。分かっている分だけで 1 を超えます。無い物：" : "。未評価：") + joined(lacks);
      c1["text"] = text;
      rows.push_back(c1);
    };
    for (const Case& k : cases) {
      std::vector<std::string> lacks;
      std::string text;
      const double n = total(k, false, lacks, text);
      check(k, {{"case", k.id}, {"label", k.label}, {"formula", k.formula}, {"term", k.shortTerm ? "short" : "long"}}, n, lacks, text, 0, 0, 0);
    }
    // the wind on the outer wall's face
    row["face"] = json::array();
    const auto width = given("wind_width_mm");
    const auto wide = sources.faceWidth.find(key);  // lane windbeam1: a 通し柱 holds the 耐風梁 on its two sides too
    row["section_factor"] = keep ? keep->value : 1.0;
    const bool unread = c.faceX <= 0 && c.faceY <= 0 && !c.faceNotes.empty();
    for (const bool alongX : {true, false}) {
      double model = alongX ? c.faceX : c.faceY;
      if (model <= 0 && !unread) continue;
      const double held = wide == sources.faceWidth.end() ? 0 : alongX ? wide->second.first : wide->second.second;
      const bool byBeam = !width && held > model + 0.5;
      if (byBeam) model = held;
      if (width && width->value <= 0) continue;  // the person: no wind on it
      const double b = width ? width->value : model, length = alongX ? lx : ly;
      Case k = snow.region == "general" ? Case{"", "", "G＋P＋W", true, false, 0, ""} : Case{"", "", "G＋P＋0.35S＋W", true, false, 0.35, ""};
      std::vector<std::string> lacks;
      std::string text;
      const double n = total(k, false, lacks, text, alongX ? 0 : 1);
      if (!width)
        for (const auto& m : c.faceNotes) once(lacks, m);
      if (!q) once(lacks, "速度圧 q（wind：令第87条の計算から）");
      const double m = q ? faceWindMomentKnm(*q, cf, b, length) * increase : 0;
      const double depth = alongX ? c.widthX : c.widthY, z = (alongX ? c.widthY : c.widthX) * depth * depth / 6 * (keep ? keep->value : 1.0);
      const std::string dir = alongX ? "X" : "Y";
      if (q)
        text += "。M ＝ q·Cf·B·l²/8 ＝ " + num(*q, 0) + "×" + num(cf, 2) + "×" + num(b / 1000, 3) + "×" + num(length / 1000, 3) + "²/8" + (increase > 1 ? "×" + num(increase, 2) : "") + " ＝ " + num(m, 3) + " kN·m";
      row["face"].push_back({{"wind", dir}, {"width_mm", cut(b, 1)}, {"length_mm", cut(length, 1)}, {"m_knm", q ? json(cut(m, 4)) : json(nullptr)}, {"from", width ? "given" : byBeam ? "wind_beams" : "model"}});
      if (byBeam) text += "。風を受ける幅は、" + sources.faceWidthSource;
      check(k, {{"case", alongX ? "face_wind_x" : "face_wind_y"}, {"label", "短期・面外の風（" + dir + " 方向）"}, {"formula", k.formula}, {"term", "short"}, {"m_knm", q ? json(cut(m, 4)) : json(nullptr)}}, n, lacks,
            text, m, z, depth);
    }
    if (slender > kMaxSlenderness + 1e-6) {
      json c1{{"case", "slenderness"}, {"label", "有効細長比"}, {"formula", "λ ≦ 150"}, {"term", "always"}, {"n_kn", nullptr}, {"text", slenderText + "。令第43条第6項の 150 を超えます"}};
      tally.take(c1, slender / kMaxSlenderness, {});
      rows.push_back(c1);
    }
    row["cases"] = rows;
    row["status"] = tally.status(), row["worst"] = tally.row, row["missing"] = tally.missing;
    row["text"] = row["axial"]["text"].get<std::string>() + "。" + slenderText;
    for (const auto& m : tally.missing) once(missing, m);
    out["counts"]["columns"][tally.status()] = out["counts"]["columns"][tally.status()].get<int>() + 1;
    out["columns"].push_back(row);

    // ---- めりこみ under its foot
    if (c.foot != "sill" && c.foot != "beam") continue;
    const bool sill = c.foot == "sill";
    const double a = c.footAlongX ? c.widthX : c.widthY, across = std::min(c.footAlongX ? c.widthY : c.widthX, c.footWidthMm);
    const auto own = given("foot_area_mm2");
    const double ae = own ? own->value : a * across - tenon.value_or(0);
    const json bearing = input.value("bearing", json::object()).value(sill ? "sill" : "beam", json::object());
    std::optional<double> fcv = numberIn(bearing, "fcv");
    std::string fcvFrom = fcv ? "入力の値（出典：" + stringIn(bearing, "source") + "）" : std::string();
    if (!fcv && sill && sillTimber) fcv = sillTimber->fcv, fcvFrom = sillTimber->from;  // lane struct1: the same timber, given once
    if (!fcv && !sill)
      if (const Object* under = document.find(c.footId))
        if (const auto known = beamBearing(beamTimbers, under->attributes.count("kind") ? under->attributes.at("kind") : std::string())) fcv = known->fcv, fcvFrom = known->from;
    json b{{"id", c.id}, {"key", key}, {"storey", c.storey}, {"place", place}, {"on", c.foot}, {"on_name", sill ? "土台" : "梁"}, {"on_id", c.footId}, {"fcv", fcv ? json(*fcv) : json(nullptr)}, {"fcv_from", fcvFrom}};
    if (sill && fcv) sillFcv = fcv;
    b["area"] = {{"a_mm", cut(a, 1)}, {"b_mm", cut(across, 1)}, {"tenon_mm2", tenon ? json(*tenon) : json(nullptr)}, {"ae_mm2", cut(ae, 1)}, {"from", own ? "given" : "model"},
                 {"text", own ? "Ae ＝ " + num(ae, 0) + " mm²（入力。出典：" + own->source + "）"
                              : "Ae ＝ " + num(a, 0) + "×" + num(across, 0) + (tenon ? " − ほぞ穴 " + num(*tenon, 0) : std::string("（ほぞ穴の面積が未入力）")) + " ＝ " + num(ae, 0) + " mm²"}};
    Tally t;
    json list = json::array();
    for (const Case& k : cases) {
      std::vector<std::string> lacks;
      std::string text;
      const double n = total(k, true, lacks, text);
      if (!own && !tenon) once(lacks, "柱脚のほぞ穴の面積（tenon。無い時は 0）");
      if (!fcv) once(lacks, sill ? "土台のめり込みの基準強度 Fcv（bearing.sill：告示第1024号 第三）" : "梁のめり込みの基準強度 Fcv（bearing.beam：告示第1024号 第三）");
      if (ae <= 0) once(lacks, "めり込みの面積が 0 以下です（ほぞ穴の面積を確かめます）");
      json c1{{"case", k.id}, {"label", k.label}, {"formula", k.formula}, {"term", k.shortTerm ? "short" : "long"}, {"n_kn", cut(n, 3)}};
      std::optional<double> ratio;
      if (ae > 0) {
        const double stress = (std::max)(0.0, n) * 1000 / ae;  // lifted: nothing presses there (the pull is told of the column)
        c1["stress"] = cut(stress, 3);
        text += n < -kPulledKn ? std::string("。柱が浮く側なので、めり込みは生じません") : "。σ ＝ N/Ae ＝ " + num(stress, 2) + " N/mm²";
        if (fcv) {
          const double factor = bearingFactor(sill, k.shortTerm, k.snowTime, wet), allow = factor * *fcv;
          ratio = stress / allow;
          c1["allowable"] = cut(allow, 3);
          text += "、許容 " + num(factor, 3) + "×" + num(*fcv, 1) + " ＝ " + num(allow, 2) + "、比 " + num(*ratio, 2) + "（Fcv：" + fcvFrom + "）";
        }
      }
      t.take(c1, ratio, lacks);
      if (!lacks.empty()) text += (c1["status"] == "over" ? "。分かっている分だけで 1 を超えます。無い物：" : "。未評価：") + joined(lacks);
      c1["text"] = text;
      list.push_back(c1);
    }
    b["cases"] = list, b["status"] = t.status(), b["worst"] = t.row, b["missing"] = t.missing;
    for (const auto& m : t.missing) once(missing, m);
    out["counts"]["bearings"][t.status()] = out["counts"]["bearings"][t.status()].get<int>() + 1;
    out["bearings"].push_back(b);
  }

  out["balance"] = {{"applied_g_kn", cut(axials.applied.g / 1000, 3)}, {"applied_p_kn", cut(axials.applied.p / 1000, 3)}, {"applied_snow_m2", cut(axials.applied.snowM2, 3)},
                    {"arrived_g_kn", cut(axials.arrived.g / 1000, 3)}, {"arrived_p_kn", cut(axials.arrived.p / 1000, 3)}, {"arrived_snow_m2", cut(axials.arrived.snowM2, 3)},
                    {"straight_kn", cut(axials.straightKn, 3)}, {"ok", !lost},
                    {"floor", {{"floor_m2", cut(axials.floorM2, 2)}, {"short_m2", cut(axials.floorOnNoneM2, 2)}, {"twice_m2", cut(axials.floorTwiceM2, 2)}, {"law_m2", cut(axials.floorLawM2, 2)},
                               {"on_beams_m2", cut(axials.applied.floorM2, 2)}, {"at_feet_m2", cut(axials.arrived.floorM2, 2)},
                               {"balanced", axials.floorOnNoneM2 <= 0.05 && axials.floorLawM2 - axials.arrived.floorM2 <= 0.05}}},
                    {"text", "梁に載せた G＋P " + num((axials.applied.g + axials.applied.p) / 1000, 2) + " kN、いちばん下の柱の足に着いた G＋P " + num((axials.arrived.g + axials.arrived.p) / 1000, 2) +
                                 " kN（" + (!lost ? "合っています" : "合っていません：どこかで抜けています") + "）。ほかに土台へ直接乗る壁 " + num(axials.straightKn, 2) + " kN。上の階の床 " + num(axials.floorM2, 2) + " ㎡ のうち、どの梁にも載っていない床 " + num(axials.floorOnNoneM2, 2) + " ㎡。家全体では、法の床面積 " + num(axials.floorLawM2, 2) + " ㎡ に対し、柱の足に着いた床 " + num(axials.arrived.floorM2, 2) + " ㎡（階段を含む）"}};
  std::vector<std::string> assumptions = axials.assumptions;
  for (const char* a : {
           "座屈：両端ピン（座屈長さ＝横架材の相互間）。通し柱は、階の床の高さでその向きの梁か床板が付く時だけそこで止まると見て、付かない向き（吹抜け）は全長です。λ は X・Y の大きい方",
           "面外の風：外壁に面する柱が、隣の柱との間の半分ずつの風を単純梁で受けます。間柱・直交する壁の助けは入れていません（柱に厳しい側）。壁の耐力から入る圧縮とは同時に足していません",
           "暴風時の軸力には、屋根を押す風（平成12年告示第1454号 第三 表三の正の係数から、内圧の小さい方を引いた値）を、屋根の重さと同じ道で足します。勾配 10 度未満と風下の面には正の係数が無いので 0 です。引き上げる側の柱には足しません",
           kBothStresses,
           "引張りになる柱（長期・積雪時・面外の風の時）：材は σt ＝ T/A ≦ ft（長期 1.1Ft/3、短期 2Ft/3。積雪時と常時湿潤の率は圧縮と同じ。令第89条）、曲げが重なる時は T/(A·ft)＋M/(Z·fb)（圧縮の時と同じ足し方）で見ます。柱頭・柱脚の金物は「柱頭・柱脚と筋かい端部」で、長期の許容引張耐力（法令の本文に無いので人の入力）と比べます。それが未評価の間は、柱の長期・積雪時も未評価です",
           "集成材の柱の曲げ：ひき板の向きが分からないので、基準強度 Fb は積層方向（寸法調整係数を乗じた値）と幅方向の低い方です",
           "めり込み：柱脚の接触面が土台・梁の上に全部載っていると見ます。土台の係数 1.5 は「当該部材のめりこみによって他の部材の応力に変化が生じない場合に限る」という条件つきです。柱頭が梁の下端に当たる面は見ていません"})
    assumptions.push_back(a);
  if (!numberIn(wind, "cf"))
    assumptions.push_back(openness.empty() ? std::string("風力係数 Cf は 1.0（閉鎖型：外圧 0.8·kz、kz ≦ 1、内圧 −0.2 の大きい側。平成12年告示第1454号 第三）。開放型の建物は、「風圧力」で建物の型を選びます")
                                           : "風力係数 Cf は " + num(cf, 1) + "（" + windOpennessName(openness) + "：平成12年告示第1454号 第三 表一・表五の、壁でいちばん大きい値）");
  const auto words = [](const ColumnTimber& t) { return t.why.empty() ? t.text : "未入力：" + t.why; };
  const std::string timberWords = words(ofColumns) + (words(ofThrough) == words(ofColumns) ? std::string() : "／通し柱：" + words(ofThrough));
  out["conditions"] = {{"snow", snow.text}, {"snow_region", snow.region}, {"snow_n_m2", snow.load ? json(snow.load->perM2) : json(nullptr)},
                       {"timber_fc", ofColumns.fc > 0 ? json(ofColumns.fc) : json(nullptr)}, {"timber_fb", ofColumns.fb > 0 ? json(ofColumns.fb) : json(nullptr)}, {"timber_ft", ofColumns.ft > 0 ? json(ofColumns.ft) : json(nullptr)}, {"wind_q_n_m2", q ? json(*q) : json(nullptr)}, {"sill_fcv", sillFcv ? json(*sillFcv) : json(nullptr)},
                       {"timber", timberWords},
                       {"wind", q ? "速度圧 q " + num(*q, 0) + " N/㎡（" + (numberIn(wind, "q_n_m2") ? "出典：" + stringIn(wind, "source") : sources.windSource) + "）・Cf " + num(cf, 2) + (increase > 1 ? "・割増し " + num(increase, 2) : "")
                                  : std::string("速度圧 q が未入力")},
                       {"lateral", sources.lateral.empty() ? "壁が柱へ入れる圧縮は、柱ごとの入力（k_kn・w_kn）だけ" : sources.lateralSource}};
  out["basis"] = {"令第82条第二号（荷重の組合せ）・令第84条・令第85条第1項の表（一）（ろ）・令第86条・令第89条・令第43条第6項：e-Gov 325CO0000000338（2026-12-24 に読んだ版）",
                  "柱の座屈の低減（λ ≦ 30：1、≦ 100：1.3−0.01λ、超：3000/λ²）：平成13年国交告第1024号 第一 第一号ロ・第二号ハ。（一財）建築行政情報センターが載せた全文の写し https://www.icba.or.jp/kenchikuhorei/2018tsuiho/505_523_9.1.pdf （2026-12-30 に読んだ。国のサイトの写しではなく、官報とは突き合わせていない）",
                  "めり込みの許容応力度の係数：平成13年国交告第1024号 第一第一号イ https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf（2026-12-24 に読んだ）",
                  "風力係数：平成12年建告第1454号 第三 https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf（2026-12-24 に読んだ）"};
  if (axials.columns.empty()) missing.push_back("柱がモデルにありません（架構を作ります）");
  out["missing"] = missing, out["notes"] = axials.notes, out["assumptions"] = assumptions;
  return out.dump();
}

}  // namespace sbr::doc
