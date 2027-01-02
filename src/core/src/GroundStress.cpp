#include "sbr/doc/GroundStress.h"

#include <algorithm>
#include <iterator>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <set>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

// ---- The law's tables, read on 2026-12-24 (docs/lanes/ground2.md). ----
struct GroundRow {
  const char* id;
  const char* name;
  double longKNm2;
};
// 令第93条の表 (e-Gov 325CO0000000338_20261124_508CO0000000355): 長期 kN/m²; 短期 is twice each.
constexpr GroundRow kGroundTable[] = {
    {"bedrock", "岩盤", 1000},       {"cemented_sand", "固結した砂", 500}, {"mudstone", "土丹盤", 300},        {"dense_gravel", "密実な礫層", 300},
    {"dense_sand", "密実な砂質地盤", 200}, {"sand", "砂質地盤（地震時に液状化のおそれのないものに限る）", 50},          {"stiff_clay", "堅い粘土質地盤", 100},
    {"clay", "粘土質地盤", 20},        {"stiff_loam", "堅いローム層", 100},   {"loam", "ローム層", 50}};
// 平13国交告第1113号 第2: 支持力係数.
struct Bearing {
  double phi, nc, ng, nq;
};
constexpr Bearing kBearing[] = {{0, 5.1, 0, 1.0},     {5, 6.5, 0.1, 1.6},    {10, 8.3, 0.4, 2.5},   {15, 11.0, 1.1, 3.9},  {20, 14.8, 2.9, 6.4},
                                {25, 20.7, 6.8, 10.7}, {28, 25.8, 11.2, 14.7}, {32, 35.5, 22.0, 23.2}, {36, 50.6, 44.4, 37.8}, {40, 75.3, 93.7, 64.2}};
struct SoilKind {
  const char* id;
  const char* name;
  double n;
};
constexpr SoilKind kSoilKinds[] = {{"dense_sand", "密実な砂質地盤", 12}, {"sand", "砂質地盤（密実なものを除く）", 6}, {"clay", "粘土質地盤", 3}};
// 平12建告第2464号 第1第一号の表: 丸鋼・異形鉄筋・溶接金網. SD295: the name of today, which the table does not have yet (it has SD295A and SD295B):
// 295 by the owner's word (docs/406 その 41), told once by sd295Note, on this chapter's screen and page.
struct RebarRow {
  const char* grade;
  char kind;  // r 丸鋼 / d 異形鉄筋 / m 溶接金網
  double f;
};
constexpr RebarRow kRebar[] = {{"SR235", 'r', 235},  {"SRR235", 'r', 235}, {"SR295", 'r', 295}, {"SDR235", 'd', 235}, {"SD295A", 'd', 295},
                               {"SD295B", 'd', 295}, {"SD295", 'd', 295},  {"SD345", 'd', 345},  {"SD390", 'd', 390}, {"溶接金網", 'm', 295}};

constexpr const char* kLaw93 = "令第93条の表";
constexpr const char* kNotice1113 = "平13国交告第1113号 第2";
constexpr const char* kLaw90 = "令第90条 表二・平12建告第2464号 第1";
constexpr const char* kLaw91 = "令第91条";
constexpr const char* kNotice1450 = "平12建告第1450号";

std::string num(double v, int digits = 2) {
  const double p = std::pow(10.0, digits);
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", digits, std::round(v * p) / p);
  std::string s = b;
  if (s.find('.') != std::string::npos) {
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
  }
  return s == "-0" ? "0" : s;
}
std::string joined(const std::vector<std::string>& items) {
  std::string out;
  for (const auto& i : items) out += (out.empty() ? "" : "・") + i;
  return out;
}
json parsed(const std::string& text) {
  json j = json::parse(text.empty() ? "{}" : text, nullptr, false);
  return j.is_object() ? j : json::object();
}
json section(const json& in, const char* key) { return in.contains(key) && in.at(key).is_object() ? in.at(key) : json::object(); }
std::string str(const json& j, const char* key) { return j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); }
std::optional<double> val(const json& j, const char* key) {
  return j.contains(key) && j.at(key).is_number() ? std::optional<double>(j.at(key).get<double>()) : std::nullopt;
}

// ---- Inputs ----
struct Field {
  const char* key;
  const char* name;
  double low, high;
  bool above = false;  // over `low`, not at it
};
struct Bad {
  std::string words;
};
void numbers(const json& in, json& out, const std::string& where, std::initializer_list<Field> fields) {
  for (const Field& f : fields) {
    if (!in.contains(f.key) || in.at(f.key).is_null()) continue;
    if (!in.at(f.key).is_number()) throw Bad{where + "の" + f.name + "（" + f.key + "）は数で入れます"};
    const double v = in.at(f.key).get<double>();
    if (!std::isfinite(v) || v < f.low || v > f.high || (f.above && v <= f.low))
      throw Bad{where + "の" + f.name + "（" + f.key + "）は " + num(f.low) + (f.above ? " より大きく " : " 以上 ") + num(f.high) + " 以下です"};
    out[f.key] = v;
  }
}
void words(const json& in, json& out, const std::string& where, std::initializer_list<const char*> keys) {
  for (const char* key : keys) {
    if (!in.contains(key) || in.at(key).is_null()) continue;
    if (!in.at(key).is_string()) throw Bad{where + "の " + key + " は文字で入れます"};
    std::string s = in.at(key).get<std::string>();
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    if (s.size() > 600 || s.find('\n') != std::string::npos) throw Bad{where + "の " + key + " は 1 行、200 字までです"};
    if (!s.empty()) out[key] = s;
  }
}
void known(const json& in, const std::string& where, std::initializer_list<const char*> keys) {
  if (!in.is_object()) throw Bad{where + " は object で入れます"};
  for (const auto& [key, value] : in.items()) {
    (void)value;
    if (std::none_of(keys.begin(), keys.end(), [&](const char* k) { return key == k; })) {
      std::string list;
      for (const char* k : keys) list += (list.empty() ? "" : "・") + std::string(k);
      throw Bad{where + "に知らない項目があります: " + key + "（使えるのは " + list + "）"};
    }
  }
}
void sourced(const json& out, const std::string& where) {
  if (!out.empty() && str(out, "source").empty()) throw Bad{where + "の出典（source。報告書・設計図書の名前など）が要ります"};
}
template <typename Rows>
void oneOf(const json& out, const char* key, const Rows& rows, const std::string& what) {
  const std::string s = str(out, key);
  if (s.empty()) return;
  std::string list;
  for (const auto& r : rows) {
    if (s == r.id) return;
    list += (list.empty() ? "" : "・") + std::string(r.id) + "（" + r.name + "）";
  }
  throw Bad{what + "は " + list + " のどれかです"};
}

json groundInput(const json& in, json out) {
  known(in, "地盤", {"use", "liquefaction", "liquefaction_source", "table", "soil_test", "plate_test", "given_short"});
  for (const char* key : {"use", "liquefaction", "liquefaction_source"})
    if (in.contains(key)) out.erase(key);
  words(in, out, "地盤", {"use", "liquefaction", "liquefaction_source"});
  if (const std::string u = str(out, "use"); !u.empty() && u != "given" && u != "table" && u != "soil_test" && u != "plate_test" && u != "sws")
    throw Bad{"比べる値（use）は given・table・soil_test・plate_test・sws のどれかです"};
  if (const std::string l = str(out, "liquefaction"); !l.empty()) {
    if (l != "none" && l != "possible") throw Bad{"液状化のおそれ（liquefaction）は none（ない）か possible（ある）です"};
    if (str(out, "liquefaction_source").empty()) throw Bad{"液状化のおそれの出典（liquefaction_source。報告書など）が要ります"};
  } else {
    out.erase("liquefaction_source");
  }
  const auto group = [&](const char* key, const std::string& name, auto read) {
    if (!in.contains(key)) return;
    out.erase(key);
    const json& g = in.at(key);
    if (g.is_null()) return;
    json made = json::object();
    read(g, made);
    sourced(made, name);
    if (!made.empty()) out[key] = made;
  };
  group("table", "令93条の表の地盤", [](const json& g, json& made) {
    known(g, "令93条の表の地盤", {"row", "source"});
    words(g, made, "令93条の表の地盤", {"row", "source"});
    oneOf(made, "row", kGroundTable, "地盤の種類（row）");
  });
  group("soil_test", "土質試験", [](const json& g, json& made) {
    known(g, "土質試験", {"c_kn_m2", "phi_deg", "gamma1_kn_m3", "gamma2_kn_m3", "df_m", "b_m", "l_m", "shape", "theta_long_deg", "theta_short_deg", "source"});
    numbers(g, made, "土質試験",
            {{"c_kn_m2", "粘着力 C", 0, 10000}, {"phi_deg", "内部摩擦角 φ", 0, 60}, {"gamma1_kn_m3", "単位体積重量 γ1", 0, 30, true},
             {"gamma2_kn_m3", "単位体積重量 γ2", 0, 30, true}, {"df_m", "深さ Df", 0, 20}, {"b_m", "短辺 B", 0, 200, true},
             {"l_m", "長辺 L", 0, 1000, true}, {"theta_long_deg", "長期の荷重の傾斜角 θ", 0, 90}, {"theta_short_deg", "短期の荷重の傾斜角 θ", 0, 90}});
    words(g, made, "土質試験", {"shape", "source"});
    if (const std::string s = str(made, "shape"); !s.empty() && s != "circle" && s != "other")
      throw Bad{"基礎荷重面の形（shape）は circle（円形）か other（円形以外）です"};
    if (const auto b = val(made, "b_m"), l = val(made, "l_m"); b && l && *b > *l + 1e-9) throw Bad{"短辺 B（b_m）が長辺 L（l_m）より長くなっています"};
  });
  group("plate_test", "平板載荷試験", [](const json& g, json& made) {
    known(g, "平板載荷試験", {"yield_kn_m2", "ultimate_kn_m2", "soil", "gamma2_kn_m3", "df_m", "source"});
    numbers(g, made, "平板載荷試験",
            {{"yield_kn_m2", "降伏荷重度", 0, 100000, true}, {"ultimate_kn_m2", "極限応力度", 0, 100000, true},
             {"gamma2_kn_m3", "単位体積重量 γ2", 0, 30, true}, {"df_m", "深さ Df", 0, 20}});
    words(g, made, "平板載荷試験", {"soil", "source"});
    oneOf(made, "soil", kSoilKinds, "地盤の種類（soil）");
  });
  group("given_short", "短期の値", [](const json& g, json& made) {
    known(g, "短期の値", {"kn_m2", "source"});
    numbers(g, made, "短期の値", {{"kn_m2", "短期許容応力度", 0, 100000, true}});
    words(g, made, "短期の値", {"source"});
  });
  return out;
}
json rebarInput(const json& in) {
  known(in, "鉄筋", {"grade", "source"});
  json out = json::object();
  words(in, out, "鉄筋", {"grade", "source"});
  sourced(out, "鉄筋");
  return out;
}
json concreteInput(const json& in) {
  known(in, "コンクリート", {"fc_n_mm2", "lightweight", "fc_cap_n_mm2", "source"});
  json out = json::object();
  numbers(in, out, "コンクリート", {{"fc_n_mm2", "設計基準強度 F", 0, 200, true}, {"fc_cap_n_mm2", "特定行政庁の上限", 0, 200, true}});
  if (in.contains("lightweight") && !in.at("lightweight").is_null()) {
    if (!in.at("lightweight").is_boolean()) throw Bad{"軽量骨材（lightweight）は true か false です"};
    if (in.at("lightweight").get<bool>()) out["lightweight"] = true;
  }
  words(in, out, "コンクリート", {"source"});
  sourced(out, "コンクリート");
  return out;
}
json loadsInput(const json& in) {
  known(in, "重さ", {"building_long_kn", "building_short_kn", "foundation_kn", "concrete_unit_kn_m3", "soil_kn", "source", "parts"});
  json out = json::object();
  numbers(in, out, "重さ",
          {{"building_long_kn", "基礎より上の建物（長期）", 0, 1e6, true}, {"building_short_kn", "基礎より上の建物（短期）", 0, 1e6, true},
           {"foundation_kn", "基礎", 0, 1e6, true}, {"concrete_unit_kn_m3", "鉄筋コンクリートの単位の重さ", 0, 50, true}, {"soil_kn", "底盤の上の土", 0, 1e6}});
  if (out.contains("foundation_kn") && out.contains("concrete_unit_kn_m3"))
    throw Bad{"基礎の重さは foundation_kn か concrete_unit_kn_m3（モデルの体積に掛ける）のどちらか 1 つです"};
  words(in, out, "重さ", {"source"});
  sourced(out, "重さ");
  if (in.contains("parts") && !in.at("parts").is_null()) {
    if (!in.at("parts").is_array() || in.at("parts").size() > 200) throw Bad{"parts は {name, area_m2, long_kn, short_kn, source} の配列（200 行まで）です"};
    json parts = json::array();
    for (const auto& p : in.at("parts")) {
      const std::string where = "部分 " + std::to_string(parts.size() + 1);
      known(p, where, {"name", "area_m2", "long_kn", "short_kn", "source"});
      json row = json::object();
      words(p, row, where, {"name", "source"});
      numbers(p, row, where, {{"area_m2", "底の面積", 0, 1e5, true}, {"long_kn", "長期の力", 0, 1e6, true}, {"short_kn", "短期の力", 0, 1e6, true}});
      if (row.empty()) continue;
      sourced(row, where);
      if (str(row, "name").empty()) throw Bad{where + "の名前（name。例：X1 通りの布基礎 1 m）が要ります"};
      parts.push_back(row);
    }
    if (!parts.empty()) out["parts"] = parts;
  }
  return out;
}

// ---- The report ----
struct Report {
  json rows = json::array();
  void add(const std::string& part, const std::string& item, const std::string& value, const std::string& basis, const std::string& state) {
    rows.push_back({{"part", part}, {"item", item}, {"value", value}, {"basis", basis}, {"state", state}});
  }
};
struct Method {
  std::string id, name;
  std::string status = "none";  // none | ok | undecided
  std::string text{}, basis{};
  std::optional<double> longQ{}, shortQ{};
  json steps = json::object();
};
json optional(const std::optional<double>& v) { return v ? json(*v) : json(); }

Method tableMethod(const json& ground) {
  Method m{"table", "令93条の表の値"};
  m.basis = std::string(kLaw93) + "（短期は長期の 2 倍）";
  const json t = section(ground, "table");
  if (t.empty()) return m;
  m.status = "undecided";
  const GroundRow* row = nullptr;
  for (const auto& r : kGroundTable)
    if (str(t, "row") == r.id) row = &r;
  if (!row) {
    m.text = "地盤の種類が未入力です";
    return m;
  }
  m.text = std::string(row->name) + "（" + str(t, "source") + "）";
  if (std::string(row->id) == "sand" && str(ground, "liquefaction") != "none") {
    m.text += str(ground, "liquefaction") == "possible" ? "。地震時に液状化のおそれがある砂質地盤には、この行を使えません"
                                                       : "。この行は「地震時に液状化のおそれのないもの」に限ります。液状化のおそれが未入力です";
    return m;
  }
  m.longQ = row->longKNm2, m.shortQ = row->longKNm2 * 2, m.status = "ok";
  return m;
}

Method soilMethod(const json& ground) {
  Method m{"soil_test", "土質試験からの計算（(1)項）"};
  m.basis = std::string(kNotice1113) + "(1)項：qa＝1/3（短期 2/3）×(ic・α・C・Nc＋iγ・β・γ1・B・Nγ＋iq・γ2・Df・Nq)。γ1・γ2 は、地下水位より下の地盤では水中単位体積重量。Df は基礎に近接した最低地盤面から";
  const json s = section(ground, "soil_test");
  if (s.empty()) return m;
  m.status = "undecided";
  const bool circle = str(s, "shape") == "circle";
  std::vector<std::string> missing;
  if (str(s, "shape").empty()) missing.push_back("基礎荷重面の形");
  for (const auto& [key, name] : {std::pair<const char*, const char*>{"c_kn_m2", "C"}, {"phi_deg", "φ"}, {"gamma1_kn_m3", "γ1"}, {"gamma2_kn_m3", "γ2"},
                                  {"df_m", "Df"}, {"b_m", "B"}, {"l_m", "L"}})
    if (!val(s, key) && !(circle && std::string(key) == "l_m")) missing.push_back(name);
  if (!missing.empty()) {
    m.text = "未入力：" + joined(missing);
    return m;
  }
  const double c = *val(s, "c_kn_m2"), phi = *val(s, "phi_deg"), g1 = *val(s, "gamma1_kn_m3"), g2 = *val(s, "gamma2_kn_m3"), df = *val(s, "df_m"),
               b = *val(s, "b_m"), l = circle ? b : *val(s, "l_m");
  Bearing n = kBearing[std::size(kBearing) - 1];  // 40°以上
  for (std::size_t i = 1; i < std::size(kBearing); ++i)
    if (phi <= kBearing[i].phi) {
      const Bearing &p = kBearing[i - 1], &q = kBearing[i];
      const double t = (phi - p.phi) / (q.phi - p.phi);
      n = {phi, p.nc + (q.nc - p.nc) * t, p.ng + (q.ng - p.ng) * t, p.nq + (q.nq - p.nq) * t};
      break;
    }
  const double alpha = circle ? 1.2 : 1.0 + 0.2 * b / l, beta = circle ? 0.3 : 0.5 - 0.2 * b / l;
  const auto q = [&](double given, double factor) {
    const double theta = std::min(given, phi);  // θがφを超える場合は、φとする
    const double ic = std::pow(1 - theta / 90, 2);
    const double ig = phi > 0 ? std::pow(1 - theta / phi, 2) : 1;  // φ = 0: Nγ = 0, the term is nil whatever iγ is
    return factor * (ic * alpha * c * n.nc + ig * beta * g1 * b * n.ng + ic * g2 * df * n.nq);
  };
  if (const auto t = val(s, "theta_long_deg")) m.longQ = q(*t, 1.0 / 3);
  if (const auto t = val(s, "theta_short_deg")) m.shortQ = q(*t, 2.0 / 3);
  m.steps = {{"nc", n.nc}, {"ngamma", n.ng}, {"nq", n.nq}, {"alpha", alpha}, {"beta", beta}};
  m.text = "Nc " + num(n.nc) + "・Nγ " + num(n.ng) + "・Nq " + num(n.nq) + "、α " + num(alpha, 3) + "・β " + num(beta, 3) + "（" + str(s, "source") + "）";
  if (m.longQ) m.status = "ok";
  else m.text += "。未入力：長期の荷重の傾斜角 θ（鉛直なら 0）";
  if (!m.shortQ) m.text += "。短期は未入力：短期の荷重の傾斜角 θ";
  return m;
}

Method plateMethod(const json& ground) {
  Method m{"plate_test", "平板載荷試験からの計算（(2)項）"};
  m.basis = std::string(kNotice1113) + "(2)項：qa＝qt＋1/3・N'・γ2・Df（短期 2qt＋1/3・N'・γ2・Df）。qt は降伏荷重度の 1/2 と極限応力度の 1/3 の小さい方";
  const json p = section(ground, "plate_test");
  if (p.empty()) return m;
  m.status = "undecided";
  std::vector<std::string> missing;
  for (const auto& [key, name] : {std::pair<const char*, const char*>{"yield_kn_m2", "降伏荷重度"}, {"ultimate_kn_m2", "極限応力度"},
                                  {"gamma2_kn_m3", "γ2"}, {"df_m", "Df"}})
    if (!val(p, key)) missing.push_back(name);
  const SoilKind* soil = nullptr;
  for (const auto& k : kSoilKinds)
    if (str(p, "soil") == k.id) soil = &k;
  if (!soil) missing.push_back("地盤の種類（N'）");
  if (!missing.empty()) {
    m.text = "未入力：" + joined(missing);
    return m;
  }
  const double qt = std::min(*val(p, "yield_kn_m2") / 2, *val(p, "ultimate_kn_m2") / 3), depth = soil->n * *val(p, "gamma2_kn_m3") * *val(p, "df_m") / 3;
  m.longQ = qt + depth, m.shortQ = 2 * qt + depth, m.status = "ok";
  m.steps = {{"qt", qt}, {"n_dash", soil->n}, {"depth_term", depth}};
  m.text = "qt " + num(qt) + "、N' " + num(soil->n) + "（" + soil->name + "）、1/3・N'・γ2・Df＝" + num(depth) + "（" + str(p, "source") + "）";
  return m;
}

Method swsMethod(const SwsStudy& sws) {
  Method m{"sws", "SWS 試験からの計算（(3)項）"};
  m.basis = std::string(kNotice1113) + "(3)項：qa＝30＋0.6Nsw（短期 60＋1.2Nsw）";
  if (sws.status == "none") return m;
  m.status = "undecided";
  m.text = sws.text;
  if (sws.status != "ok" || !sws.nswMean) return m;
  m.status = "ok", m.longQ = *sws.qa, m.shortQ = 60 + 1.2 * *sws.nswMean;
  m.steps = {{"nsw_mean", *sws.nswMean}};
  m.text = "Nsw の平均 " + num(*sws.nswMean) + "（使った行 " + std::to_string(sws.rowsUsedCount) + "）";
  return m;
}

std::string qText(const std::optional<double>& v) { return v ? num(*v) + " kN/m²" : std::string("―"); }

json groundPart(const json& in, const Document& document, Report& r) {
  const json ground = section(in, "ground");
  const FoundationGround given = foundationGroundOf(document);
  const bool improved = !given.improvementDetail.empty() || (!given.improvement.empty() && given.improvement != "なし");
  const SwsStudy sws = swsStudyOf(given);

  std::vector<Method> methods;
  {
    Method m{"given", "入力した値（基礎・地盤の入力）"};
    m.basis = "地盤調査の報告書など（人の入力）";
    const json s = section(ground, "given_short");
    if (given.allowableKNm2) {
      m.status = "ok", m.longQ = *given.allowableKNm2, m.shortQ = val(s, "kn_m2");
      m.text = (given.basis.empty() ? std::string("求め方は未入力") : given.basis) + "（" + given.source + "）";
      // Lane structaudit2: no 項 of the notice (nor 令第93条's table) gives more than twice the long-term value: another unit, or another ground.
      const bool tooMuch = m.shortQ && *m.shortQ > 2 * *m.longQ + 0.05;
      if (tooMuch) m.text += "。短期の値 " + num(*m.shortQ) + " kN/m² は長期の 2 倍を超えています。告示のどの求め方でも 2 倍を超えないので、使いません（長期の値か単位を確かめます）", m.shortQ.reset();
      else m.text += m.shortQ ? "、短期：" + str(s, "source") : "。短期の値は未入力です（求め方によって長期の 2 倍とは限らないので、計算しません）";
    } else if (!s.empty()) {
      m.status = "undecided", m.text = "長期許容応力度が未入力です（構造・材料の入力 › 基礎・地盤）";
    }
    methods.push_back(m);
  }
  methods.push_back(tableMethod(ground));
  methods.push_back(soilMethod(ground));
  methods.push_back(plateMethod(ground));
  methods.push_back(swsMethod(sws));

  // Which one the contact pressure is compared with: the person's choice; else the value the person gave; else the only one there is.
  const std::string chosen = str(ground, "use");
  const Method* used = nullptr;
  std::string why, state = "未入力";
  if (!chosen.empty()) {
    const auto at = std::find_if(methods.begin(), methods.end(), [&](const Method& m) { return m.id == chosen; });
    const Method* m = at == methods.end() ? nullptr : &*at;
    if (!m) why = "選んだ求め方「" + chosen + "」がありません。どれで比べるかを選び直します";  // a file's
    else if (m->status == "ok") used = m;
    else why = "選んだ「" + m->name + "」が出せません：" + (m->status == "none" ? std::string("入力がありません") : m->text);
  } else if (methods.front().status == "ok") {
    used = &methods.front();
  } else if (improved) {
    why = "地盤を改良しています。改良後の値を設計書から入れます（構造・材料の入力 › 基礎・地盤 の長期許容応力度）";
  } else {
    std::vector<std::string> ready, pending;
    for (const Method& m : methods) {
      if (m.status == "ok") ready.push_back(m.name), used = &m;
      else if (m.status == "undecided") pending.push_back(m.name);
    }
    if (ready.size() > 1) used = nullptr, state = "要確認", why = "出せる値が複数あります（" + joined(ready) + "）。どれで比べるかを選びます";
    else if (ready.empty()) why = pending.empty() ? "地盤の値がありません。SWS の表・試験の値・地盤の種類・報告書の値のどれかを入れます" : "計算できる値がありません（" + joined(pending) + " の入力が足りません）";
  }
  if (used) state = "参考値";

  json list = json::array();
  for (const Method& m : methods) {
    list.push_back({{"id", m.id}, {"name", m.name}, {"status", m.status}, {"long_kn_m2", optional(m.longQ)}, {"short_kn_m2", optional(m.shortQ)},
                    {"text", m.text}, {"basis", m.basis}, {"steps", m.steps}});
    if (m.status == "none") continue;
    std::string value = m.longQ || m.shortQ ? "長期 " + qText(m.longQ) + "・短期 " + qText(m.shortQ) + "。" + m.text : m.text;
    if (improved && m.id != "given") value += "。改良前の地盤の値です";
    r.add("地盤", m.name, value, m.basis, m.status == "ok" ? (improved && m.id != "given" ? "要確認" : "参考値") : "未入力");
  }
  r.add("地盤", "比べる許容応力度", used ? used->name + "：長期 " + qText(used->longQ) + "・短期 " + qText(used->shortQ) : why, "令第93条", state);
  if (used && given.allowableKNm2 && used->id != "given" && used->longQ && std::abs(*used->longQ - *given.allowableKNm2) > 0.05)
    r.add("地盤", "基礎・地盤説明書との違い", "説明書の長期許容応力度は " + num(*given.allowableKNm2) + " kN/m²、ここで選んだ値は " + num(*used->longQ) + " kN/m²",
          "", "要確認");

  // 第2 ただし書: the layers that sank matter for (3)項, and for any 項 where the ground may liquefy.
  const std::string liq = str(ground, "liquefaction");
  r.add("地盤", "地震時の液状化のおそれ", liq.empty() ? "未入力" : (liq == "none" ? "なし（" : "あり（") + str(ground, "liquefaction_source") + "）",
        std::string(kNotice1113) + " ただし書", liq.empty() ? "未入力" : liq == "none" ? "入力済み" : "要確認");
  const bool asks = liq == "possible" || (used && (used->id == "sws" || (used->id == "given" && sws.status != "none")));
  std::string settlement = "none";
  if (asks) {
    std::string words, st;
    if (sws.status == "none") settlement = "undecided", st = "未評価", words = "自沈層の有無が分かりません（SWS の表が未入力）。液状化のおそれのある地盤では、自沈層があれば沈下の検討が要ります";
    else if (sws.settlementStatus == "needed")
      settlement = "undecided", st = "未評価", words = "告示に当たる自沈層が " + std::to_string(sws.sinkApplies) + " か所あります。沈下の検討の記録がありません";
    else if (sws.settlementStatus == "recorded") settlement = "recorded", st = "記録済み", words = sws.settlementText + "（内容は判定しません）";
    else {
      const json study = parsed(swsStudyJson(given));
      const std::string below = str(study, "below");
      if (below.empty() && study.contains("base_depth_mm")) settlement = "not_needed", st = "該当なし", words = "告示に当たる自沈層はありません";
      else settlement = "undecided", st = "要確認", words = below.empty() ? std::string("基礎の底の深さが未入力です") : below;
    }
    r.add("地盤", "自沈層と沈下の検討", words, std::string(kNotice1113) + " ただし書：底から 2 m 以内 1 kN 以下、2 m 超 5 m 以内 500 N 以下の自沈", st);
  }
  // Lane structaudit2: a value of an SWS survey without its table: whether a layer sank is known to nobody here. Said, and the person decides.
  if (!asks && used && used->id == "given" && !improved && (given.surveyMethod + given.basis).find("スクリュー") != std::string::npos)
    r.add("地盤", "自沈層と沈下の検討", "SWS の表が無いので、自沈層の有無を見ていません。報告書で確かめます", std::string(kNotice1113) + " ただし書", "要確認");
  return {{"methods", list},
          {"used", used ? json(used->id) : json()},
          {"used_name", used ? json(used->name) : json()},
          {"why", why.empty() ? json() : json(why)},
          {"long_kn_m2", used ? optional(used->longQ) : json()},
          {"short_kn_m2", used ? optional(used->shortQ) : json()},
          {"settlement", settlement},
          {"improved", improved}};
}

json rebarPart(const json& in, const FoundationContact& contact, Report& r) {
  const json given = section(in, "rebar");
  std::string grade = str(given, "grade"), from = str(given, "source");
  if (grade.empty()) grade = contact.grade, from = "基礎の配筋の入力";
  json out = {{"grade", grade.empty() ? json() : json(grade)}, {"f_n_mm2", nullptr}, {"rows", json::array()}};
  if (grade.empty()) {
    r.add("鉄筋", "種類", "未入力", kLaw90, "未入力");
    return out;
  }
  std::string upper;
  for (const char c : grade)
    if (c != ' ' && c != '-') upper += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  const RebarRow* row = nullptr;
  std::string names;
  for (const auto& k : kRebar) {
    names += (names.empty() ? "" : "・") + std::string(k.grade);
    if (upper == k.grade) row = &k;
  }
  // Lane decided1 (the owner, docs/406 その 41): today's JIS name SD295 is worked out as 295, the notice's table still having the two
  // former names (both 295): said beside it.
  const bool todays = upper == "SD295";
  if (todays) row = std::find_if(std::begin(kRebar), std::end(kRebar), [](const RebarRow& k) { return std::string(k.grade) == "SD295A"; });
  if (!row) {
    r.add("鉄筋", "種類",
          grade + "（" + from + "）は、読んだ告示の表に同じ名前がありません。表の名前：" + names,
          "平12建告第2464号 第1の表", "未評価");
    return out;
  }
  const double f = row->f;
  out["f_n_mm2"] = f, out["grade"] = row->grade;
  r.add("鉄筋", "種類と基準強度 F", (todays ? upper : std::string(row->grade)) + "：F " + num(f) + " N/mm²（" + from + "）" +
            (todays ? "。告示の表は前の名前（SD295A・SD295B）のままで、どちらも 295 です" : ""), "平12建告第2464号 第1の表", "参考値");
  const auto line = [&](const std::string& name, const std::string& id, std::optional<double> lc, double lt, double ls, std::optional<double> sc, double st,
                        double ss, const std::string& note) {
    out["rows"].push_back({{"id", id}, {"name", name}, {"long", {{"compression", optional(lc)}, {"tension", lt}, {"shear_reinforcement", ls}}},
                           {"short", {{"compression", optional(sc)}, {"tension", st}, {"shear_reinforcement", ss}}}, {"note", note}});
    const auto three = [](const std::optional<double>& c, double t, double s) {
      return "圧縮 " + (c ? num(*c, 1) : std::string("―")) + "・引張り " + num(t, 1) + "・せん断補強 " + num(s, 1);
    };
    r.add("鉄筋", name, "長期 " + three(lc, lt, ls) + "／短期 " + three(sc, st, ss) + "（N/mm²）" + note, kLaw90, "参考値");
  };
  const double base = f / 1.5;
  if (row->kind == 'r') {
    line("丸鋼", "round", std::min(base, 155.0), std::min(base, 155.0), std::min(base, 195.0), f, f, std::min(f, 295.0), "");
  } else if (row->kind == 'd') {
    line("異形鉄筋 径 28 mm 以下", "deformed_to_28", std::min(base, 215.0), std::min(base, 215.0), std::min(base, 195.0), f, f, std::min(f, 390.0), "");
    line("異形鉄筋 径 28 mm を超える", "deformed_over_28", std::min(base, 195.0), std::min(base, 195.0), std::min(base, 195.0), f, f, std::min(f, 390.0), "");
  } else {
    line("溶接金網（鉄線の径 4 mm 以上）", "mesh", std::nullopt, base, base, std::nullopt, f, f, "。短期の引張りは床版に用いる場合に限ります");
  }
  return out;
}

void sd295Note(const Document& document, const json& rebar, Report& r) {
  std::string used;
  const auto by = [&](bool here, const char* name) {
    if (here) used += (used.empty() ? "" : "・") + std::string(name);
  };
  by(rebar.value("grade", json()) == "SD295" && rebar.at("f_n_mm2").is_number(), "基礎の鉄筋");
  const json beams = json::parse(foundationBeamInputs(document), nullptr, false), sill = json::parse(document.settings().sillCheck, nullptr, false);
  by(beams.is_object() && beams.contains("steel") && beams.at("steel").value("grade", json()) == "SD295", "基礎梁と底盤の鉄筋");
  by(sill.is_object() && sill.contains("bolts") && sill.at("bolts").dump().find("\"sd295\"") != std::string::npos, "土台のアンカー");
  if (!used.empty())
    r.add("鉄筋", "SD295 の名前", "SD295 は、F 295 N/mm² として計算しています（" + used + "。どの章も同じ値）。告示の表にあるのは前の名前（SD295A・SD295B）で、SD295 の名前はまだありません", "平12建告第2464号 第1の表", "参考値");
}

json concretePart(const json& in, const FoundationContact& contact, Report& r) {
  const json given = section(in, "concrete");
  std::optional<double> fc = val(given, "fc_n_mm2");
  std::string from = str(given, "source");
  if (!fc) fc = contact.concreteFc, from = "基礎の配筋の入力";
  json out = {{"fc_n_mm2", optional(fc)}, {"f_n_mm2", nullptr}};
  if (!fc) {
    r.add("コンクリート", "設計基準強度", "未入力", kLaw91, "未入力");
    return out;
  }
  const bool light = given.contains("lightweight") && given.at("lightweight") == true;
  double f = *fc;
  std::string words = "F " + num(f, 1) + " N/mm²" + (light ? "（軽量骨材）" : "") + "（" + from + "）";
  if (const auto cap = val(given, "fc_cap_n_mm2"); cap && f > *cap) f = *cap, words += "。特定行政庁の規則の上限 " + num(f, 1) + " N/mm² を F にします";
  // 令74条1項一号 speaks of the 四週圧縮強度 (12, 軽量 9 or more): an F under it is worth a word, not a verdict.
  const double least = light ? 9 : 12;
  const bool low = *fc < least - 1e-9;
  if (low) words += "。令第74条の四週圧縮強度の下限 " + num(least) + " N/mm² を下回ります";
  out["f_n_mm2"] = f;
  r.add("コンクリート", "設計基準強度", words, std::string(kLaw91) + "・令第74条", low ? "要確認" : "参考値");

  const double comp = f / 3, tens = f <= 21 ? f / 30 : 0.49 + f / 100;  // 引張り and せん断 share the cell of the 令's table
  const double top = f <= 22.5 ? f / 15 : 0.9 + 2 * f / 75, other = f <= 22.5 ? f / 10 : 1.35 + f / 25, round = light ? 0.6 : 0.7;
  const auto pair = [](double v) { return json{{"long", v}, {"short", 2 * v}}; };
  out["compression"] = pair(comp), out["tension"] = pair(tens), out["shear"] = pair(tens), out["bond_round"] = pair(round);
  out["bond_deformed_beam_top"] = pair(top), out["bond_deformed_other"] = pair(other);
  const auto line = [&](const std::string& name, double v, const std::string& basis) {
    r.add("コンクリート", name, "長期 " + num(v, 3) + "・短期 " + num(2 * v, 3) + " N/mm²", basis, "参考値");
  };
  const std::string tensBasis = f <= 21 ? std::string(kLaw91) + "：F/30（短期は 2 倍）" : std::string(kNotice1450) + " 第2：0.49＋F/100（F が 21 を超える時。短期は令第91条の 2 倍）";
  line("圧縮", comp, std::string(kLaw91) + "：F/3（短期は 2 倍）");
  line("引張り", tens, tensBasis);
  line("せん断", tens, tensBasis);
  line("付着（丸鋼）", round, std::string(kLaw91) + (light ? "：0.6（軽量骨材。短期は 2 倍）" : "：0.7（短期は 2 倍）"));
  line("付着（異形鉄筋・はりの上端）", top, std::string(kNotice1450) + " 第1：" + (f <= 22.5 ? "F/15" : "0.9＋2F/75") + "（短期は 2 倍）");
  line("付着（異形鉄筋・その他の位置）", other, std::string(kNotice1450) + " 第1：" + (f <= 22.5 ? "F/10" : "1.35＋F/25") + "（短期は 2 倍）");
  return out;
}

json contactPart(const json& in, const FoundationContact& contact, const BuildingWeight* weight, const json& ground, Report& r) {
  const json loads = section(in, "loads");
  const char* basis = "令第82条・平12建告第1347号 第2（力の釣り合い：重さ÷底の面積）";
  json out = {{"area_m2", contact.problem.empty() ? json(contact.areaM2) : json()}, {"concrete_volume_m3", contact.problem.empty() ? json(contact.volumeM3) : json()},
              {"long", nullptr}, {"short", nullptr}, {"parts", json::array()}};
  r.add("接地圧", "地盤に接する面積", contact.problem.empty() ? num(contact.areaM2) + " m²（" + contact.text + "）" : contact.problem, "モデルの基礎の形",
        contact.problem.empty() ? "モデルの値" : "未評価");
  const std::string unsettled = ground.value("settlement", std::string()) == "undecided" ? "。沈下の検討は別に要ります（自沈層と沈下の検討の行）" : "";
  const auto compare = [&](const std::string& item, double sigma, const std::string& how, const char* qaKey) {
    const auto qa = val(ground, qaKey);
    std::string value = num(sigma) + " kN/m²（" + how + "）", state = "未評価";
    if (!qa) value += "。比べる地盤の許容応力度が" + std::string(std::string(qaKey) == "short_kn_m2" ? "ありません（短期）" : "ありません（長期）"), state = "未入力";
    else {
      const bool within = sigma <= *qa + 1e-9;
      value += (within ? " ≦ " : " ＞ ") + num(*qa) + " kN/m²（比 " + num(sigma / *qa) + "）" + unsettled;
      state = within ? "参考値内" : "参考値を超える";
    }
    r.add("接地圧", item, value, basis, state);
    return json{{"pressure_kn_m2", sigma}, {"allowable_kn_m2", optional(qa)}, {"ratio", qa ? json(sigma / *qa) : json()}, {"state", state}};
  };

  // The foundation's own weight and the earth on it: the same for the long and the short term.
  std::vector<std::string> missing;
  std::optional<double> own = val(loads, "foundation_kn");
  std::string ownText = own ? "基礎 " + num(*own) : "";
  if (!own)
    if (const auto unit = val(loads, "concrete_unit_kn_m3"); unit && contact.problem.empty()) {
      own = *unit * contact.volumeM3;
      ownText = "基礎 " + num(*own) + "（" + num(contact.volumeM3) + " m³×" + num(*unit) + "）";
    } else if (weight && weight->concreteUnit && contact.problem.empty()) {
      own = *weight->concreteUnit * contact.volumeM3;
      ownText = "基礎 " + num(*own) + "（" + num(contact.volumeM3) + " m³×" + num(*weight->concreteUnit) + "。" + weight->concreteFrom + "）";
    }
  if (!own) missing.push_back("基礎の重さ（kN、又は鉄筋コンクリートの単位の重さ）");
  const std::optional<double> soil = val(loads, "soil_kn");
  if (contact.strip && !soil) missing.push_back("布基礎の底盤の上の土の重さ（無ければ 0）");
  const auto whole = [&](const char* key, const std::optional<double>& handed, const std::string& item, const char* qaKey, bool ask) -> json {
    std::optional<double> up = val(loads, key);
    std::string upFrom = str(loads, "source");
    if (!up && handed) up = handed, upFrom = weight->source;
    if (!up && !ask) {
      r.add("接地圧", item, "未入力：基礎より上の建物の重さ", basis, "未入力");
      return nullptr;
    }
    std::vector<std::string> lacks = missing;
    if (!up) lacks.insert(lacks.begin(), "基礎より上の建物の重さ");
    if (contact.piled) {
      r.add("接地圧", item, "基礎ぐいのある基礎です。荷重はくいが受けるので、底の面積では比べません", basis, "対象外");
      return nullptr;
    }
    if (!contact.problem.empty() || !lacks.empty()) {
      r.add("接地圧", item, lacks.empty() ? "底の面積がありません" : "未入力：" + joined(lacks) + "（合計を出しません）", basis, lacks.empty() ? "未評価" : "未入力");
      return nullptr;
    }
    const double total = *up + *own + soil.value_or(0);
    json one = compare(item, total / contact.areaM2,
                       "建物 " + num(*up) + "＋" + ownText + (soil ? "＋土 " + num(*soil) : "") + "＝" + num(total) + " kN ÷ " + num(contact.areaM2) + " m²。" + upFrom, qaKey);
    one["total_kn"] = total;
    return one;
  };
  out["long"] = whole("building_long_kn", weight ? weight->longKN : std::nullopt, "全体の平均（長期）", "long_kn_m2", true);
  out["short"] = whole("building_short_kn", weight ? weight->shortKN : std::nullopt, "全体の平均（短期）", "short_kn_m2", false);
  if (loads.contains("parts"))
    for (const auto& p : loads.at("parts")) {
      const std::string name = str(p, "name");
      const auto area = val(p, "area_m2"), l = val(p, "long_kn"), s = val(p, "short_kn");
      json one = {{"name", name}, {"long", nullptr}, {"short", nullptr}};
      if (!area || (!l && !s)) r.add("接地圧", name, std::string("未入力：") + (!area ? "底の面積" : "力（長期か短期）"), basis, "未入力");
      else {
        const auto how = [&](double n) { return num(n) + " kN ÷ " + num(*area, 3) + " m²。" + str(p, "source"); };
        if (l) one["long"] = compare(name + "（長期）", *l / *area, how(*l), "long_kn_m2");
        if (s) one["short"] = compare(name + "（短期）", *s / *area, how(*s), "short_kn_m2");
      }
      out["parts"].push_back(one);
    }
  return out;
}

// The downward level faces of a shape, brought to z = 0.
void levelFaces(const TopoDS_Shape& shape, TopTools_ListOfShape& out) {
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    gp_Dir normal = surface.Plane().Axis().Direction();
    if (!surface.Plane().Direct()) normal.Reverse();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    if (normal.Z() > -0.999) continue;
    gp_Trsf down;
    down.SetTranslation(gp_Vec(0, 0, -surface.Plane().Location().Z()));
    out.Append(BRepBuilderAPI_Transform(BRepBuilderAPI_Copy(face).Shape(), down, Standard_True).Shape());
  }
}
double areaOf(const TopoDS_Shape& shape) {
  GProp_GProps props;
  BRepGProp::SurfaceProperties(shape, props);
  return std::abs(props.Mass());
}
}  // namespace

Result<std::string> groundStressText(const std::string& current, const std::string& changes) {
  try {
    const json in = json::parse(changes, nullptr, false);
    known(in, "許容応力度の入力", {"ground", "rebar", "concrete", "loads"});
    json out = parsed(current);
    const auto put = [&](const char* key, auto read) {
      if (!in.contains(key)) return;
      const json before = section(out, key);
      out.erase(key);
      const json& given = in.at(key);
      if (given.is_null() || (given.is_object() && given.empty())) return;
      if (json made = read(given, before); !made.empty()) out[key] = made;
    };
    put("ground", [](const json& g, const json& before) { return groundInput(g, before); });
    put("rebar", [](const json& g, const json&) { return rebarInput(g); });
    put("concrete", [](const json& g, const json&) { return concreteInput(g); });
    put("loads", [](const json& g, const json&) { return loadsInput(g); });
    return out.dump();
  } catch (const Bad& bad) {
    return Result<std::string>::failure(bad.words);
  } catch (const json::exception&) {
    return Result<std::string>::failure("許容応力度の入力が読めません");
  }
}

FoundationContact foundationContactOf(const Document& document) {
  FoundationContact c;
  TopTools_ListOfShape faces;
  std::set<std::string> grades;
  std::set<double> strengths;
  std::vector<std::string> plans, left;
  bool missing = false;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs")) continue;
    const json& in = manifest.at("inputs");
    const std::string name = root.name.empty() ? std::string("基礎") : root.name;
    if (in.value("type", std::string("strip")) == "pads") {
      left.push_back(name + "（独立基礎：基礎・地盤説明書の接地圧の行）");
      continue;
    }
    (in.value("type", std::string("strip")) == "mat" ? c.mat : c.strip) = true;
    c.piled = c.piled || (in.contains("piles") && in.at("piles").is_object());
    if (in.contains("rebar") && in.at("rebar").is_object()) {
      const json& rebar = in.at("rebar");
      if (const std::string g = str(rebar, "grade"); !g.empty()) grades.insert(g);
      if (const auto fc = val(rebar, "concrete_fc")) strengths.insert(*fc);
    }
    plans.push_back(name);
    bool outdoor = false;
    if (manifest.contains("parts") && manifest.at("parts").is_object())
      for (const auto& [id, stamp] : manifest.at("parts").items()) {
        (void)stamp;
        const Object* part = document.find(id);
        if (!part) {
          missing = true;
          continue;
        }
        const auto kind = part->attributes.find("kind");
        if (kind == part->attributes.end()) continue;
        const std::string& k = kind->second;
        outdoor = outdoor || k == "foundation_post_footing" || k == "foundation_terrace" || k == "foundation_earth_floor";
        if (k != "foundation_slab" && k != "foundation_edge_footing" && k != "foundation_footing" && k != "foundation_stem" && k != "foundation_ground_beam" &&
            k != "foundation_step")
          continue;
        const TopoDS_Shape shape = document.worldShape(*part);
        if (shape.IsNull()) continue;
        c.volumeM3 += geom::volume(shape) / 1e9;
        // A stem stands on the 底盤: its own bottom touches the ground only where the plan has none under it, which it never does.
        // Lane refbuild6: the sloped concrete of a step lies under the slab beside it, which is counted there.
        if (k != "foundation_stem" && k != "foundation_step") levelFaces(shape, faces);
      }
    if (outdoor) left.push_back("ポーチ・テラス・土間の基礎");
  }
  for (const auto& g : grades) c.grade += (c.grade.empty() ? "" : "、") + g;
  if (strengths.size() == 1) c.concreteFc = *strengths.begin();
  if (!c.mat && !c.strip) {
    c.problem = "モデルに布基礎・べた基礎の計画がありません";
    return c;
  }
  if (missing) {
    c.problem = "基礎の計画の部材が欠けています。基礎を作り直します";
    return c;
  }
  try {
    if (faces.Extent() == 1) {
      c.areaM2 = areaOf(faces.First()) / 1e6;
    } else if (faces.Extent() > 1) {
      TopTools_ListOfShape arguments;
      arguments.Append(faces.First());
      faces.RemoveFirst();
      BRepAlgoAPI_Fuse fuse;
      fuse.SetArguments(arguments);
      fuse.SetTools(faces);
      fuse.SetNonDestructive(Standard_True);  // lane fuzz1
      fuse.Build();
      if (fuse.IsDone() && !fuse.HasErrors()) c.areaM2 = areaOf(fuse.Shape()) / 1e6;
    }
  } catch (const Standard_Failure&) {
    c.areaM2 = 0;
  }
  if (!(c.areaM2 > 0)) {
    c.problem = "基礎の底の面積を形から読めません";
    return c;
  }
  c.text = joined(plans) + " の底盤の下面を上から見た面積";
  if (!left.empty()) c.text += "。入れていない物：" + joined(left);
  return c;
}

std::string groundStressReport(const Document& document, const std::string* inputs, const FoundationContact* contact, const BuildingWeight* weight) {
  const json in = parsed(inputs ? *inputs : document.settings().groundStress);
  const FoundationContact measured = contact ? *contact : foundationContactOf(document);
  Report r;
  const json ground = groundPart(in, document, r);
  json rebar = rebarPart(in, measured, r);
  sd295Note(document, rebar, r);
  const json concrete = concretePart(in, measured, r);
  const json pressure = contactPart(in, measured, weight, ground, r);
  // Lane structaudit2: the row of the layers that sank says 未評価; the chapter must not be 「以内」 over it.
  json missing = json::array();
  if (ground.value("settlement", std::string()) == "undecided") missing.push_back("自沈層と沈下の検討（許容応力度と接地圧の表の行。基礎・地盤の入力の SWS の表・基礎の底の深さ・沈下の検討の記録）");
  json choices = json::object();
  for (const auto& g : kGroundTable) choices["ground_rows"].push_back({{"id", g.id}, {"name", g.name}, {"long_kn_m2", g.longKNm2}});
  for (const auto& k : kSoilKinds) choices["plate_soils"].push_back({{"id", k.id}, {"name", k.name}, {"n_dash", k.n}});
  for (const auto& k : kRebar) choices["rebar_grades"].push_back({{"id", k.grade}, {"f_n_mm2", k.f}});
  return json{
      {"inputs", in},
      {"ground", ground},
      {"rebar", rebar},
      {"concrete", concrete},
      {"contact", pressure},
      {"rows", r.rows},
      {"missing", missing},
      {"choices", choices},
      {"notes",
       {"どの値も参考値です。適合・安全を確かめたものではありません。",
        "接地圧は、力を底の面積で割った平均です。偏り（転倒の力・壁の線ごとの集まり）は入っていません。線や部分ごとに見る時は、部分の行に力と面積を入れます。",
        "長期の力は G＋P（多雪区域の積雪時は＋0.7S）、短期の力は積雪・暴風・地震の組合せ（令第82条の表）を、設計者が入れます。",
        "底盤・立上りの曲げとせん断の検定、沈下の計算、くいの支持力は入っていません。"}},
      {"sources",
       {"建築基準法施行令 第82条・第90条・第91条・第93条：https://laws.e-gov.go.jp/law/325CO0000000338（325CO0000000338_20261124_508CO0000000355）",
        "平成13年国土交通省告示第1113号 第2（平成19年告示第1232号までの本文）：https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf 28〜30頁、"
        "https://www.ktr.mlit.go.jp/ktr_content/content/000707901.pdf 9〜10頁。令和6年告示第1005号 第八条（試験の名前）：https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf",
        "平成12年建設省告示第2464号 第1（平成19年告示第623号までの本文）：https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006510.pdf",
        "平成12年建設省告示第1450号 第1・第2：https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006498.pdf",
        "平成12年建設省告示第1347号 第2：https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf", "確認日：2026-12-24"}}}
      .dump();
}

}  // namespace sbr::doc
