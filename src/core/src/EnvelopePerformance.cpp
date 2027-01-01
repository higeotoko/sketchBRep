// docs/lanes/energy2b.md (A3-2 段2): the envelope's reference calculation (UA・ηAH・ηAC). See EnvelopePerformance.h.
#include "sbr/doc/EnvelopePerformance.h"

#include "ThicknessText.h"  // lane tablefix

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

namespace sbr::doc {
namespace {

using nlohmann::json;

std::string fixed(double v, int decimals) {
  char t[48];
  std::snprintf(t, sizeof t, "%.*f", decimals, v);
  return t;
}

// 3-2 §8.1・8.2: UA to 1/100 rounded up, ηAH to 1/10 rounded down, ηAC to 1/10 rounded up (the small epsilon keeps a value
// that is exact in decimals, such as 0.87, from going up by the binary error).
double ceilTo(double v, double per) { return std::ceil(v * per - 1e-9) / per; }  // per: 100 for 1/100
double floorTo(double v, double per) { return std::floor(v * per + 1e-9) / per; }

const char* kNotSheet = "参考値（計算書ではない）";

// 第三節 表3-1・4・5・6 (面積比率法, 軸組構法): {熱橋部分（軸組部分）, 断熱部分（一般部分）}.
bool areaRatios(const std::string& method, double& bridge, double& insulated) {
  static const std::map<std::string, std::pair<double, double>> table = {
      {"pillar", {0.17, 0.83}},            // 表4 外壁 柱・間柱間に断熱
      {"beam", {0.13, 0.87}},              // 表5 天井 桁・梁間に断熱
      {"rafter", {0.14, 0.86}},            // 表6 屋根 たるき間に断熱
      {"floor_beam_joist", {0.20, 0.80}},  // 表3-1 床梁工法 根太間に断熱
      {"sleeper_joist", {0.20, 0.80}},     // 表3-1 束立大引工法 根太間に断熱
      {"sleeper_between", {0.15, 0.85}},   // 表3-1 束立大引工法 大引間に断熱
      {"rigid", {0.15, 0.85}},             // 表3-1 剛床工法
      {"flush_joist", {0.30, 0.70}}};      // 表3-1 床梁土台同面工法 根太間に断熱
  const auto it = table.find(method);
  if (it == table.end()) return false;
  bridge = it->second.first;
  insulated = it->second.second;
  return true;
}

constexpr double kWoodConductivity = 0.12;  // 第三節 付録A 表1 天然木材 (W/(mK))
constexpr double kConcreteConductivity = 1.6;  // 第三節 付録A 表1 コンクリート (W/(mK)); docs/lanes/energy3.md
constexpr double kShojiResistance = 0.18;   // 第三節 表8 和障子 (m²K/W)

// 第三節 付録A 表3.1: 室内側 + 室外側 (m²K/W).
double surfaceResistances(const EnvelopePart& p, std::string& words) {
  const bool direct = p.adjacent == "outside" && !p.ventilated;
  if (p.part == "foundation_wall") {  // docs/lanes/energy3.md: a wall (表3.1 外壁), the outside air directly
    words = "Rsi 0.11＋Rse 0.04";
    return 0.15;
  }
  if (p.part == "wall") {
    words = direct ? "Rsi 0.11＋Rse 0.04" : "Rsi 0.11＋Rse 0.11（通気層等）";
    return direct ? 0.15 : 0.22;
  }
  if (p.part == "roof") {
    words = direct ? "Rsi 0.09＋Rse 0.04" : "Rsi 0.09＋Rse 0.09（通気層等）";
    return direct ? 0.13 : 0.18;
  }
  if (p.part == "ceiling") {
    words = "Rsi 0.09＋Rse 0.09（小屋裏等）";
    return 0.18;
  }
  // a floor: over the air directly (a cantilever) 0.04, else 床裏等 0.15
  const bool overAir = p.adjacent == "outside";
  words = overAir ? "Rsi 0.15＋Rse 0.04" : "Rsi 0.15＋Rse 0.15（床裏等）";
  return overAir ? 0.19 : 0.30;
}

std::string partName(const EnvelopePart& p) { return envelopeRowName(p); }

// Lane lawsafe1 E12: the R given; thickness ÷ λ where that is over 5 % less (one of them was left as it was): the smaller.
double givenResistance(const EnvelopePart& p) {
  const double made = p.conductivity > 0 && p.thickness > 0 ? p.thickness / 1000.0 / p.conductivity : p.resistance;
  return made < 0.95 * p.resistance ? made : p.resistance;
}

// docs/lanes/energy3.md: a 基礎壁's U as a 鉄筋コンクリート造等's part (第三節 §6.2 → §5.1.2: U = U of its one part,
// §5.1.4 式(4)(5)): 1 ÷ (Rsi 0.11 + Rse 0.04 + the concrete's d ÷ 1.6 + the stem's insulation's R). A stem without
// insulation is worked out as bare concrete (the larger U) and says so.
void foundationWallU(EnvelopeHeatRow& r) {
  const EnvelopePart& p = r.part;
  for (const std::string& m : p.missing) r.heatMissing.push_back(m);
  if (!r.heatMissing.empty()) return;
  double rIns = 0.0;
  std::string rWords;
  if (!p.material.empty()) {
    if (p.resistance > 0) {
      rIns = givenResistance(p);
      rWords = "断熱 R " + fixed(rIns, 2);
    } else if (p.conductivity > 0 && p.thickness > 0) {
      rIns = p.thickness / 1000.0 / p.conductivity;
      rWords = "断熱 R " + fixed(rIns, 2) + "（" + thicknessText(p.thickness) + "÷" + fixed(p.conductivity, 3) + "）";
    } else {
      r.heatMissing.push_back("立上りの断熱材の熱伝導率 λ か熱抵抗 R が無い");
      return;
    }
  }
  std::string rsWords;
  const double rs = surfaceResistances(p, rsWords);
  const double rConcrete = p.concreteMm / 1000.0 / kConcreteConductivity;
  r.u = 1.0 / (rs + rConcrete + rIns);
  r.uBasis = "基礎壁（鉄筋コンクリート）1÷(" + rsWords + "＋コンクリート " + fixed(p.concreteMm, 0) + "÷1.6" +
             (rWords.empty() ? std::string("") : "＋" + rWords) + ")" +
             (p.material.empty() ? "。立上りに断熱が無いとして（あれば立上りに断熱を入れる）" : "");
  r.uShort = "RC " + fixed(p.concreteMm, 0) + (p.material.empty() ? "・断熱なし" : "・R " + fixed(rIns, 2));
}

// U of a wall / floor / ceiling / roof: 面積比率法 (第三節 §5.1.1 2), §5.1.4).
void generalU(EnvelopeHeatRow& r) {
  const EnvelopePart& p = r.part;
  if (p.part == "foundation_wall") {  // docs/lanes/energy3.md
    foundationWallU(r);
    return;
  }
  if (p.fromRoom) {
    r.heatMissing.push_back(p.part == "ceiling"       ? "天井が無い（天井を作って断熱を入れる。同じ屋根の下のほかの天井には断熱がある）"  // lane lawsafe1 E1
                            : p.adjacent == "outside" ? "床ツールの床が無い（下が外気の床を床ツールで作って断熱を入れる）"
                                                      : "床ツールの床が無い（1 階の床を作って断熱を入れる）");
    return;
  }
  if (p.material.empty()) {
    r.heatMissing.push_back(p.part == "roof" ? "断熱の仕様が無い（屋根か、下の天井に。プロパティの「断熱」）"
                                             : "断熱の仕様が無い（プロパティの「断熱」）");
    return;
  }
  double rIns = 0.0;
  std::string rWords;
  if (p.resistance > 0) {
    rIns = givenResistance(p);
    rWords = "R " + fixed(rIns, 2);
  } else if (p.conductivity > 0 && p.thickness > 0) {
    rIns = p.thickness / 1000.0 / p.conductivity;
    rWords = "R " + fixed(rIns, 2) + "（" + thicknessText(p.thickness) + "÷" + fixed(p.conductivity, 3) + "）";
  } else {
    r.heatMissing.push_back("断熱材の熱伝導率 λ か熱抵抗 R が無い");
    return;
  }
  if (p.method.empty()) {
    r.heatMissing.push_back("工法・断熱の位置が無い（表の「この行を入れる…」で選ぶ）");
    return;
  }
  std::string rsWords;
  const double rs = surfaceResistances(p, rsWords);
  double bridge = 0, insulated = 0;
  if (areaRatios(p.method, bridge, insulated)) {
    if (p.placement == "outside" || p.placement == "inside") {
      r.heatMissing.push_back("工法は充填断熱の行なのに、断熱が" + std::string(p.placement == "outside" ? "外張り" : "内張り") +
                              "（どちらかを直す）");
      return;
    }
    if (p.thickness <= 0) {
      r.heatMissing.push_back("断熱材の厚さが無い（軸組部分の木材の厚さに使う）");
      return;
    }
    const double rWood = p.thickness / 1000.0 / kWoodConductivity;
    const double uBridge = 1.0 / (rs + rWood), uIns = 1.0 / (rs + rIns);
    r.u = bridge * uBridge + insulated * uIns;
    r.uBasis = "面積比率法 " + fixed(bridge, 2) + "×" + fixed(uBridge, 3) + "（軸組：木材 " + thicknessText(p.thickness) + "÷0.12）＋" +
               fixed(insulated, 2) + "×" + fixed(uIns, 3) + "（断熱：" + rWords + "）、" + rsWords;
    r.uShort = "面積比率法 " + fixed(bridge, 2) + "／" + fixed(insulated, 2) + "・R " + fixed(rIns, 2) + "・Rs " + fixed(rs, 2);
    return;
  }
  if (p.method == "outside") {
    r.u = 1.0 / (rs + 0.9 * rIns);
    r.uBasis = "外張断熱 1÷(" + rsWords + "＋0.9×" + rWords + ")（下地材が貫くとして 0.9）";
    r.uShort = "外張断熱 R " + fixed(rIns, 2) + "×0.9・Rs " + fixed(rs, 2);
    return;
  }
  r.heatMissing.push_back("工法が「その他」：面積比率法の表に無い（詳細計算で U を出す）");
}

void openingU(EnvelopeHeatRow& r) {
  const EnvelopePart& p = r.part;
  if (p.uValue < 0) {
    r.heatMissing.push_back("熱貫流率 U が無い（建具の性能）");
    return;
  }
  r.u = p.uValue;
  r.uBasis = "建具の U " + fixed(p.uValue, 2);
  r.uShort = "建具の U";
  if (p.shading == "shoji") {  // 第三節 §5.2.2 式(6)(7)
    const double withShoji = 1.0 / (1.0 / p.uValue + kShojiResistance);
    r.u = 0.5 * p.uValue + 0.5 * withShoji;
    r.uBasis += "、和障子 0.5×" + fixed(p.uValue, 2) + "＋0.5×" + fixed(withShoji, 3) + "（ΔR 0.18）";
    r.uShort = "建具の U＋和障子";
  }
}

}  // namespace

double envelopeTemperatureFactor(const std::string& adjacent, int region) {
  // 第二節 付録B 表1
  if (adjacent == "outside" || adjacent == "open") return 1.0;
  if (adjacent == "close") return 0.7;
  if (adjacent == "separator_zero") return 0.0;
  if (adjacent == "separator") {
    if (region >= 1 && region <= 3) return 0.05;
    if (region >= 4 && region <= 8) return 0.15;
  }
  return -1.0;
}

double envelopeOrientationFactor(bool heating, const std::string& d, int region) {
  // 第二節 付録C 表1 (暖房期, 1-7 地域; 8 地域は無い) and 表2 (冷房期, 1-8 地域).
  static const std::map<std::string, std::vector<double>> heat = {
      {"N", {0.260, 0.263, 0.284, 0.256, 0.238, 0.261, 0.227}},  {"NE", {0.333, 0.341, 0.348, 0.330, 0.310, 0.325, 0.281}},
      {"E", {0.564, 0.554, 0.540, 0.531, 0.568, 0.579, 0.543}},  {"SE", {0.823, 0.766, 0.751, 0.724, 0.846, 0.833, 0.843}},
      {"S", {0.935, 0.856, 0.851, 0.815, 0.983, 0.936, 1.023}},  {"SW", {0.790, 0.753, 0.750, 0.723, 0.815, 0.763, 0.848}},
      {"W", {0.535, 0.544, 0.542, 0.527, 0.538, 0.523, 0.548}},  {"NW", {0.325, 0.341, 0.351, 0.326, 0.297, 0.317, 0.284}}};
  static const std::map<std::string, std::vector<double>> cool = {
      {"N", {0.329, 0.341, 0.335, 0.322, 0.373, 0.341, 0.307, 0.325}},
      {"NE", {0.430, 0.412, 0.390, 0.426, 0.437, 0.431, 0.415, 0.414}},
      {"E", {0.545, 0.503, 0.468, 0.518, 0.500, 0.512, 0.509, 0.515}},
      {"SE", {0.560, 0.527, 0.487, 0.508, 0.500, 0.498, 0.490, 0.528}},
      {"S", {0.502, 0.507, 0.476, 0.437, 0.472, 0.434, 0.412, 0.480}},
      {"SW", {0.526, 0.548, 0.550, 0.481, 0.520, 0.491, 0.479, 0.517}},
      {"W", {0.508, 0.529, 0.553, 0.481, 0.518, 0.504, 0.495, 0.505}},
      {"NW", {0.411, 0.428, 0.447, 0.401, 0.442, 0.427, 0.406, 0.411}}};
  if (region < 1 || region > 8 || (heating && region == 8)) return -1.0;
  if (d == "top") return 1.0;
  if (d == "bottom") return 0.0;
  const auto& t = heating ? heat : cool;
  const auto it = t.find(d);
  return it == t.end() ? -1.0 : it->second[static_cast<std::size_t>(region - 1)];
}

double groundPerimeterPsi(double h) {
  // 第三節 §6.2.1 表13 (土間床上端が地盤面と同じか高い) and 表14 (低い): by the height difference (m).
  if (h >= 0) return h / 1000.0 < 1.0 ? 0.99 : 1.58;
  const double d = -h / 1000.0;
  if (d <= 0.05) return 0.98;
  if (d <= 0.50) return 1.47;
  if (d <= 1.00) return 1.70;
  if (d <= 2.00) return 1.95;
  if (d <= 5.00) return 2.43;
  return 3.24;
}

std::optional<double> uaStandard(int region) {
  // 基準省令 第1条第1項第2号イ(1) の表
  static const double v[8] = {0.46, 0.46, 0.56, 0.75, 0.87, 0.87, 0.87, -1};
  if (region < 1 || region > 8 || v[region - 1] < 0) return std::nullopt;
  return v[region - 1];
}

std::optional<double> etaACStandard(int region) {
  static const double v[8] = {-1, -1, -1, -1, 3.0, 2.8, 2.7, 6.7};
  if (region < 1 || region > 8 || v[region - 1] < 0) return std::nullopt;
  return v[region - 1];
}

double overhangFactor(bool heating, const std::string& d, int region, double y1, double y2, double z) {
  // 第四節 付録B.4 式(2)(3); without an overhang (z ≤ 0) fH 0.72, fC 0.93.
  if (z <= 0) return heating ? 0.72 : 0.93;
  const bool southish = d == "SE" || d == "S" || d == "SW";
  if (heating) {
    if (southish) return std::min(0.01 * (5.0 + 20.0 * (3.0 * y1 + y2) / z), 0.72);  // (2a)
    return std::min(0.01 * (10.0 + 15.0 * (2.0 * y1 + y2) / z), 0.72);             // (2b)
  }
  if (region >= 1 && region <= 7 && d == "S") return std::min(0.01 * (24.0 + 9.0 * (3.0 * y1 + y2) / z), 0.93);  // (3a)
  if (region == 8 && southish) return std::min(0.01 * (16.0 + 19.0 * (2.0 * y1 + y2) / z), 0.93);               // (3c)
  return std::min(0.01 * (16.0 + 24.0 * (2.0 * y1 + y2) / z), 0.93);                                            // (3b)
}

std::string envelopeStatusLabel(const std::string& s) {
  if (s == "meets") return "基準値以下（参考の照合）";
  if (s == "exceeds") return "基準値を超える（参考の照合）";
  if (s == "no_standard") return "この地域は基準値なし";
  if (s == "not_compared") return "照合できない（地域の区分が無い）";
  return "未評価";
}

EnvelopePerformance envelopePerformanceOf(const EnvelopeInputs& in, int region) {
  EnvelopePerformance out;
  out.region = region;
  bool anyOutside = false, anyShoji = false, anyNoVent = false, anyEarth = false, anyUnknownShade = false, anyPartial = false;
  for (std::size_t i = 0; i < in.parts.size(); ++i) {
    EnvelopeHeatRow r;
    r.part = in.parts[i];
    r.inputRow = i;
    const EnvelopePart& p = r.part;
    out.aEnv += p.areaM2;
    // --- heat ---
    if (p.part == "earth_floor") {
      anyEarth = true;
      // the perimeter faces the outside air (付録B 表1 外気); docs/lanes/energy3.md: its inner sides the space under the
      // floor (外気に通じる床裏 0.7)
      r.h = p.adjacent == "outside" || p.adjacent.empty() ? 1.0 : envelopeTemperatureFactor(p.adjacent, region);
      if (!p.heightOverGround) r.heatMissing.push_back("地盤面が無い（敷地の地盤、または GL の階）");
      if (!p.earthTopGiven)  // docs/lanes/energy3.md: the 床裏 side's row says it in short (the same input)
        r.heatMissing.push_back(p.adjacent == "outside" || p.adjacent.empty()
                                    ? "土間の高さが無い（室のプロパティの「床の高さ（FL から）」。べた基礎なら耐圧盤の上端を形から取る）"
                                    : "土間の高さが無い（外気側の行と同じ入力）");
      if (p.perimeterM <= 0) r.heatMissing.push_back("外周が無い（外壁に接する辺が見つからない）");
      if (r.heatMissing.empty()) {
        r.psi = groundPerimeterPsi(*p.heightOverGround);
        r.q = p.perimeterM * r.psi * r.h;
        r.uBasis = "土間床等の外周部 Ψ " + fixed(r.psi, 2) + "（地盤面より " + fixed(std::abs(*p.heightOverGround), 0) + " mm " +
                   (*p.heightOverGround >= 0 ? "高い" : "低い") + "、第三節 表" + (*p.heightOverGround >= 0 ? "13" : "14") +
                   "）× 外周 " + fixed(p.perimeterM, 2) + " m" +
                   (p.earthTopBasis.empty() ? std::string() : "。土間床上端は" + p.earthTopBasis);
        r.uShort = std::string("土間 表") + (*p.heightOverGround >= 0 ? "13" : "14");
        r.heatEvaluated = true;
      }
    } else {
      r.h = envelopeTemperatureFactor(p.adjacent, region);
      if (r.h < 0) r.heatMissing.push_back("地域の区分が無い（隣接空間が住戸等の温度差係数は地域で変わる）");
      if (p.part == "door" || p.part == "window") openingU(r);
      else generalU(r);
      if (p.shading == "shoji" && r.u >= 0) anyShoji = true;
      if ((p.part == "wall" || p.part == "roof") && p.adjacent == "outside" && !p.ventilated && r.u >= 0) anyNoVent = true;
      if (r.heatMissing.empty() && r.u >= 0 && r.h >= 0) {
        r.q = p.areaM2 * r.u * r.h;
        r.heatEvaluated = true;
      }
    }
    // --- sun ---
    if (p.part == "earth_floor") {
      r.etaH = r.etaC = 0.0;  // 第四節 §8
      r.nuH = r.nuC = 0.0;
      r.etaBasis = "土間床等の外周部は 0";
      r.solarEvaluated = true;
    } else if (p.part == "ceiling" && p.adjacent == "open") {
      // Lane handcheck2 (docs/lanes/handcheck2.md 1): the ceiling under the roof (天井断熱) as an upper face, 1.0 in both
      // seasons: 評価・表示協会 計算書 as filled in MLIT's 002047127.pdf p.18 (天井 41.405 ㎡ U 0.356 H 1.0: 0.50 / 0.50), MLIT's
      // worked example 001004717.pdf (0.225×82.8×0.034×1.0), 建研 マニュアル 2013 表3.3.9.
      r.etaH = r.etaC = 0.034 * std::max(0.0, r.u);
      r.nuC = r.nuH = 1.0;
      r.etaBasis = "小屋裏の下の天井：η 0.034×U、方位係数 1.0（上面。冷房期・暖房期とも）";
      r.etaShort = "η 0.034U";
      if (r.u >= 0) r.solarEvaluated = true;
      else r.solarMissing.push_back("熱貫流率 U");
    } else if (p.adjacent != "outside") {
      r.nuH = r.nuC = 0.0;  // 第二節 付録C: 隣接空間が外気以外は 0
      r.etaBasis = "隣接空間が外気でないので方位係数 0";
      r.solarEvaluated = true;
    } else {
      anyOutside = true;
      if (region < 1 || region > 8) r.solarMissing.push_back("地域の区分が無い");
      if (p.direction.empty()) r.solarMissing.push_back("方位が無い（敷地の北、または外側が決まらない）");
      if (p.part == "window") {
        double etaD = -1.0;
        std::string dWords;
        if (p.solarGain >= 0) {
          etaD = p.solarGain;
          dWords = "ηd " + fixed(etaD, 2) + "（建具の η）";
        } else if (p.glassSolarGain >= 0 && !p.frame.empty()) {
          const double k = p.frame == "wood_resin" ? 0.72 : 0.8;  // 第四節 付録C 式(1)
          etaD = p.glassSolarGain * k;
          dWords = "ηd " + fixed(p.glassSolarGain, 2) + "×" + fixed(k, 2) + "（ガラスの η×枠）";
        } else {
          r.solarMissing.push_back(p.glassSolarGain >= 0 ? "枠の種類が無い（ガラスの η から ηd を出すため）"
                                                         : "日射熱取得率 η が無い（建具の η、またはガラスの η と枠の種類）");
        }
        if (r.solarMissing.empty()) {
          double fH, fC;
          std::string fWords;
          if (p.z > 0 && (p.shade == "meets" || p.shade == "short")) {
            fH = overhangFactor(true, p.direction, region, p.y1, p.y2, p.z);
            fC = overhangFactor(false, p.direction, region, p.y1, p.y2, p.z);
            fWords = "上方の日よけ y1 " + fixed(p.y1, 0) + "・y2 " + fixed(p.y2, 0) + "・z " + fixed(p.z, 0) + "（付録B.4）";
          } else if (p.shade == "none" || p.shade == "partial") {
            fH = 0.72;
            fC = 0.93;
            fWords = p.shade == "partial" ? "日よけが窓の幅の一部だけ：日よけ無しとして（付録B.4）" : "上方の日よけ無し（付録B.4）";
            anyPartial |= p.shade == "partial";
          } else {
            fH = 0.51;
            fC = 0.93;
            fWords = "日よけが形から分からないので一律の値（付録B.3）";
            anyUnknownShade = true;
          }
          r.etaH = fH * etaD;
          r.etaC = fC * etaD;
          r.etaBasis = dWords + "、fH " + fixed(fH, 3) + "・fC " + fixed(fC, 3) + "：" + fWords;
          r.etaShort = "ηd " + fixed(etaD, 3) + "・fC " + fixed(fC, 2) + (p.z > 0 && (p.shade == "meets" || p.shade == "short") ? "（B.4）" : fC == 0.93 && fH == 0.51 ? "（B.3）" : "（日よけ無し）");
        }
      } else if (r.u < 0) {
        r.solarMissing.push_back("U が出ていない（η は U から）");
      } else {
        r.etaH = r.etaC = 0.034 * r.u;  // 第四節 式(1)(2) / (9) with fα 1, fsh 1.0 (付録A・E)
        r.etaBasis = "η 0.034×U（fα 1・fsh 1.0）";
        r.etaShort = "η 0.034U";
      }
      if (r.solarMissing.empty()) {
        r.nuC = envelopeOrientationFactor(false, p.direction, region);
        r.nuH = envelopeOrientationFactor(true, p.direction, region);
        r.solarEvaluated = r.nuC >= 0;
      }
    }
    if (r.solarEvaluated) {
      r.mC = p.areaM2 * r.etaC * r.nuC;
      r.mH = r.nuH >= 0 ? p.areaM2 * r.etaH * r.nuH : 0.0;
    }
    out.rows.push_back(std::move(r));
  }
  // --- the sums ---
  for (const EnvelopeHeatRow& r : out.rows) {
    if (r.heatEvaluated) out.sumQ += r.q;
    if (r.solarEvaluated) out.sumMC += r.mC, out.sumMH += r.mH;
  }
  for (EnvelopeHeatRow& r : out.rows)
    if (r.heatEvaluated && out.sumQ > 0) r.share = r.q / out.sumQ * 100.0;
  std::stable_sort(out.rows.begin(), out.rows.end(), [](const EnvelopeHeatRow& a, const EnvelopeHeatRow& b) {
    if (a.heatEvaluated != b.heatEvaluated) return a.heatEvaluated;
    return a.heatEvaluated && a.q > b.q;
  });
  out.aEnv = std::round(out.aEnv * 100.0) / 100.0;

  // missing, per value (the part's name first; the region and north once)
  const auto add = [](std::vector<std::string>& to, const std::string& text) {
    if (std::find(to.begin(), to.end(), text) == to.end()) to.push_back(text);
  };
  for (const EnvelopeHeatRow& r : out.rows) {
    for (const std::string& m : r.heatMissing)
      add(out.ua.missing, m.rfind("地域の区分", 0) == 0 ? m : partName(r.part) + "：" + m);
    for (const std::string& m : r.solarMissing) {
      const bool global = m.rfind("地域の区分", 0) == 0 || (m.rfind("方位が無い", 0) == 0 && !in.northGiven);
      const std::string text = global ? (m.rfind("方位", 0) == 0 ? std::string("方位が無い（敷地の北、AI の set_site_north）") : m)
                                      : partName(r.part) + "：" + m;
      add(out.etaAC.missing, text);
    }
  }
  if (in.parts.empty()) out.ua.missing.push_back("外皮の部位がまだ無い（外壁・床・天井・屋根）");
  if (in.parts.empty()) out.etaAC.missing.push_back("外皮の部位がまだ無い（外壁・床・天井・屋根）");
  out.leftOut = in.leftOut;  // lane lawsafe1 E3, E4
  for (const std::string& s : in.leftOut) add(out.ua.missing, s), add(out.etaAC.missing, s);
  out.etaAH.missing = out.etaAC.missing;
  if (region == 8) out.etaAH.missing.push_back("8 地域は暖房期の方位係数が無い（ηAH は出さない）");

  const auto judge = [&](EnvelopeValue& v, bool done, double raw, double rounded, std::optional<double> standard) {
    v.standard = standard;
    if (!done) {
      v.status = "not_evaluated";
      return;
    }
    v.raw = raw;
    v.value = rounded;
    if (region < 1 || region > 8) {
      v.status = "not_compared";
      return;
    }
    if (!standard) {
      v.status = "no_standard";
      return;
    }
    v.status = rounded <= *standard + 1e-9 ? "meets" : "exceeds";
  };
  const bool heatDone = !in.parts.empty() && out.ua.missing.empty() && out.aEnv > 0;
  const bool sunDone = !in.parts.empty() && out.etaAC.missing.empty() && out.aEnv > 0;
  const double uaRaw = heatDone ? out.sumQ / out.aEnv : 0.0;
  const double acRaw = sunDone ? out.sumMC / out.aEnv * 100.0 : 0.0;
  const double ahRaw = sunDone ? out.sumMH / out.aEnv * 100.0 : 0.0;
  judge(out.ua, heatDone, uaRaw, ceilTo(uaRaw, 100.0), uaStandard(region));
  judge(out.etaAC, sunDone, acRaw, ceilTo(acRaw, 10.0), etaACStandard(region));
  judge(out.etaAH, sunDone && region != 8, ahRaw, floorTo(ahRaw, 10.0), std::nullopt);
  if (out.etaAH.status == "no_standard" || out.etaAH.status == "not_compared") out.etaAH.status = "no_standard";

  out.cautions.push_back(std::string(kNotSheet) + "。正式な計算書は国の Web プログラム（住宅・住戸の外皮性能の計算プログラム）の結果"
                         "で、照合も参考です。Web プログラム・API へは何も送っていません。");
  out.cautions.push_back("面積は外皮の入力表のまま（壁の高さは付録A 表1 の基準：1 階の下端は床レベルか基礎天端、天井断熱は"
                         "天井の高さまで、屋根断熱は形のまま）。A_env は土間床等の面積を含む（第二節 式(8)）。");
  out.cautions.push_back("一般部位の U は面積比率法（第三節 表3〜6）で、断熱材の層だけを数えた（ほかの層は無いとみなす＝U は大きめに"
                         "出る）。軸組部分は断熱材と同じ厚さの天然木材（λ 0.12、第三節 付録A 表1）とした（ふつう柱・梁の方が厚い"
                         "ので、これも U は大きめ）。木造の熱橋の Ψ は 0（第三節 §6.1.1）。");
  if (anyNoVent)
    out.cautions.push_back("層に通気層の無い外壁・屋根は、外気に直接接するとして室外側 Rse 0.04（通気層があれば 0.11／0.09。"
                           "第三節 付録A 表3.1）。");
  if (anyShoji) out.cautions.push_back("和障子は U に ΔR 0.18 を入れた（第三節 §5.2.2 式(6)(7)）。η は入れた値のまま。");
  if (anyEarth)
    out.cautions.push_back("土間床等の外周部の Ψ は基礎の形によらない値（第三節 §6.2.1 表13・14）、温度差係数は外気の 1.0。"
                           "基礎壁（土間床上端と地盤面の高い方より上の基礎の立上り）は鉄筋コンクリートの一般部位として別の行"
                           "（第三節 §6.2・§5.1.2、コンクリート λ 1.6、Rsi 0.11・Rse 0.04）。立上りに断熱が入っていなければ"
                           "断熱なしとした（U は大きめ）。外皮の壁に沿う外周だけで、床下に面する内側の立上りは入れていない。"
                           "付録D の一体評価は使っていない。");
  if (anyEarth && !in.foundation.any)  // docs/lanes/energy3.md
    out.cautions.push_back("基礎（立上り）がまだ無いので、基礎壁の行は無い（基礎を作ると土間床等の外周に沿って出る。それまで UA は"
                           "小さめ）。");
  if (anyOutside)
    out.cautions.push_back(std::string("日射：fα 1、日よけ効果係数 fsh 1.0（第四節 付録A・E）。窓の f は、上方の日よけ（軒・ひさし）が"
                                       "形から取れる時は付録B.4 の簡易式、無い時は 0.72・0.93") +
                           (anyPartial ? "（窓の幅の一部だけの日よけも無いとした）" : "") +
                           (anyUnknownShade ? "、形から分からない時は付録B.3 の 0.51・0.93" : "") + "。");
  out.cautions.push_back("天井の上の小屋裏は、推しのまま「外気に通じる空間」（温度差係数 1.0）。天井の日射は上面として、冷房期・暖房期とも方位係数 1.0（国土交通省の公開資料の計算例と、住宅性能評価・表示協会の計算書の記入例と同じ）。下屋の小屋裏に向く壁は、外気に通じる空間に接する部位として方位係数 0（第二節 付録C）。");
  const auto stale = std::count_if(out.rows.begin(), out.rows.end(), [](const EnvelopeHeatRow& r) { return r.part.performanceStale; });
  if (stale > 0)  // lane lawsafe1 E8
    out.cautions.push_back("要確認：建具の性能 " + std::to_string(stale) + " 件は、入れた後に建具か品番が変わった（今の建具の値を入れ直す）。");
  // The same in short, for the table (its sheet keeps the notes' room on every page).
  out.shortCautions.push_back(std::string(kNotSheet) + "。計算書は国の Web プログラムの結果。どこにも送っていません。");
  if (stale > 0) out.shortCautions.push_back(out.cautions.back());
  out.shortCautions.push_back(std::string("U は断熱材の層だけ、軸組は断熱材と同じ厚さの木材（λ 0.12）で数えた（U は大きめ）") +
                              (anyNoVent ? "。通気層の無い外壁・屋根は Rse 0.04" : "") + "。外張断熱は R×0.9。熱橋 Ψ 0（木造）。");
  if (anyEarth) out.shortCautions.push_back("土間床等の Ψ は表13・14、H 1.0。基礎壁は RC の一般部位（λ 1.6）の行、立上りの断熱が無ければ断熱なし。");
  if (std::any_of(in.parts.begin(), in.parts.end(), [](const EnvelopePart& p) { return p.overLeanTo; }))  // lane codereview20
    out.shortCautions.push_back("低い天井の小屋裏に向く壁（下屋の上・天井の段差）は、壁に断熱の仕様が無ければ外壁と同じ断熱とした。同じに施工する。");
  if (anyOutside || anyShoji)
    out.shortCautions.push_back(std::string("日射：fα 1・fsh 1.0。窓の f は軒・ひさしから付録B.4、無しは 0.72・0.93") +
                                (anyUnknownShade ? "、不明は B.3" : "") + "。" + (anyShoji ? "和障子は U に ΔR 0.18。" : "") +
                                "小屋裏の下の天井は H 1.0、ν 1.0（上面、冷房期・暖房期とも）。");
  out.sources = {
      "建研 技術情報（住宅）第三章 第二節 外皮性能 Ver.13（2026.04）：式(4)〜(8)、付録A 表1 垂直方向の寸法の基準、付録B 表1 温度差係数、付録C 表1・2 方位係数",
      "同 第三節 熱貫流率及び線熱貫流率 Ver.28（2026.11）：§5.1.1 面積比率法 表3〜6、§5.1.4、§5.2.2 表8、§6.1.1、§6.2.1 表13・14、"
      "付録A 表1・表3.1、§5.1.2・§6.2（基礎壁、コンクリート λ 1.6）",
      "同 第四節 日射熱取得率 Ver.21（2026.10）：§5・§6・§8、付録A、付録B.3・B.4、付録C 式(1)、付録E",
      "基準値：建築物エネルギー消費性能基準等を定める省令 第1条第1項第2号イ(1) の表（令和8年4月1日施行の版、e-Gov）"};
  return out;
}

EnvelopePerformance envelopePerformance(const Document& document) {
  const EnvelopeInputs in = envelopeInputs(document);
  int region = 0;
  if (!in.region.empty()) {
    const int r = std::atoi(in.region.c_str());
    if (r >= 1 && r <= 8) region = r;
  }
  EnvelopePerformance p = envelopePerformanceOf(in, region);
  p.route = envelopeRoute(document);
  return p;
}

std::string envelopeRowName(const EnvelopePart& p) {
  std::string where = p.level;
  if (!p.direction.empty()) where += (where.empty() ? "" : "・") + envelopeDirectionLabel(p.direction);
  return envelopePartLabel(p.part) + " " + p.name + (where.empty() ? std::string() : "（" + where + "）");
}

std::string envelopeTopLosses(const EnvelopePerformance& p, int count) {
  std::string top;
  int n = 0;
  for (const EnvelopeHeatRow& r : p.rows) {
    if (!r.heatEvaluated || n >= count) break;
    top += (top.empty() ? "" : "、") + envelopeRowName(r.part) + " " + fixed(r.share, 0) + "%";
    ++n;
  }
  if (top.empty()) return {};
  return "熱の逃げの大きい部位：" + top + (p.ua.value ? std::string() : "（UA が未評価なので、出せた部位の中の割合）");
}

std::string envelopePerformanceSummary(const EnvelopePerformance& p) {
  const auto one = [](const char* name, const EnvelopeValue& v, int decimals, const char* unit) {
    std::string t = std::string(name) + " ";
    if (!v.value) return t + "未評価";
    t += fixed(*v.value, decimals) + unit;
    if (v.standard) t += "（基準 " + fixed(*v.standard, decimals) + "）";
    return t + "：" + envelopeStatusLabel(v.status);
  };
  std::string t = std::string(kNotSheet) + "　" + one("UA", p.ua, 2, " W/m²K") + "　／　" + one("ηAC", p.etaAC, 1, "") + "　／　" +
                  (p.etaAH.value ? "ηAH " + fixed(*p.etaAH.value, 1) : std::string("ηAH 未評価"));
  if (p.region > 0) t += "　（" + std::to_string(p.region) + " 地域）";
  return t;
}

namespace {
// Lane lawsafe1 E11: 基準省令 第1条第1項第2号イ: 「住宅部分の増築又は改築をする場合にあっては、（２）」: the envelope by the 仕様基準 only.
std::string partialWorkNote(const Document& document) {
  const auto outline = projectOutline(document);
  const auto work = outline.find("work_kind");
  if (work == outline.end() || (work->second != "extension" && work->second != "rebuild")) return {};
  return "要確認：増築・改築の外皮は、UA・ηAC でなく仕様基準（告示第266号 1）で確かめる（基準省令 第1条第1項第2号イ）。対象は増築・改築をする部分。";
}
}  // namespace

draw::Table envelopePerformanceTable(const Document& document) {
  const EnvelopePerformance p = envelopePerformance(document);
  draw::Table t;
  t.title = "外皮の参考計算（UA・ηAC）";
  // Few columns and short notes, so the sheet holds many rows (every page keeps the notes' room); the full words are
  // the AI's (envelope_performance: u_basis, eta_basis, ν, cautions).
  t.headers = {"順", "部位", "名前", "階・方位", "面積 m²", "U（土間は Ψ）", "H", "熱の逃げ W/K", "割合 %", "ηH・ηC",
               "求め方・未評価"};
  const auto value = [](const EnvelopeValue& v, int decimals) { return v.value ? fixed(*v.value, decimals) : std::string("未評価"); };
  const auto state = [](const EnvelopeValue& v, int decimals) {
    std::string s = envelopeStatusLabel(v.status);
    if (v.standard) s = "基準 " + fixed(*v.standard, decimals) + "：" + s;
    if (!v.missing.empty()) s += "（未入力 " + std::to_string(v.missing.size()) + "：行の「未評価：」）";
    return s;
  };
  t.rows.push_back({"", "UA", "外皮平均熱貫流率（参考値）", "", fixed(p.aEnv, 2), value(p.ua, 2) + " W/m²K", "",
                    p.ua.value ? fixed(p.sumQ, 1) : std::string(), "", "", state(p.ua, 2)});
  t.rows.push_back({"", "ηAC", "冷房期の平均日射熱取得率（参考値）", "", "", "", "", "", "", value(p.etaAC, 1), state(p.etaAC, 1)});
  t.rows.push_back({"", "ηAH", "暖房期の平均日射熱取得率（参考値）", "", "", "", "", "", "", value(p.etaAH, 1),
                    p.etaAH.value ? "基準値なし（一次エネの暖房の計算に使う値）" : envelopeStatusLabel(p.etaAH.status)});
  int rank = 0;
  for (const EnvelopeHeatRow& r : p.rows) {
    const EnvelopePart& e = r.part;
    std::string how = r.heatEvaluated ? r.uShort : std::string();  // short: the sheet stays small (full in the AI's u_basis)
    std::string missing;
    for (const auto& m : r.heatMissing) missing += (missing.empty() ? "" : "・") + m;
    for (const auto& m : r.solarMissing) missing += (missing.empty() ? "" : "・") + m;
    if (e.performanceStale) how = "要確認：性能を入れた後に建具が変わった" + (how.empty() ? std::string() : "／" + how);  // lane lawsafe1 E8
    if (!missing.empty()) how = "未評価：" + missing + (how.empty() ? "" : "／" + how);
    else if (!r.etaShort.empty()) how += "／" + r.etaShort;
    const std::string u = r.psi >= 0 ? "Ψ " + fixed(r.psi, 2) : r.u >= 0 ? fixed(r.u, 3) : std::string();
    const std::string area = e.part == "earth_floor" ? fixed(e.areaM2, 2) + "（外周 " + fixed(e.perimeterM, 2) + " m）" : fixed(e.areaM2, 2);
    const std::string where = e.level + (e.direction.empty() ? std::string() : (e.level.empty() ? "" : "・") + envelopeDirectionLabel(e.direction));
    const std::string eta = r.solarEvaluated && r.etaC >= 0
                                ? (r.etaH >= 0 && r.etaH != r.etaC ? fixed(r.etaH, 3) + "・" + fixed(r.etaC, 3) : fixed(r.etaC, 3))
                                : std::string();
    t.rows.push_back({r.heatEvaluated ? std::to_string(++rank) : std::string("―"), envelopePartLabel(e.part), e.name, where, area, u,
                      r.h >= 0 ? fixed(r.h, 2) : std::string(), r.heatEvaluated ? fixed(r.q, 2) : std::string(),
                      r.heatEvaluated ? fixed(r.share, 1) : std::string(), eta, how});
  }
  t.notes.push_back(envelopePerformanceSummary(p));
  if (const std::string top = envelopeTopLosses(p); !top.empty()) t.notes.push_back(top);
  for (const std::string& s : p.leftOut) t.notes.push_back("未評価：" + s);  // lane lawsafe1 E3, E4: no row to say it on
  if (const std::string s = partialWorkNote(document); !s.empty()) t.notes.push_back(s);
  t.notes.push_back("順は熱の逃げ（面積×U×H、土間床等は外周×Ψ×H）の大きい順。足りない値は行の「未評価：」。");
  for (const std::string& c : p.shortCautions) t.notes.push_back(c);
  t.notes.push_back("根拠：建研 技術情報（住宅）第三章 第二節 外皮性能 Ver.13（2026.04）・第三節 熱貫流率及び線熱貫流率 Ver.28"
                    "（2026.11）・第四節 日射熱取得率 Ver.21（2026.10）、基準値は基準省令 第1条第1項第2号イ(1) の表（令和8年4月1日施行の版）。");
  return t;
}

std::vector<ObjectId> envelopePerformanceTargets(const Document& document) {
  const EnvelopePerformance p = envelopePerformance(document);
  std::vector<ObjectId> out(3);  // the UA・ηAC・ηAH rows
  for (const EnvelopeHeatRow& r : p.rows) out.push_back(r.part.id);
  return out;
}

std::vector<int> envelopePerformanceInputRows(const Document& document) {
  const EnvelopePerformance p = envelopePerformance(document);
  std::vector<int> out(3, -1);
  for (const EnvelopeHeatRow& r : p.rows) out.push_back(static_cast<int>(r.inputRow));
  return out;
}

std::vector<PermitCheck> envelopePerformanceChecks(const Document& document) {
  std::vector<PermitCheck> out;
  if (envelopeRoute(document) == "spec") return out;  // 仕様基準: no calculation
  const EnvelopePerformance p = envelopePerformance(document);
  if (p.rows.empty()) return out;
  std::string details = envelopePerformanceSummary(p);
  if (const std::string top = envelopeTopLosses(p); !top.empty()) details += "\n" + top;
  std::vector<ObjectId> targets;
  std::set<std::string> listed;
  int shown = 0, more = 0;
  for (const auto* v : {&p.ua, &p.etaAC})
    for (const std::string& m : v->missing) {
      if (!listed.insert(m).second) continue;
      if (++shown <= 8) details += "\n未入力：" + m;
      else ++more;
    }
  if (more) details += "\nほか " + std::to_string(more) + " 件（表の「外皮の参考計算」）";
  for (const EnvelopeHeatRow& r : p.rows)
    if ((!r.heatEvaluated || !r.solarEvaluated) && !r.part.id.empty() &&
        std::find(targets.begin(), targets.end(), r.part.id) == targets.end())
      targets.push_back(r.part.id);
  details += "\n表は「表…」の「外皮の参考計算」（AI の envelope_performance）。正式な計算書は Web プログラムの結果です。";
  const bool notEvaluated = p.ua.status == "not_evaluated" || p.etaAC.status == "not_evaluated";
  bool check = p.ua.status == "exceeds" || p.etaAC.status == "exceeds";
  int stale = 0;
  for (const EnvelopeHeatRow& r : p.rows)
    if (r.part.performanceStale) {
      ++stale;
      if (std::find(targets.begin(), targets.end(), r.part.id) == targets.end()) targets.push_back(r.part.id);
    }
  if (stale > 0) {  // lane lawsafe1 E8: the figures stay, for the person to look at
    details += "\n要確認：建具の性能 " + std::to_string(stale) + " 件は、入れた後に建具か品番が変わった（今の建具の値を入れ直す）。";
    check = true;
  }
  if (const std::string s = partialWorkNote(document); !s.empty()) details += "\n" + s, check = true;  // lane lawsafe1 E11
  out.push_back({"外皮の参考計算（UA・ηAC）", notEvaluated ? "未評価" : check ? "要確認" : "参考値", details, targets,
                 notEvaluated || check});
  return out;
}

namespace {
// docs/lanes/energy3.md: what to give, and with which command, for each reason a row is not worked out.
json fixesFor(const EnvelopeHeatRow& r) {
  const EnvelopePart& e = r.part;
  json out = json::array();
  const auto add = [&](const std::string& what, const std::string& command, json args) {
    for (const json& f : out)
      if (f.value("command", std::string()) == command) return;
    out.push_back({{"what", what}, {"command", command}, {"args", std::move(args)}});
  };
  std::vector<std::string> all = r.heatMissing;
  all.insert(all.end(), r.solarMissing.begin(), r.solarMissing.end());
  for (const std::string& m : all) {
    const auto has = [&](const char* w) { return m.find(w) != std::string::npos; };
    if (has("土間の高さ")) add(m, "set_room_finish", {{"id", e.id}, {"floor_offset", "<土間床上端 FL から mm>"}});
    else if (has("天井を作って")) add(m, "make_ceilings", {{"rooms", {e.id}}, {"then", "set_insulation をその天井に"}});  // lane lawsafe1 E1
    else if (has("床ツールの床")) add(m, "create_slab", {{"then", "set_insulation と set_envelope_inputs（method）をその床に"}});
    else if (has("基礎の立上りが無い")) add(m, "generate_foundation", json::object());
    else if (has("地盤面")) add(m, "set_site_ground", json::object());
    else if (has("地域")) add(m, "set_energy_route", {{"region", "<1-8>"}});
    else if (has("方位")) add(m, "set_site_north", json::object());
    else if (has("枠の種類")) add(m, "set_envelope_inputs", {{"items", {{{"id", e.id}, {"index", e.index}, {"frame", "<wood_resin…>"}}}}});
    else if (has("工法")) add(m, "set_envelope_inputs", {{"items", {{{"id", e.id}, {"method", "<code>"}}}}});
    else if (has("熱貫流率") || has("日射熱取得率"))
      add(m, "set_opening_performance", {{"host", e.id}, {"openings", {e.index}}});
    else if (has("断熱") || has("λ") || has("厚さ")) add(m, "set_insulation", {{"ids", {e.id}}});
  }
  return out;
}
}  // namespace

std::string envelopePerformanceJson(const Document& document) {
  const EnvelopePerformance p = envelopePerformance(document);
  const auto value = [](const EnvelopeValue& v) {
    return json{{"value", v.value ? json(*v.value) : json(nullptr)},
                {"raw", v.value ? json(v.raw) : json(nullptr)},
                {"standard", v.standard ? json(*v.standard) : json(nullptr)},
                {"status", v.status},
                {"status_label", envelopeStatusLabel(v.status)},
                {"missing", v.missing}};
  };
  json rows = json::array();
  int rank = 0;
  for (const EnvelopeHeatRow& r : p.rows) {
    const EnvelopePart& e = r.part;
    json j{{"rank", r.heatEvaluated ? json(++rank) : json(nullptr)},
           {"part", e.part},
           {"label", envelopePartLabel(e.part)},
           {"id", e.id},
           {"name", e.name},
           {"input_row", r.inputRow},
           {"direction", e.direction},
           {"adjacent", e.adjacent},
           {"area_m2", e.areaM2},
           {"heat_evaluated", r.heatEvaluated},
           {"u", r.u >= 0 ? json(r.u) : json(nullptr)},
           {"h", r.h >= 0 ? json(r.h) : json(nullptr)},
           {"q_w_per_k", r.heatEvaluated ? json(r.q) : json(nullptr)},
           {"share_percent", r.heatEvaluated ? json(r.share) : json(nullptr)},
           {"u_basis", r.uBasis},
           {"heat_missing", r.heatMissing},
           {"solar_evaluated", r.solarEvaluated},
           {"eta_h", r.solarEvaluated && r.etaH >= 0 ? json(r.etaH) : json(nullptr)},
           {"eta_c", r.solarEvaluated && r.etaC >= 0 ? json(r.etaC) : json(nullptr)},
           {"nu_h", r.solarEvaluated && r.nuH >= 0 ? json(r.nuH) : json(nullptr)},
           {"nu_c", r.solarEvaluated && r.nuC >= 0 ? json(r.nuC) : json(nullptr)},
           {"eta_basis", r.etaBasis},
           {"solar_missing", r.solarMissing}};
    if (!e.openingId.empty()) j["opening_id"] = e.openingId, j["index"] = e.index;
    if (e.part == "earth_floor") {
      j["perimeter_m"] = e.perimeterM, j["psi"] = r.psi >= 0 ? json(r.psi) : json(nullptr);
      j["earth_top_basis"] = e.earthTopBasis;  // docs/lanes/energy3.md
    }
    if (e.part == "foundation_wall") j["length_m"] = e.lengthM, j["height_mm"] = e.heightMm, j["concrete_mm"] = e.concreteMm;
    if (!r.heatMissing.empty() || !r.solarMissing.empty()) j["fix"] = fixesFor(r);  // docs/lanes/energy3.md
    rows.push_back(std::move(j));
  }
  return json{{"reference_only", kNotSheet},
              {"region", p.region > 0 ? json(p.region) : json(nullptr)},
              {"route", p.route},
              {"summary", envelopePerformanceSummary(p)},
              {"ua", value(p.ua)},
              {"eta_ac", value(p.etaAC)},
              {"eta_ah", value(p.etaAH)},
              {"a_env_m2", p.aEnv},
              {"sum_q_w_per_k", p.sumQ},
              {"rows", rows},
              {"how_to_fill",
               "rows are the larger heat loss first. Fill what is missing: insulation set_insulation; 隣接空間・工法・枠・土間床等 "
               "set_envelope_inputs (id, index for an opening); an opening's U / η / glass η / 和障子 set_opening_performance; "
               "an earth floor's top set_room_finish floor_offset (a mat foundation gives its slab top); north set_site_north; "
               "region set_energy_route. docs/lanes/energy3.md: a row's 'fix' lists the command for each reason. 基礎壁 "
               "(foundation_wall): the stems' insulation set_insulation on the stem id; 基礎断熱 for the whole house or only the "
               "earth floors: set_envelope_inputs {id: stem, foundation: whole | earth}. Then read this again."},
              {"cautions", p.cautions},
              {"sources", p.sources}}
      .dump();
}

}  // namespace sbr::doc
