// Lane ground3 (docs/lanes/structurecalc.md): the one place that reads the lanes ground2 (地盤の許容応力度), seismic1 (地震力) and wind1 (風圧力) for
// the foundation's pressure. They are merged on their own: each is read only where its header is in the build, so this lane builds and
// answers (未評価, naming what is missing, or the person's values) without them and takes them up when they come.
#include "sbr/doc/FoundationPressure.h"

#include <algorithm>
#include <map>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"

#if __has_include("sbr/doc/GroundStress.h")
#include "sbr/doc/GroundStress.h"
#define SBR_HAS_GROUND2 1
#endif
#if __has_include("sbr/doc/SeismicLoad.h")
#include "sbr/doc/SeismicLoad.h"
#define SBR_HAS_SEISMIC1 1
#endif
#if __has_include("sbr/doc/WindLoad.h")
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/WindLoad.h"
#define SBR_HAS_WIND1 1
#endif

namespace sbr::doc {
namespace {
using nlohmann::json;
[[maybe_unused]] std::optional<double> numberIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? std::optional<double>(j.at(key).get<double>()) : std::nullopt;
}
[[maybe_unused]] std::string wordsIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
[[maybe_unused]] PressureStorey& storeyOf(PressureAnswers& a, const std::string& name) {
  for (auto& s : a.storeys)
    if (s.name == name) return s;
  a.storeys.push_back({});
  a.storeys.back().name = name;
  return a.storeys.back();
}
}  // namespace

PressureAnswers pressureAnswers([[maybe_unused]] const Document& document) {
  PressureAnswers a;
#ifdef SBR_HAS_GROUND2
  {
    const json ground = json::parse(groundStressReport(document)).at("ground");
    a.groundKnown = true;
    a.qaLong = numberIn(ground, "long_kn_m2"), a.qaShort = numberIn(ground, "short_kn_m2");
    a.groundText = a.qaLong || a.qaShort ? wordsIn(ground, "used_name") : wordsIn(ground, "why");
    if (wordsIn(ground, "settlement") == "undecided") a.notes.push_back("自沈層と沈下の検討が済んでいません（地盤の許容応力度の表の行）");
    const json in = json::parse(document.settings().groundStress, nullptr, false);
    if (in.is_object() && in.contains("loads"))
      if (const auto unit = numberIn(in.at("loads"), "concrete_unit_kn_m3")) a.concreteUnit = unit, a.concreteFrom = wordsIn(in.at("loads"), "source");
  }
#endif
#ifdef SBR_HAS_SEISMIC1
  {
    const json report = json::parse(seismicForceReport(document));
    for (const json& s : report.value("storeys", json::array())) {
      if (const auto q = numberIn(s, "qi_kn")) {
        auto& to = storeyOf(a, wordsIn(s, "name"));
        to.earthquakeKn = q, to.earthquakeFrom = "建物の重さと地震力（令第88条）の計算";
      }
    }
    // The parts no row of 令第84条 covers, with the person's value there; the storeys' 「その他の荷重」 too.
    for (const json& o : report.value("others", json::array())) {
      const auto value = numberIn(o, "value"), amount = numberIn(o, "amount");
      const std::string label = wordsIn(o, "label"), key = wordsIn(o, "key");
      if (!value) {
        a.othersMissing.push_back(label + "の重さ（建物の重さと地震力の入力）");
        continue;
      }
      const double kn = wordsIn(o, "unit") == "kN" ? *value : *value * amount.value_or(0) / 1000;
      if (kn <= 0) continue;
      PressureOther other{label, kn, kn};
      // 令第85条第1項の表（八）→（一）: a balcony's live load by the row is （ろ） for a 基礎, （は） only for the earthquake.
      if (key == "balcony_live" && wordsIn(o, "from") == "default" && amount) other.longKn = kFoundationLiveNm2 * *amount / 1000;
      else if (key == "balcony_live" || key == "attic_live")
        a.notes.push_back(label + "は、地震力の計算に入れた値のまま長期にも使っています。長期の値が大きい時は「ほかの重さ」に差を足します");
      a.others.push_back(other);
      if (key == "insulation_wall") a.wallInsulationNm2 = value;  // lane structload1: the 1st storey's lower half is no part of the 地震力
    }
    for (const json& s : report.value("storeys", json::array()))
      for (const json& p : s.value("parts", json::array()))
        if (wordsIn(p, "part") == "その他")
          if (const auto kn = numberIn(p, "kn"); kn && *kn > 0) a.others.push_back({wordsIn(s, "name") + " のその他の荷重", *kn, *kn});
    for (const json& s : report.value("storey_inputs", json::array()))
      if (s.value("roof_given", false)) a.roofGiven.push_back(wordsIn(s, "name"));
    if (const json factors = report.value("factors", json::object()); factors.contains("heavy_snow") && factors.at("heavy_snow").contains("value"))
      if (const json& heavy = factors.at("heavy_snow").at("value"); heavy.is_boolean()) a.heavySnow = heavy.get<bool>();
  }
#endif
#ifdef SBR_HAS_WIND1
  {
    const json report = json::parse(windLoadReport(document));
    std::map<std::string, double> floors;  // that lane calls its storeys 1階, 2階: they are found by their floor levels
    for (const json& s : report.value("storeys", json::array()))
      if (const auto fl = numberIn(s, "fl")) floors[wordsIn(s, "floor")] = *fl;
    // "rows" are of the way of the wind that is the greater at the lowest storey; an upper storey, with its longer arm, may have the
    // greater from the other way: the greatest of both ways in each storey.
    json both = report.value("rows", json::array());
    for (const json& side : report.value("sides", json::array()))
      for (const json& r : side.value("storeys", json::array())) both.push_back(r);
    for (const json& r : both) {
      const auto q = numberIn(r, "shear_kn");
      if (!q) continue;
      auto& to = storeyOf(a, wordsIn(r, "name"));
      if (const auto fl = floors.find(wordsIn(r, "floor")); fl != floors.end()) to.elevation = fl->second;
      auto& force = wordsIn(r, "direction") == "X" ? to.windXKn : to.windYKn;
      force = std::max(force.value_or(0), *q);
      to.windFrom = "風圧力（令第87条）の計算";
    }
    std::array<PressureAnswers::Low, 2> low;  // lane structfig1
    bool seen[2] = {false, false};
    for (const json& side : report.value("sides", json::array())) {
      const std::string way = wordsIn(side, "wind");
      const json base = side.value("to_foundation", json::object());
      const auto kn = numberIn(base, "force_kn"), turn = numberIn(base, "moment_knm");
      if (way.size() != 2 || !kn || !turn) continue;
      const std::size_t axis = way[1] == 'Y';
      auto& to = low[axis];
      if (!seen[axis] || *turn > to.kn * to.zM) to = {*kn, *kn > 1e-9 ? *turn / *kn : 0};
      seen[axis] = true;
    }
    if (seen[0] && seen[1]) a.low = low;
  }
  {
    const RoofWind wind = roofWind(document);
    const ColumnAxials axials = columnAxials(document);
    a.liftWhy = axials.liftWhy.empty() ? wind.why : axials.liftWhy;
    if (wind.known && axials.liftKnown) {
      std::array<PressureAnswers::Lift, 4> lift;
      for (std::size_t w = 0; w < lift.size(); ++w)
        if (const double cf = axials.applied.liftM2[w]; cf > 1e-9) lift[w] = {cf * wind.qNm2 / 1000, axials.liftX[w] / cf * 1000, axials.liftY[w] / cf * 1000};
      a.lift = lift;
    }
  }
#endif
  return a;
}

}  // namespace sbr::doc
