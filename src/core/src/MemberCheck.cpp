// Lane member1: see sbr/doc/MemberCheck.h.
#include "sbr/doc/MemberCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/LimitText.h"  // lane wallsafe1

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionValues.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string num(double v, int decimals) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  return text;
}
double cut(double v, int decimals) {
  const double k = std::pow(10.0, decimals);
  return std::round(v * k) / k;
}
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
void add(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const auto& t : list) out += (out.empty() ? "" : "／") + t;
  return out;
}
const std::vector<std::pair<std::string, std::string>>& loadNames() {
  static const std::vector<std::pair<std::string, std::string>> names = {
      {"gp", "固定荷重＋積載荷重 G＋P"}, {"s", "積雪荷重 S"}, {"w", "風圧力 W"}, {"k", "地震力 K"}};
  return names;
}
std::string loadName(const std::string& load) {
  for (const auto& [k, name] : loadNames())
    if (k == load) return name;
  return load;
}
const std::vector<std::string>& columnRoles() {
  static const std::vector<std::string> roles = {"column", "through_column"};
  return roles;
}
const std::vector<std::string>& beamKinds() {
  static const std::vector<std::string> kinds = {"rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder", "purlin", "ridge", "sloped_beam"};
  return kinds;
}
bool has(const std::vector<std::string>& list, const std::string& v) { return std::find(list.begin(), list.end(), v) != list.end(); }

json settingOf(const Document& document) {
  json all = json::parse(document.settings().memberCheck, nullptr, false);
  return all.is_object() ? all : json::object();
}
std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string stringIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
MemberForceMap forcesOf(const json& setting) {
  MemberForceMap out;
  const json all = setting.value("forces", json::object());
  for (const auto& [key, j] : all.items()) {
    MemberForceSet set;
    set.source = stringIn(j, "source");
    for (const auto& [load, name] : loadNames()) {
      (void)name;
      if (j.contains(load)) set.loads[load] = {numberIn(j.at(load), "n_kn"), numberIn(j.at(load), "m_knm"), numberIn(j.at(load), "q_kn")};
    }
    out[key] = set;
  }
  return out;
}

// The keys a member answers to, the nearest first.
std::vector<std::string> keysOf(const std::vector<std::string>& ids, const std::string& kind, const std::string& storey) {
  std::vector<std::string> out;
  for (const auto& id : ids) out.push_back("member:" + id + "@" + storey);
  for (const auto& id : ids) out.push_back("member:" + id);
  out.push_back("role:" + kind + "@" + storey);
  out.push_back("role:" + kind);
  return out;
}
struct Found {
  MemberForce force;
  std::string source;
  bool given = false;
};
Found forceFor(const MemberForceMap& own, const MemberForceMap& computed, const std::vector<std::string>& keys, const std::string& load) {
  for (const auto* map : {&own, &computed})  // the person's own win, whatever key they are under
    for (const auto& key : keys)
      if (const auto it = map->find(key); it != map->end())
        if (const auto f = it->second.loads.find(load); f != it->second.loads.end()) return {f->second, it->second.source, true};
  return {};
}

using Snow = MemberSnow;
Snow snowOf(const Document& document, const json& setting, const std::string& place = "部材の検定") {
  Snow out;
  const json given = setting.value("snow", json::object());
  std::vector<std::string> words;
  out.region = stringIn(given, "region");
  if (out.region != "heavy" && out.region != "general") out.region.clear();
  double depthCm = numberIn(given, "depth_cm").value_or(0);
  if (!out.region.empty()) words.push_back(out.region == "heavy" ? "多雪区域（入力）" : "多雪区域でない（入力）");
  else {
    // Lane codereview1: as the 地震力 reads it: a depth that is only a candidate decides no region.
    const SiteRegionValues values = siteRegionValues(document);
    if (const auto heavy = confirmedHeavySnow(values)) {
      const std::string rule = values.municipality->values.at("snow").heavySnow;
      if (rule == "1m" && depthCm > 0 && *heavy != (depthCm >= 100 - 1e-9))
        words.push_back("多雪区域かどうかが、入れた垂直積雪量と地域のデータの値で違う（1 m 以上の区域が多雪区域。どちらかを選びます）");
      else {
        out.region = *heavy ? "heavy" : "general";
        words.push_back(*heavy ? "多雪区域（地域のデータ）" : "多雪区域でない（地域のデータ）");
      }
    }
  }
  // Lane codereview3: the two values that differ are told where the members' missing inputs are, not 「未入力」 alone.
  if (out.region.empty()) {
    out.regionMissing = words.empty() ? "多雪区域かどうかが未入力です" : "多雪区域かどうかが決まりません：入れた垂直積雪量 " + num(depthCm, 0) + " cm と地域のデータの値が違います。どちらかを選びます";
    if (words.empty()) words.push_back("多雪区域かどうかが未入力");
  }
  if (depthCm > 0) words.push_back("垂直積雪量 " + num(depthCm, 0) + " cm（出典：" + stringIn(given, "source") + "）");
  else if (const SiteSnow site = siteSnow(document); site.depthM > 0) {
    depthCm = site.depthM * 100;
    words.push_back("垂直積雪量 " + num(depthCm, 0) + " cm（" + site.basis + "）");
  } else out.missing = "垂直積雪量が未入力です（令第86条第3項：特定行政庁が規則で定める数値。" + place + "の「積雪」に値と出典を入れます）";
  double unit = numberIn(given, "unit_n_m2_cm").value_or(0);
  // structaudit2: 「多雪区域でない」 typed with 1 m or more: against 平12建告第1455号 第1 一号 (1 m 以上の区域 is a 多雪区域). With it the long-term 0.7S and
  // the 0.35S with the wind and the earthquake are gone in silence: not settled, until the region or the depth is put right.
  if (stringIn(given, "region") == "general" && depthCm >= 100 - 1e-9) {
    out.region.clear();
    out.regionMissing = "多雪区域かどうかが決まりません：「多雪区域でない」と入れてありますが、垂直積雪量 " + num(depthCm, 0) + " cm は 1 m 以上です（平成12年建設省告示第1455号 第1 では多雪区域）。どちらかを直します";
    words.push_back("多雪区域かどうかが、入れた垂直積雪量と合わない");
  }
  if (unit <= 0 && out.region == "general") unit = 20;
  if (unit <= 0 && out.missing.empty())
    out.missing = out.region.empty() ? out.regionMissing + "（令第86条第2項）"
                                     : "多雪区域の積雪の単位荷重が未入力です（令第86条第2項ただし書：特定行政庁の規則の値。" + place + "の「積雪」に入れます）";
  if (out.missing.empty()) {
    const bool noGuards = given.contains("no_guards") && given.at("no_guards") == true;  // a file's: any kind of value
    out.load = BeamSnow{depthCm * unit, noGuards};
    words.push_back("単位荷重 " + num(unit, 0) + " N/㎡/cm");
    words.push_back(noGuards ? "雪止め無し（屋根形状係数 μb＝√cos(1.5β) を乗じる）" : "屋根形状係数 1（雪止めが無いと入力した時だけ、勾配で減らす）");
  } else words.push_back(out.missing);
  for (const auto& w : words) out.text += (out.text.empty() ? "" : "・") + w;
  return out;
}

// What the columns are made of: this check's own input, else the 柱の小径's Fc (its row of 告示1452号 gives Fb and Fs too).
ColumnTimber columnTimberOf(const Document& document, const json& setting, const std::string& place = "部材の検定", const std::string& kind = "column") {
  ColumnTimber out;
  const json given = setting.value("column_timber", json::object());
  const auto take = [&](const TimberStrengthRow& row) {
    out.fc = row.fc, out.ft = row.ft, out.fb = lowerFb(row), out.fs = row.fs, out.sizeTable = row.sizeTable;
    out.text = std::string(row.source.empty() ? "告示第1452号 " : "告示第1024号 ") + row.kind + " " + row.species + (row.grade.empty() ? "" : " " + row.grade);
    // The way a column bends is not known: the lowest of the ways the notice gives (LVL's fb is the lower already).
    if (row.kind == "集成材" && row.fbOther > 0) out.fbAcross = row.fbOther, out.text += "（曲げる向きが分からないので、Fb は積層方向と幅方向 " + num(row.fbOther, 1) + " の低い方）";
  };
  if (const auto* row = timberStrengthRow(stringIn(given, "row")); row && row->fc > 0) {
    out.from = "given";
    take(*row);
    if (const std::string lamina = stringIn(given, "lamina"); !lamina.empty())
      for (const auto& l : laminaSpecies())
        if (l.id == lamina) out.fs = std::min(l.fs, l.fsWidth), out.text += "（ラミナ：" + l.species + "。Fs は積層方向・幅方向の低い方）";
    if (const std::string mark = stringIn(given, "shear_class"); !mark.empty())  // lane structfig1
      if (const auto fs = lvlShearStrength(*row, mark)) out.fs = *fs, out.text += "（" + lvlShearText(mark) + "）";
  } else if (numberIn(given, "fc")) {
    out.from = "given";
    out.fc = *numberIn(given, "fc"), out.ft = numberIn(given, "ft").value_or(0), out.fb = numberIn(given, "fb").value_or(0), out.fs = numberIn(given, "fs").value_or(0);
    out.text = "入力の値（出典：" + stringIn(given, "source") + "）";
  } else {
    const ColumnSizeRoute route = columnSizeRouteOf(document);
    // a 通し柱 of another 構造材料 than the 柱: its own
    const auto material = route.fcFromMaterials ? columnMaterialRow(document, kind) : std::nullopt;
    if (const auto* own = timberStrengthRow(material ? *material : route.fcRow)) {
      out.from = route.fcFromMaterials ? "structural_materials" : "column_size";
      take(*own);
    } else if (!material && route.fcNmm2) {
      out.from = "column_size";
      out.fc = *route.fcNmm2;
      out.text = "柱の小径の入力の Fc（出典：" + route.fcSource + "）";
    }
  }
  if (out.fc <= 0) out.why = "柱の材（基準強度）が入っていません。" + place + "の「柱の材」で行を選ぶか、構造材料の柱の樹種と等級を入れます";
  else
    out.text += "：Fc " + num(out.fc, 1) + "・Fb " + (out.fb > 0 ? num(out.fb, 1) : std::string("未入力")) + "・Fs " + (out.fs > 0 ? num(out.fs, 2) : std::string("未入力")) +
                " N/mm²";
  return out;
}

struct Case {
  const char *id, *label, *formula;
  bool shortTerm, snowTime;  // snowTime: 令第89条第1項ただし書の「積雪時」
  double s;                  // S's factor
  const char* lateral;       // "w" | "k" | ""
};
// 令第82条第二号の表. Region not known: the general area's four, and what turns on the region is not judged.
std::vector<Case> casesFor(const std::string& region) {
  if (region == "heavy")
    return {{"long_always", "長期・常時", "G＋P", false, false, 0, ""},          {"long_snow", "長期・積雪時", "G＋P＋0.7S", false, true, 0.7, ""},
            {"short_snow", "短期・積雪時", "G＋P＋S", true, true, 1, ""},         {"short_wind", "短期・暴風時", "G＋P＋W", true, false, 0, "w"},
            {"short_wind_snow", "短期・暴風時（積雪）", "G＋P＋0.35S＋W", true, false, 0.35, "w"},
            {"short_quake", "短期・地震時", "G＋P＋0.35S＋K", true, false, 0.35, "k"}};
  return {{"long_always", "長期・常時", "G＋P", false, false, 0, ""},
          {"short_snow", "短期・積雪時", "G＋P＋S", true, true, 1, ""},
          {"short_wind", "短期・暴風時", "G＋P＋W", true, false, 0, "w"},
          {"short_quake", "短期・地震時", "G＋P＋K", true, false, 0, "k"}};
}

struct Tally {  // one member's cases put together
  bool over = false, open = false, longOver = false, longOpen = false, shortOver = false, shortOpen = false;
  double worst = -1;
  json worstRow = nullptr;
  std::vector<std::string> missing;
  void take(const Case& c, const std::string& status, const std::vector<std::string>& lacks) {
    const bool o = status == "over", n = status == "not_evaluated";
    over = over || o, open = open || n;
    (c.shortTerm ? shortOver : longOver) |= o;
    (c.shortTerm ? shortOpen : longOpen) |= n;
    for (const auto& m : lacks) add(missing, m);
  }
  void ratio(const std::string& label, const char* what, double r) {
    if (r <= worst) return;
    worst = r;
    worstRow = {{"label", label}, {"what", what}, {"ratio", ratioRounded(r, 3)}};
  }
  static std::string word(bool over, bool open) { return over ? "over" : open ? "not_evaluated" : "within"; }
};
std::string statusName(const std::string& s) { return s == "within" ? "参考値内" : s == "over" ? "参考値を外れる" : "未評価"; }

json stressRow(double stress, double allowable) {
  return {{"stress", cut(stress, 3)}, {"allowable", cut(allowable, 3)}, {"ratio", ratioRounded(stress / allowable, 3)}};
}
constexpr double kHair = 1e-9;
}  // namespace

double allowableFactor(bool shortTerm, bool snow, bool wet) {
  return (shortTerm ? 2.0 / 3 : 1.1 / 3) * (!snow ? 1.0 : shortTerm ? 0.8 : 1.3) * (wet ? 0.7 : 1.0);
}
double bucklingFactor(double l) { return l <= 30 ? 1.0 : l <= 100 ? 1.3 - 0.01 * l : 3000.0 / (l * l); }

Result<std::string> memberCheckText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  const json e = json::parse(edit, nullptr, false);
  if (!e.is_object()) return R::failure("部材の検定の入力は object です（snow・column_timber・wet・forces）");
  json all = settingOf(document);
  const auto line = [](const std::string& s) { return !s.empty() && s.size() <= 300 && s.find('\n') == std::string::npos; };
  const auto known = [](const json& j, const std::vector<std::string>& keys, const std::string& where) -> std::string {
    for (const auto& [k, v] : j.items()) {
      (void)v;
      if (!has(keys, k)) return where + "に「" + k + "」という項目はありません";
    }
    return {};
  };
  // Whose: a member of the model by its frame_key or id (a key already kept stays), or a role.
  std::set<std::string> members;
  for (const auto& o : document.objects()) {
    members.insert(o.id);
    if (const std::string k = attr(o, "frame_key"); !k.empty()) members.insert(k);
  }
  const auto keyWrong = [&](const std::string& key, bool kept) -> std::string {
    const std::string whole = key.substr(key.find(':') == std::string::npos ? 0 : key.find(':') + 1);
    const std::string bare = whole.substr(0, whole.rfind('@'));
    if (key.rfind("role:", 0) == 0 && (has(columnRoles(), bare) || has(beamKinds(), bare))) return {};
    if (key.rfind("member:", 0) == 0 && (kept || members.count(bare) || members.count(whole))) return {};
    return "「" + key + "」：member:<部材の id か frame_key> か role:<column・through_column・rim_beam・floor_beam・eave_beam・roof_beam・beam・girder・purlin・ridge・sloped_beam>（後ろに @階 を付けられます）で書きます";
  };
  if (const std::string w = known(e, {"snow", "column_timber", "wet", "forces"}, "部材の検定の入力"); !w.empty()) return R::failure(w);
  for (const char* part : {"snow", "column_timber", "wet"}) {
    if (!e.contains(part)) continue;
    const json& j = e.at(part);
    all.erase(part);
    if (j.is_null() || j.empty()) continue;
    if (std::string(part) == "wet") {
      if (!j.is_array()) return R::failure("常時湿潤（wet）は鍵の並びです");
      for (const auto& k : j) {
        if (!k.is_string()) return R::failure("常時湿潤（wet）は鍵の並びです");
        if (const std::string w = keyWrong(k.get<std::string>(), false); !w.empty()) return R::failure("常時湿潤：" + w);
      }
      all[part] = j;
      continue;
    }
    if (!j.is_object()) return R::failure(std::string(part) + " は object です");
    if (std::string(part) == "snow") {
      if (const std::string w = known(j, {"region", "depth_cm", "unit_n_m2_cm", "no_guards", "source"}, "積雪"); !w.empty()) return R::failure(w);
      if (j.contains("region") && j.at("region") != "general" && j.at("region") != "heavy")
        return R::failure("積雪：region は general（多雪区域でない）か heavy（多雪区域）です");
      if (j.contains("no_guards") && !j.at("no_guards").is_boolean()) return R::failure("積雪：no_guards は true か false です");
      if (j.contains("depth_cm") && !(numberIn(j, "depth_cm").value_or(0) > 0 && *numberIn(j, "depth_cm") <= 1000)) return R::failure("積雪：垂直積雪量は 0 より大きく 1,000 cm 以下です");
      if (j.contains("depth_cm") && *numberIn(j, "depth_cm") < 5) return R::failure("積雪：垂直積雪量は cm で入れます（5 cm 未満は、m の値を入れた時に多い間違いです）");
      if (j.contains("unit_n_m2_cm") && !(numberIn(j, "unit_n_m2_cm").value_or(0) > 0 && *numberIn(j, "unit_n_m2_cm") <= 100)) return R::failure("積雪：単位荷重は N/㎡/cm で、100 以下です");
      const bool heavy = stringIn(j, "region") == "heavy";
      if (j.contains("unit_n_m2_cm") && !heavy && *numberIn(j, "unit_n_m2_cm") < 20)
        return R::failure("積雪：単位荷重は 1 cm ごとに 20 N/㎡ 以上です（令第86条第2項。異なる定めは多雪区域だけ）");
      if ((j.contains("depth_cm") || j.contains("unit_n_m2_cm")) && !line(stringIn(j, "source"))) return R::failure("積雪：値の出典（特定行政庁の規則・細則）が要ります（1行、100 字まで）");
    } else {
      if (const std::string w = known(j, {"row", "lamina", "shear_class", "fc", "ft", "fb", "fs", "source"}, "柱の材"); !w.empty()) return R::failure(w);
      if (j.contains("row")) {
        const auto* row = timberStrengthRow(stringIn(j, "row"));
        if (!row || row->fc <= 0) return R::failure("柱の材：" + stringIn(j, "row") + " は、圧縮の基準強度のある行ではありません（beam_timber の table の id）");
        if (j.contains("fc") || j.contains("ft") || j.contains("fb") || j.contains("fs")) return R::failure("柱の材：行か、自分の値と出典か、どちらか一方を入れます");
        if (j.contains("lamina")) {
          const auto& list = laminaSpecies();
          if (row->kind != "集成材" || std::none_of(list.begin(), list.end(), [&](const auto& l) { return l.id == stringIn(j, "lamina"); }))
            return R::failure("柱の材：ラミナの樹種は、集成材の行に、beam_timber の laminae の id で入れます");
        }
        if (j.contains("shear_class") && !lvlShearStrength(*row, stringIn(j, "shear_class")))
          return R::failure("柱の材：水平せん断区分は、単板積層材の行に、beam_timber の lvl_shear_classes の id で入れます");
      } else {
        if (j.contains("lamina")) return R::failure("柱の材：ラミナの樹種は、集成材の行と一緒に入れます");
        if (j.contains("shear_class")) return R::failure("柱の材：水平せん断区分は、単板積層材の行と一緒に入れます");
        for (const char* k : {"fc", "ft", "fb", "fs"})
          if ((j.contains(k) || std::string(k) == "fc") && !(numberIn(j, k).value_or(0) > 0 && *numberIn(j, k) <= 200))
            return R::failure(std::string("柱の材：") + k + " は 0 より大きく 200 以下の N/mm² です");
        if (!line(stringIn(j, "source"))) return R::failure("柱の材：基準強度の出典が要ります（1行、100 字まで）");
      }
    }
    all[part] = j;
  }
  if (e.contains("forces")) {
    json& kept = all["forces"];
    if (!kept.is_object()) kept = json::object();
    if (e.at("forces").is_null()) kept = json::object();
    else if (!e.at("forces").is_object()) return R::failure("力（forces）は {鍵: {gp, s, w, k, source}} の object です");
    else
      for (const auto& [key, j] : e.at("forces").items()) {
        if (j.is_null() || (j.is_object() && j.empty())) {
          kept.erase(key);
          continue;
        }
        if (const std::string w = keyWrong(key, kept.contains(key)); !w.empty()) return R::failure("力：" + w);
        if (!j.is_object()) return R::failure("力「" + key + "」は {gp, s, w, k, source} の object です");
        if (const std::string w = known(j, {"gp", "s", "w", "k", "source"}, "力「" + key + "」"); !w.empty()) return R::failure(w);
        // a beam's G + P and S are worked out from the model: one place for a value
        bool beam = false;
        const std::string bare = key.substr(key.find(':') + 1, key.rfind('@') == std::string::npos ? std::string::npos : key.rfind('@') - key.find(':') - 1);
        if (key.rfind("role:", 0) == 0) beam = has(beamKinds(), bare);
        else
          for (const auto& o : document.objects())
            if (o.id == bare || attr(o, "frame_key") == bare) beam = beam || has(beamKinds(), attr(o, "kind"));
        bool any = false;
        for (const auto& [load, name] : loadNames()) {
          if (!j.contains(load)) continue;
          const json& f = j.at(load);
          if (!f.is_object() || f.empty()) return R::failure("力「" + key + "」の" + name + "は {n_kn, m_knm, q_kn} の object です");
          if (const std::string w = known(f, {"n_kn", "m_knm", "q_kn"}, "力「" + key + "」の" + name); !w.empty()) return R::failure(w);
          for (const auto& [k, v] : f.items())
            if (!v.is_number() || !std::isfinite(v.get<double>()) || std::abs(v.get<double>()) > 1e5) return R::failure("力「" + key + "」の" + name + "の " + k + " は数です（kN・kN·m）");
          if (beam && (load == "gp" || load == "s")) return R::failure("力「" + key + "」：梁の" + name + "は、荷重の入力とモデルから計算するので入れません（W と K だけ）");
          if (beam && f.contains("n_kn")) return R::failure("力「" + key + "」：梁の軸力は、曲げとの組合せの式が法令の本文に無いので扱っていません");
          any = true;
        }
        if (!any) return R::failure("力「" + key + "」に、gp・s・w・k のどれかが要ります");
        if (!line(stringIn(j, "source"))) return R::failure("力「" + key + "」の出典（どの計算か）が要ります（1行、100 字まで）");
        kept[key] = j;
      }
    if (kept.empty()) all.erase("forces");
  }
  return all.empty() ? std::string("{}") : all.dump();
}

MemberSnow memberSnow(const Document& document) {  // lane beam2
  return snowOf(document, json::parse(memberSettingShared(document)));
}
double ColumnTimber::fbAt(double sideMm) const {
  const double along = fb * glulamSizeFactor(sizeTable, sideMm);
  return fbAcross > 0 ? std::min(along, fbAcross) : along;
}
MemberSnow snowFrom(const Document& document, const std::string& setting, const std::string& place) {
  const json j = json::parse(setting, nullptr, false);
  return snowOf(document, j.is_object() ? j : json::object(), place);
}
ColumnTimber columnTimberFrom(const Document& document, const std::string& setting, const std::string& place, const std::string& role) {
  const json j = json::parse(setting, nullptr, false);
  return columnTimberOf(document, j.is_object() ? j : json::object(), place, role);
}
std::string memberSettingShared(const Document& document) {
  json own = settingOf(document);
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  if (outline.is_object() && outline.contains("post_check") && outline.at("post_check").is_object())
    for (const char* key : {"snow", "column_timber"})
      if (!own.contains(key) && outline.at("post_check").contains(key)) own[key] = outline.at("post_check").at(key);
  return own.dump();
}
bool memberIsWet(const Document& document, const std::vector<std::string>& pieces, const std::string& kind, const std::string& storey) {
  std::vector<std::string> names;
  for (const auto& id : pieces)
    if (const Object* o = document.find(id))
      if (const std::string k = attr(*o, "frame_key"); !k.empty()) names.push_back(k);
  names.insert(names.end(), pieces.begin(), pieces.end());
  const auto keys = keysOf(names, kind, storey);
  const json wet = settingOf(document).value("wet", json::array());
  return std::any_of(wet.begin(), wet.end(), [&](const json& w) { return w.is_string() && has(keys, w.get<std::string>()); });
}

SnowSetting snowSetting(const Document& document) {
  const json setting = json::parse(memberSettingShared(document));  // the 柱と梁の検定's snow too, as memberSnow
  const json given = setting.value("snow", json::object());
  const Snow snow = snowOf(document, setting);
  return {given.is_object() && !given.empty(), snow.region, given.is_object() ? numberIn(given, "depth_cm").value_or(0) : 0.0, snow.text};
}

std::string snowNotCounted(const Document& document) {
  const SnowSetting snow = snowSetting(document);
  if (snow.region != "heavy") return {};
  return "積雪荷重は入っていません（" + snow.text + "）。多雪区域では、長期に 0.7S、短期に S を足した組合せでも見ます（令第82条第二号の表）。"
         "ここの「内」は積雪の無い時だけの答えです。積雪を足した値は「部材の検定」（member_checks）で見ます";
}

std::string memberChecks(const Document& document, const MemberForceMap& computed) {
  const json typed = settingOf(document);
  // Lane link1: the snow and the columns' timber typed in 柱の軸力・座屈 (post2, the same shape) stand here too.
  const json setting = json::parse(memberSettingShared(document));
  const MemberForceMap own = forcesOf(setting);
  const Snow snow = snowOf(document, setting);
  const ColumnTimber ofColumns = columnTimberOf(document, setting, "部材の検定", "column"), ofThrough = columnTimberOf(document, setting, "部材の検定", "through_column");
  const std::vector<Case> cases = casesFor(snow.region);
  const std::string regionMissing = snow.region.empty() ? snow.regionMissing + "（令第82条第二号の表の組合せが変わります。部材の検定の「積雪」で選びます）" : "";
  std::set<std::string> wet;
  for (const auto& k : setting.value("wet", json::array()))
    if (k.is_string()) wet.insert(k.get<std::string>());
  const auto isWet = [&](const std::vector<std::string>& keys) { return std::any_of(keys.begin(), keys.end(), [&](const auto& k) { return wet.count(k) > 0; }); };
  json rows = json::array();
  std::map<std::string, std::map<std::string, int>> counts;
  const auto finish = [&](json& row, const Tally& t, const std::vector<std::string>& more, const std::string& head) {
    std::vector<std::string> missing = more;
    for (const auto& m : t.missing) add(missing, m);
    const std::string status = Tally::word(t.over, t.open);
    row["status"] = status;
    row["long_status"] = Tally::word(t.longOver, t.longOpen || !regionMissing.empty());  // 多雪区域 has a long-term case more
    row["short_status"] = Tally::word(t.shortOver, t.shortOpen);
    row["worst"] = t.worstRow;
    row["missing"] = missing;
    row["reason"] = joined(missing);
    row["text"] = head + "：" + statusName(status) + (t.worstRow.is_null() ? std::string() : "。計算できた中でいちばん大きい検定比 " + num(t.worst, 2) + "（" + t.worstRow.at("label").get<std::string>() + "・" +
                                                                                     t.worstRow.at("what").get<std::string>() + "）") +
                  (missing.empty() ? std::string() : "。未評価の所：" + joined(missing));
    ++counts[row.at("group").get<std::string>()][status];
    rows.push_back(row);
  };

  // ---- columns
  for (const ColumnRow& c : columnRows(document))
    for (const auto& id : c.ids) {
      const Object* o = document.find(id);
      const std::string kind = c.role == "通し柱" ? "through_column" : "column", storey = std::to_string(c.storey);
      const ColumnTimber& timber = kind == "column" ? ofColumns : ofThrough;
      const std::string frameKey = o ? attr(*o, "frame_key") : std::string();
      std::vector<std::string> names;
      if (!frameKey.empty()) names.push_back(frameKey);
      names.push_back(id);
      const auto keys = keysOf(names, kind, storey);
      const double side = std::min(c.widthMm, c.depthMm), A = c.widthMm * c.depthMm, Z = A * side / 6, lambda = c.slenderness;
      const double k = bucklingFactor(lambda);
      const bool wetHere = isWet(keys);
      const double fbWhole = timber.fbAt(std::max(c.widthMm, c.depthMm));
      json row = {{"id", id}, {"ids", {id}}, {"key", "member:" + names.front()}, {"group", "column"}, {"kind", kind}, {"name", c.role}, {"storey", storey},
                  {"at", nullptr}, {"section", {{"width_mm", c.widthMm}, {"depth_mm", c.depthMm}}}, {"length_mm", cut(c.distanceMm, 0)}, {"slenderness", cut(lambda, 1)},
                  {"buckling_factor", cut(k, 4)}, {"wet", wetHere}, {"timber", timber.fc > 0 ? json(timber.text) : json(nullptr)}, {"deflection", nullptr}, {"cases", json::array()}};
      std::string place;
      if (o)
        if (const Bnd_Box b = construction::lineBounds(document, *o); !b.IsVoid()) {
          double x0, y0, z0, x1, y1, z1;
          b.Get(x0, y0, z0, x1, y1, z1);
          row["at"] = {cut((x0 + x1) / 2, 0), cut((y0 + y1) / 2, 0)};
          place = "X " + num((x0 + x1) / 2, 0) + "・Y " + num((y0 + y1) / 2, 0);
        }
      row["place"] = place;
      Tally t;
      std::vector<std::string> always;
      if (lambda > 150) {  // 令第43条第6項, whatever the forces are
        t.over = true;
        always.push_back("有効細長比 " + num(lambda, 1) + " ＞ 150（令第43条第6項）");
      }
      json sources = json::array();
      for (const Case& q : cases) {
        std::vector<std::string> lacks;
        if (timber.fc <= 0) add(lacks, timber.why);
        if (!regionMissing.empty() && q.shortTerm) add(lacks, regionMissing);
        double n = 0, m = 0, v = 0, pull = 0;  // compression put together, and with the lateral force the other way
        bool knownN = true, knownM = true, knownQ = true;
        const auto put = [&](const std::string& load, double times, bool either) {
          const Found f = forceFor(own, computed, keys, load);
          const auto part = [&](const std::optional<double>& x, bool& known, const char* what) {
            if (!x) {
              known = false;
              if (f.given) add(lacks, loadName(load) + " の" + what + "が未入力です（無い時は 0 と入れます）");
            }
            return x.value_or(0.0) * times;
          };
          if (!f.given) add(lacks, loadName(load) + " による柱の力が未入力です");
          else if (std::find(sources.begin(), sources.end(), json(f.source)) == sources.end()) sources.push_back(f.source);
          const double pn = part(f.force.nKn, knownN, "軸力"), pm = part(f.force.mKnm, knownM, "曲げ"), pq = part(f.force.qKn, knownQ, "せん断");
          n += either ? std::abs(pn) : pn, pull += either ? -std::abs(pn) : pn;  // W and K act either way
          m += std::abs(pm), v += std::abs(pq);
        };
        put("gp", 1, false);
        if (q.s > 0) put("s", q.s, false);
        if (*q.lateral) put(q.lateral, 1, true);
        const double factor = allowableFactor(q.shortTerm, q.snowTime, wetHere);
        json compression = nullptr, bending = nullptr, shear = nullptr;
        bool over = false;
        if (timber.fc > 0 && knownN && n >= 0) {
          const double stress = n * 1000 / A, allow = factor * timber.fc * k;
          compression = stressRow(stress, allow);
          compression["n_kn"] = cut(n, 3);
          over = over || stress > allow + kHair;
          t.ratio(q.label, "圧縮（座屈）", stress / allow);
        }
        if (knownM && timber.fc > 0) {
          if (fbWhole > 0) {
            const double stress = m * 1e6 / Z, allow = factor * fbWhole;
            bending = stressRow(stress, allow);
            bending["m_knm"] = cut(m, 3);
            over = over || stress > allow + kHair;
            t.ratio(q.label, "曲げ", stress / allow);
          } else if (m > 0) add(lacks, "柱の材の曲げの基準強度 Fb が未入力です");
        }
        if (knownQ && timber.fc > 0) {
          if (timber.fs > 0) {
            const double stress = 1.5 * v * 1000 / A, allow = factor * timber.fs;
            shear = stressRow(stress, allow);
            shear["q_kn"] = cut(v, 3);
            over = over || stress > allow + kHair;
            t.ratio(q.label, "せん断", stress / allow);
          } else if (v > 0) add(lacks, "柱の材のせん断の基準強度 Fs が未入力です（集成材はラミナの樹種で決まります）");
        }
        if (knownN && knownM && n > 0 && m > 0) add(lacks, "圧縮と曲げが同時に働く時の組合せの式は、令・告示の本文に見つからないので計算していません（圧縮と曲げの検定比を別々に出しています）");
        if (knownN && pull < -kHair) add(lacks, "柱に引張（引抜き " + num(-pull, 2) + " kN）が出ます。引張と柱脚・柱頭の引抜きは見ていません");
        const std::string status = over ? "over" : lacks.empty() ? "within" : "not_evaluated";
        t.take(q, status, lacks);
        row["cases"].push_back({{"case", q.id}, {"label", q.label}, {"formula", q.formula}, {"term", q.shortTerm ? "short" : "long"}, {"status", status},
                                {"compression", compression}, {"bending", bending}, {"shear", shear}, {"missing", lacks}});
      }
      row["force_sources"] = sources;
      finish(row, t, always, (c.storey > 0 ? storey + "階 " : std::string("階のレベルが無い ")) + c.role + " " + num(c.widthMm, 0) + "×" + num(c.depthMm, 0) + "（" + place + "、座屈長さ " + num(c.distanceMm, 0) + " mm、λ " + num(lambda, 1) + "）");
    }

  // ---- beams: a run's spans, the worst of each case
  const auto spans = beamSpanForces(document, snow.load);
  for (std::size_t i = 0; i < spans.size();) {
    std::size_t end = i + 1;
    while (end < spans.size() && spans[end].id == spans[i].id) ++end;
    const BeamSpanForces& b = spans[i];
    std::vector<std::string> names;
    for (const auto& id : b.pieces)
      if (const Object* o = document.find(id))
        if (const std::string k = attr(*o, "frame_key"); !k.empty()) names.push_back(k);
    const std::string first = names.empty() ? b.id : names.front();
    names.insert(names.end(), b.pieces.begin(), b.pieces.end());
    const auto keys = keysOf(names, b.kind, b.storey);
    const bool wetHere = isWet(keys);
    const double A = b.widthMm * b.depthMm, Z = A * b.depthMm / 6;
    double longest = 0;
    for (std::size_t s = i; s < end; ++s) longest = std::max(longest, spans[s].spanMm);
    const std::string place = std::string(b.alongX ? "Y " : "X ") + num(b.lineMm, 0) + (b.alongX ? "（X " : "（Y ") + num(b.fromMm, 0) + "〜" + num(spans[end - 1].toMm, 0) + "）";
    std::string timberText;
    for (std::size_t s = i; s < end; ++s)
      if (timberText.empty()) timberText = spans[s].timber;
    json row = {{"id", b.id}, {"ids", b.pieces}, {"key", "member:" + first}, {"group", "beam"}, {"kind", b.kind}, {"name", b.name}, {"storey", b.storey}, {"at", nullptr},
                {"place", place}, {"section", {{"width_mm", b.widthMm}, {"depth_mm", b.depthMm}}}, {"length_mm", cut(longest, 0)}, {"slenderness", nullptr}, {"wet", wetHere},
                {"timber", timberText.empty() ? json(nullptr) : json(timberText)}, {"deflection", nullptr}, {"cases", json::array()}};
    Tally t;
    std::vector<std::string> always;
    json sources = json::array();
    for (const Case& q : cases) {
      std::vector<std::string> lacks;
      if (!regionMissing.empty() && q.shortTerm) add(lacks, regionMissing);
      if (q.s > 0 && !snow.load) add(lacks, snow.missing);
      double m2 = 0, q2 = 0;
      if (*q.lateral) {
        const Found f = forceFor(own, computed, keys, q.lateral);
        if (!f.given) add(lacks, loadName(q.lateral) + " による梁の力が未入力です");
        else {
          if (std::find(sources.begin(), sources.end(), json(f.source)) == sources.end()) sources.push_back(f.source);
          if (!f.force.mKnm || !f.force.qKn) add(lacks, loadName(q.lateral) + " による梁の曲げ・せん断のどちらかが未入力です（無い時は 0 と入れます）");
        }
        m2 = std::abs(f.force.mKnm.value_or(0)) * 1e6, q2 = std::abs(f.force.qKn.value_or(0)) * 1e3;
      }
      const double factor = allowableFactor(q.shortTerm, q.snowTime, wetHere);
      json bending = nullptr, shear = nullptr;
      bool over = false;
      double worstB = -1, worstS = -1;
      const int at = q.s <= 0 ? -1 : q.s < 0.5 ? 0 : q.s < 0.9 ? 1 : 2;
      for (std::size_t s = i; s < end; ++s) {
        const BeamSpanForces& w = spans[s];
        if (!w.known) {
          for (const auto& m : w.missing) add(lacks, m);
          continue;
        }
        const bool withSnow = at >= 0 && snow.load;
        const double M = (withSnow ? w.snowMomentNmm[static_cast<std::size_t>(at)] : w.momentNmm) + m2, V = (withSnow ? w.snowShearN[static_cast<std::size_t>(at)] : w.shearN) + q2;
        const double sb = M / Z + w.slopeStress(V), ab = factor * w.fb, ss = 1.5 * V / A, as = factor * w.fs;
        if (sb / ab > worstB) {
          worstB = sb / ab, bending = stressRow(sb, ab);
          bending["m_knm"] = cut(M / 1e6, 3), bending["span_mm"] = cut(w.spanMm, 0);
        }
        if (ss / as > worstS) {
          worstS = ss / as, shear = stressRow(ss, as);
          shear["q_kn"] = cut(V / 1e3, 3), shear["span_mm"] = cut(w.spanMm, 0);
        }
        over = over || sb > ab + kHair || ss > as + kHair;
      }
      if (worstB >= 0) t.ratio(q.label, "曲げ", worstB), t.ratio(q.label, "梁のせん断", worstS);
      const std::string status = over ? "over" : lacks.empty() ? "within" : "not_evaluated";
      t.take(q, status, lacks);
      row["cases"].push_back({{"case", q.id}, {"label", q.label}, {"formula", q.formula}, {"term", q.shortTerm ? "short" : "long"}, {"status", status},
                              {"compression", nullptr}, {"bending", bending}, {"shear", shear}, {"missing", lacks}});
    }
    // たわみ (告示第1459号, G + P: the long-term check's own)
    double sag = -1;
    std::string sagText;
    bool sagOver = false, sagOpen = false;
    for (std::size_t s = i; s < end; ++s) {
      if (!spans[s].known) continue;
      const double here = spans[s].sagOpen ? 1e9 : spans[s].sagRatio;
      if (here > sag) sag = here, sagText = spans[s].sagText;
      sagOpen = sagOpen || spans[s].sagOpen;
      sagOver = sagOver || spans[s].sagRatio > 1 + kHair;
    }
    if (sag >= 0) {
      double most = 0;
      for (std::size_t s = i; s < end; ++s) most = std::max(most, spans[s].sagRatio);
      row["deflection"] = {{"status", sagOver ? "over" : sagOpen ? "not_evaluated" : most > 0 ? "within" : "not_needed"}, {"ratio", most > 0 ? json(ratioRounded(most, 3)) : json(nullptr)}, {"text", sagText}};
      if (most > 0) t.ratio("使用上の支障", "たわみ", most);
      if (sagOver) t.over = t.longOver = true;
      if (sagOpen) t.open = t.longOpen = true, add(always, "たわみ：ヤング係数が未入力です（梁の材に値と出典を入れます）");
    }
    row["force_sources"] = sources;
    finish(row, t, always, b.storey + " " + b.name + " " + num(b.widthMm, 0) + "×" + num(b.depthMm, 0) + "（" + place + "、いちばん長い支えの間 " + num(longest, 0) + " mm）");
    i = end;
  }

  const ColumnTimber& timber = ofColumns;
  const std::string timberText = (timber.fc > 0 ? timber.text : timber.why) + (ofThrough.text == timber.text ? std::string() : "／通し柱：" + (ofThrough.fc > 0 ? ofThrough.text : ofThrough.why));
  json countRows = json::object();
  for (const char* g : {"column", "beam"}) countRows[g] = {{"within", counts[g]["within"]}, {"over", counts[g]["over"]}, {"not_evaluated", counts[g]["not_evaluated"]}};
  json assumptions = json::array({
      "柱の軸力・曲げ・せん断は、人の入力（か、ほかの計算から渡された値）だけを使います。モデルから柱の力を拾う計算はしていません",
      "柱の座屈長さは、横架材の間の垂直距離です（通し柱は階ごと。両端の固さや筋かい・壁の拘束は見ない）。有効細長比は、断面の小さい方の辺で出します",
      "柱の曲げは、向きの入力が無いので、断面の弱い方の軸で受けると見なします。圧縮と曲げの組合せの式は、令・告示の本文に見つからないので計算していません",
      "梁の G＋P と、かかる床・屋根・壁の拾い方・支えの間は「横架材の検討」と同じ値です。S は、屋根の水平の面積 × 垂直積雪量 × 単位荷重を、屋根の荷重と同じ梁に載せます",
      "風圧力 W と地震力 K は、どちらの向きにも働くと見て、大きくなる向きで足します。梁では、入力した曲げ・せん断を、梁のどの支えの間にも足します",
      "曲げ σ＝M/Z、せん断 τ＝1.5Q/A、圧縮 σ＝N/A は長方形の断面の式（材料力学）で、令・告示に式はありません",
      "この検定だけでは見ていない物（引抜き・接合部は「接合部」、めりこみは「柱」、欠き取りは「梁の続き」の章が見ます）：柱・梁の欠き込み、引張（引抜き）、梁の軸力、柱から土台・梁へのめりこみ、接合部、連続梁、雪の偏り（令第86条第5項）、並列材の割増し、小屋束・根太・垂木・筋かい",
  });
  return json{{"members", rows},
              {"counts", countRows},
              {"snow", {{"region", snow.region.empty() ? json(nullptr) : json(snow.region)}, {"n_per_m2", snow.load ? json(cut(snow.load->perM2, 1)) : json(nullptr)}, {"text", snow.text}}},
              {"column_timber", {{"from", timber.from.empty() ? json("none") : json(timber.from)}, {"fc", timber.fc > 0 ? json(timber.fc) : json(nullptr)}, {"fb", timber.fb > 0 ? json(timber.fb) : json(nullptr)}, {"fb_width", timber.fbAcross > 0 ? json(timber.fbAcross) : json(nullptr)},
                                 {"fs", timber.fs > 0 ? json(timber.fs) : json(nullptr)}, {"text", timberText}}},
              {"input", typed},
              {"assumptions", assumptions},
              {"basis",
               "力の組合せ：建築基準法施行令 第82条第二号の表。許容応力度：同 第89条（長期 1.1F/3、短期 2F/3。積雪時は長期 × 1.3・短期 × 0.8、常時湿潤は × 0.7）。積雪荷重：同 第86条"
               "（e-Gov 法令検索、令和8年11月24日施行の版、2026-12-24 に確認）。座屈：同 第94条に基づく平成13年国土交通省告示第1024号 第一 第一号ロ・第二号ハ"
               "（（一財）建築行政情報センターが載せた全文の写し 514〜516頁 https://www.icba.or.jp/kenchikuhorei/2018tsuiho/505_523_9.1.pdf 、2026-12-30 に読んだ。国のサイトの写しではなく、官報とは突き合わせていません）。"
               "基準強度：平成12年建設省告示第1452号・平成13年国土交通省告示第1024号 第三。たわみ：平成12年建設省告示第1459号。有効細長比 150 以下：令第43条第6項"},
              {"notice", "参考値です（構造計算書ではありません。適合の判定ではありません）。入力が足りない組合せは「未評価」のままです"}}
      .dump();
}

}  // namespace sbr::doc
