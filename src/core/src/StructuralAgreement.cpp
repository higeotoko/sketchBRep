// Lane struct1 (docs/lanes/structurecalc.md): the same thing in several chapters of the 許容応力度計算 (a storey's force, the snow, the timber, the
// concrete ...), put side by side as each chapter's answer has it. A person may type a value in one chapter only (theirs goes first
// there): then the chapters are not of one house, and the overview says so instead of 「参考値内」. See StructuralChain.h.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/StructuralChain.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

const json& at(const json& j, const char* key) {
  static const json nothing;
  return j.is_object() && j.contains(key) ? j.at(key) : nothing;
}
std::optional<double> numberAt(const json& j, const char* key) {
  const json& v = at(j, key);
  return v.is_number() ? std::optional<double>(v.get<double>()) : std::nullopt;
}
std::string wordsAt(const json& j, const char* key) {
  const json& v = at(j, key);
  return v.is_string() ? v.get<std::string>() : std::string();
}
std::string shown(double v) {
  char text[64];
  std::snprintf(text, sizeof text, "%.3f", v);
  std::string s = text;
  s.erase(s.find_last_not_of('0') + 1);
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s == "-0" ? "0" : s;
}

struct Use {
  std::string chapter, value;
  std::optional<double> number;
};
struct Shared {
  std::string what, unit;
  double slack = 0;  // the chapters write their numbers rounded, each in its own way
  std::vector<Use> uses;
  void add(const std::string& chapter, std::optional<double> v) {
    if (v) uses.push_back({chapter, shown(*v), v});
  }
  void add(const std::string& chapter, const std::string& v) {
    if (!v.empty()) uses.push_back({chapter, v, std::nullopt});
  }
};
}  // namespace

std::string structuralAgreement(StructuralChain& chain) {
  std::map<std::string, json> kept;
  const auto of = [&](const std::string& id) -> const json& {
    if (const auto it = kept.find(id); it != kept.end()) return it->second;
    json j = json::parse(chain.answer(id), nullptr, false);
    return kept[id] = j.is_object() ? std::move(j) : json::object();
  };
  std::vector<Shared> all;

  // ---- the storeys' forces: the first chapter's, the walls', the overturning's (found by the floor's place from the bottom)
  const json &seismic = of("seismic"), &wind = of("wind"), &walls = of("wall_lines"), &pressure = of("pressure");
  const json& storeys = at(walls, "storeys");
  const auto turning = [&](const char* direction, const char* cause, std::size_t i) -> std::optional<double> {
    for (const auto& o : at(pressure, "overturning"))
      if (wordsAt(o, "direction") == direction && wordsAt(o, "cause") == cause)
        if (const json& forces = at(o, "forces"); forces.is_array() && forces.size() == storeys.size() && i < forces.size()) return numberAt(forces[i], "q_kn");
    return std::nullopt;
  };
  // structaudit2: 風圧力's own force of the storey (of both ways of the wind the greater), by its place from the bottom: the two chapters after it may
  // both have a smaller one typed.
  std::vector<std::pair<double, std::string>> windFloors;
  if (at(wind, "storeys").is_array())
    for (const auto& s : at(wind, "storeys")) windFloors.emplace_back(numberAt(s, "fl").value_or(0), wordsAt(s, "floor"));
  std::sort(windFloors.begin(), windFloors.end());
  const auto blown = [&](const std::string& axis, std::size_t i) -> std::optional<double> {
    if (!storeys.is_array() || windFloors.size() != storeys.size()) return std::nullopt;
    std::optional<double> most;
    const auto take = [&](const json& rows) {
      if (rows.is_array())
        for (const auto& row : rows)
          if (const auto kn = numberAt(row, "shear_kn"); kn && wordsAt(row, "floor") == windFloors[i].second && wordsAt(row, "direction") == axis) most = std::max(most.value_or(0), *kn);
    };
    take(at(wind, "rows"));
    if (at(wind, "sides").is_array())
      for (const auto& side : at(wind, "sides")) take(at(side, "storeys"));
    return most;
  };
  for (std::size_t i = 0; storeys.is_array() && i < storeys.size(); ++i) {
    const std::string name = wordsAt(storeys[i], "name");
    const json& earthquake = at(seismic, "storeys");
    Shared q{name + "の地震層せん断力", "kN", 0.01, {}};
    if (earthquake.is_array() && earthquake.size() == storeys.size()) q.add("seismic", numberAt(earthquake[i], "qi_kn"));
    for (const auto& dir : at(storeys[i], "directions")) {
      const std::string axis = wordsAt(dir, "direction");
      if (axis == "X") q.add("wall_lines", numberAt(dir, "qe_kn"));
      Shared w{name + "の風圧力（" + axis + " 方向）", "kN", 0.01, {}};
      w.add("wind", blown(axis, i));
      w.add("wall_lines", numberAt(dir, "qw_kn"));
      w.add("pressure", turning(axis.c_str(), "wind", i));
      all.push_back(std::move(w));
    }
    q.add("pressure", turning("X", "earthquake", i));
    all.push_back(std::move(q));
  }

  // ---- the site: snow and wind
  const json &posts = of("posts"), &members = of("members"), &eaves = of("eaves");
  const auto region = [](const std::string& v) { return v == "heavy" ? std::string("多雪区域") : v == "general" ? std::string("多雪区域でない") : std::string(); };
  Shared heavy{"多雪区域かどうか", "", 0, {}};
  if (const json& v = at(at(at(seismic, "factors"), "heavy_snow"), "value"); v.is_boolean()) heavy.add("seismic", region(v.get<bool>() ? "heavy" : "general"));
  heavy.add("posts", region(wordsAt(at(posts, "conditions"), "snow_region"))), heavy.add("members", region(wordsAt(at(members, "snow"), "region")));
  all.push_back(std::move(heavy));
  Shared snow{"積雪荷重（水平面 1 ㎡）", "N/㎡", 0.2, {}};
  snow.add("posts", numberAt(at(posts, "conditions"), "snow_n_m2")), snow.add("members", numberAt(at(members, "snow"), "n_per_m2"));
  all.push_back(std::move(snow));
  // structaudit2: 多雪区域: the whole roof's S is typed in 重さと地震力 and in 接地圧と転倒, and the columns have it from the model. Told when one typed is
  // smaller than the model's (the earthquake's: than the 0.35 S of 令第82条の表, for a person may have typed it lessened).
  if (wordsAt(at(posts, "conditions"), "snow_region") == "heavy")
    if (const auto m2 = numberAt(at(posts, "balance"), "applied_snow_m2"), perM2 = numberAt(at(posts, "conditions"), "snow_n_m2"); m2 && perM2 && *m2 * *perM2 > 0) {
      const double whole = *m2 * *perM2 / 1000;
      std::optional<double> quake;
      if (const json& rows = at(seismic, "storey_inputs"); rows.is_array())
        for (const auto& row : rows)
          if (const auto kn = numberAt(row, "snow_kn")) quake = quake.value_or(0) + *kn;
      const auto ground = numberAt(at(at(pressure, "inputs"), "snow"), "kn");
      Shared roof{"屋根全体の積雪荷重 S", "kN", 0, {}}, shaken{"地震力に入れる屋根の積雪荷重（柱の章の S の 0.35 倍より小さい）", "kN", 0, {}};
      roof.add("posts", whole), roof.add("pressure", ground);
      shaken.add("posts", 0.35 * whole), shaken.add("seismic", quake);
      if (ground && *ground < 0.98 * whole) all.push_back(std::move(roof));
      if (quake && *quake < 0.98 * 0.35 * whole) all.push_back(std::move(shaken));
    }
  Shared q{"速度圧 q", "N/㎡", 0.2, {}};
  q.add("wind", numberAt(wind, "q_n_m2")), q.add("posts", numberAt(at(posts, "conditions"), "wind_q_n_m2")), q.add("eaves", numberAt(at(eaves, "wind"), "q_n_m2"));
  all.push_back(std::move(q));
  Shared height{"建築物の高さ", "m", 0.051, {}};  // a person writes 7.4 for the model's 7.395
  height.add("seismic", numberAt(at(at(seismic, "factors"), "height"), "value")), height.add("wind", numberAt(at(wind, "height"), "height_m"));
  height.add("eaves", numberAt(at(eaves, "wind"), "height_m"));
  // structaudit2: the size the 要否 is judged by (the greater of the 計画概要's and the model's) is the size that was worked out: told when it is not.
  const json& facts = at(of("route"), "facts");
  if (const auto h = numberAt(facts, "height_m"); h && !height.uses.empty() && std::abs(*h - *height.uses.front().number) > height.slack) height.add("route", h);
  all.push_back(std::move(height));

  // structaudit2: the person's 偏心率 lets the 四分割 and 1899号 第三号 go; told when 鉛直構面 has a greater one.
  if (const auto typed = numberAt(at(of("route"), "inputs"), "eccentricity")) {
    std::optional<double> most;
    if (storeys.is_array())
      for (const auto& s : storeys)
        for (const auto& dir : at(s, "directions"))
          if (const auto e = numberAt(dir, "eccentricity")) most = std::max(most.value_or(0), *e);
    if (most && *typed < *most - 0.005) {
      Shared one{"偏心率の最大（各階・各方向）", "", 0, {}};
      one.add("wall_lines", most), one.add("route", typed);
      all.push_back(std::move(one));
    }
  }
  Shared count{"地上の階の数", "階", 0, {}};
  count.add("route", numberAt(facts, "storeys"));
  if (const json& s = at(seismic, "storeys"); s.is_array() && !s.empty()) count.add("seismic", static_cast<double>(s.size()));
  if (storeys.is_array() && !storeys.empty()) count.add("wall_lines", static_cast<double>(storeys.size()));
  if (std::any_of(count.uses.begin(), count.uses.end(), [&](const Use& u) { return std::abs(*u.number - *count.uses.front().number) > 1e-9; })) all.push_back(std::move(count));
  // the floors' live load (令第85条第1項の表（一）（ろ）), typed in one of the two that carry it down
  const auto postLive = numberAt(at(at(posts, "input"), "live"), "n_m2"), groundLive = numberAt(at(at(pressure, "inputs"), "live"), "n_m2");
  if (postLive.value_or(1300) != groundLive.value_or(1300) && at(posts, "columns").is_array() && at(pressure, "regions").is_array()) {
    Shared live{"床の積載荷重（柱・基礎の計算用）", "N/㎡", 0.5, {}};
    live.add("posts", postLive.value_or(1300)), live.add("pressure", groundLive.value_or(1300));
    all.push_back(std::move(live));
  }

  // ---- the materials
  const json &sill = of("sill"), &ground = of("ground"), &beams = of("foundation_beams");
  for (const auto& [name, post, member] : {std::array<const char*, 3>{"柱の圧縮の基準強度 Fc", "timber_fc", "fc"}, std::array<const char*, 3>{"柱の曲げの基準強度 Fb", "timber_fb", "fb"}}) {
    Shared timber{name, "N/mm²", 0.001, {}};
    timber.add("posts", numberAt(at(posts, "conditions"), post)), timber.add("members", numberAt(at(members, "column_timber"), member));
    all.push_back(std::move(timber));
  }
  Shared bearing{"土台のめり込みの基準強度 Fcv", "N/mm²", 0.001, {}};
  bearing.add("sill", numberAt(at(sill, "sill"), "fcv")), bearing.add("posts", numberAt(at(posts, "conditions"), "sill_fcv"));
  all.push_back(std::move(bearing));
  Shared concrete{"基礎のコンクリートの設計基準強度", "N/mm²", 0.001, {}}, steel{"基礎の鉄筋の種類", "", 0, {}};
  concrete.add("sill", numberAt(at(at(sill, "input"), "concrete"), "fc")), concrete.add("ground", numberAt(at(ground, "concrete"), "f_n_mm2"));
  steel.add("ground", wordsAt(at(ground, "rebar"), "grade"));
  for (const auto& m : at(beams, "materials")) concrete.add("foundation_beams", numberAt(m, "concrete_f_n_mm2")), steel.add("foundation_beams", wordsAt(m, "grade"));
  all.push_back(std::move(concrete)), all.push_back(std::move(steel));
  Shared soil{"地盤の長期の許容応力度", "kN/m²", 0.01, {}};
  soil.add("ground", numberAt(at(ground, "ground"), "long_kn_m2")), soil.add("pressure", numberAt(at(pressure, "ground"), "long_kn_m2"));
  all.push_back(std::move(soil));
  Shared soilShort{"地盤の短期の許容応力度", "kN/m²", 0.01, {}}, unit{"鉄筋コンクリートの単位の重さ", "kN/m³", 0.001, {}};
  const json& typed = at(pressure, "inputs");
  soilShort.add("ground", numberAt(at(ground, "ground"), "short_kn_m2")), soilShort.add("pressure", numberAt(at(typed, "qa_short"), "kn_m2"));
  unit.add("ground", numberAt(at(at(ground, "inputs"), "loads"), "concrete_unit_kn_m3")), unit.add("pressure", numberAt(at(typed, "concrete_unit"), "kn_m3"));
  all.push_back(std::move(soilShort)), all.push_back(std::move(unit));

  // ---- structaudit2: what a chapter took from the person though the chapter before it had worked it out, on the unsafe side (StructuralChain.cpp
  // puts the worst place of each kind in the answer)
  for (const std::string& id : structuralChapters()) {
    const json& differs = at(of(id), "differs");
    if (!differs.is_array()) continue;
    for (const auto& o : differs) {
      const double more = numberAt(o, "count").value_or(1) - 1;
      const std::string place = wordsAt(o, "place");
      Shared one{wordsAt(o, "what") + (place.empty() ? "" : "（" + place + (more > 0 ? "、ほか " + shown(more) + " か所" : "") + "）"), wordsAt(o, "unit"), 0, {}};
      one.add(wordsAt(o, "from"), numberAt(o, "before")), one.add(id, numberAt(o, "theirs"));
      all.push_back(std::move(one));
    }
  }

  json out = json::array();
  for (const Shared& s : all) {
    if (s.uses.empty()) continue;
    std::string text;
    json values = json::array();
    std::vector<std::string> told;
    bool same = true;
    for (const Use& u : s.uses) {
      const Use& first = s.uses.front();
      if (u.number && first.number ? std::abs(*u.number - *first.number) > s.slack + 1e-9 : u.value != first.value) same = false;
      const std::string one = structuralChapterTitle(u.chapter) + " " + u.value;
      if (std::find(told.begin(), told.end(), one) != told.end()) continue;
      told.push_back(one);
      values.push_back({{"chapter", u.chapter}, {"title", structuralChapterTitle(u.chapter)}, {"value", u.number ? json(*u.number) : json(u.value)}});
      text += (text.empty() ? "" : "・") + one;
    }
    const std::string state = values.size() < 2 ? "one" : same ? "same" : "different";
    out.push_back({{"what", s.what}, {"unit", s.unit}, {"state", state}, {"state_name", state == "same" ? "同じ" : state == "different" ? "違う" : "1 つの章だけ"}, {"values", values}, {"text", text}});
  }
  return out.dump();
}

}  // namespace sbr::doc
