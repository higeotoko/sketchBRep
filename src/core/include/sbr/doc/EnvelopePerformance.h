#pragma once

// docs/lanes/energy2b.md (A3-2 段2, docs/research/energy_performance_route.md §4): the envelope's reference calculation
// (UA・ηAH・ηAC) worked out in the app from the input table of 段1 (EnvelopeInputs.h). A reference value, never the
// calculation sheet: the sheet is the national web program's (外皮性能の計算プログラム). Nothing is sent anywhere.
//
// Formulas and values, all from the primary sources' text (read 2026-12-03 from the PDFs the research lane fetched on
// 2026-12-02 from https://www.kenken.go.jp/becc/house.html):
// - 建研 技術情報（住宅）第三章第二節 外皮性能 Ver.13 (2026.04): §8.1 式(4) UA (切り上げ 1/100), §8.2 式(5)(6) ηAH (切り下げ
//   1/10)・ηAC (切り上げ 1/10), §8.3 式(8) A_env, 付録B 表1 温度差係数, 付録C 表1・表2 方位係数 (隣接空間が外気以外は 0).
// - 同 第三節 熱貫流率及び線熱貫流率 Ver.28 (2026.11): §5.1.1 2) 面積比率法 表3-1・4・5・6, §5.1.4 式(4)(5) (外張断熱・付加
//   断熱で下地材が貫く時は R × 0.9), §5.2.2 式(6)(7) 表8 (付属部材 和障子 ΔR 0.18), §6.1.1 (木造の熱橋 Ψ = 0), §6.2.1 表13・
//   表14 (土間床等の外周部の Ψ), 付録A 表1 (天然木材 λ 0.12), 表3.1 (表面熱伝達抵抗).
// - 同 第四節 日射熱取得率 Ver.21 (2026.10): §5 式(1)(2) (一般部位 η = 0.034·fα·fsh·U), §6.1 式(3)(4), §6.2.2 式(9) (ドア),
//   §8 (土間床等の外周部 η = 0), 付録A (fsh = 1.0), 付録B.3 (fH 0.51・fC 0.93), B.4 式(2)(3) (上方の日よけ), 付録C 式(1)
//   (ηd = ηg × 0.72 / 0.8), 付録E (fα = 1).
// - 基準省令（平成28年経済産業省・国土交通省令第1号）第1条第1項第2号イ(1) の表（令和8年4月1日施行の版、e-Gov）: the UA and
//   ηAC standards by region.

#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Document.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

// One part of the envelope with what it loses and gains.
struct EnvelopeHeatRow {
  EnvelopePart part;
  std::size_t inputRow = 0;  // its row in envelopeInputs().parts (table 17), to take its inputs in
  bool heatEvaluated = false;
  double u = -1.0;      // W/(m²K) (an earth floor: -1)
  double psi = -1.0;    // an earth floor's perimeter: W/(mK)
  double h = -1.0;      // 温度差係数
  double q = 0.0;       // W/K: A·U·H, or L·Ψ·H for an earth floor's perimeter
  double share = 0.0;   // % of Σq of the evaluated rows
  std::string uBasis;   // how U (Ψ) was found, in words
  std::string uShort, etaShort;  // the same in a few words (the table)
  std::vector<std::string> heatMissing;
  bool solarEvaluated = false;
  double etaH = -1.0, etaC = -1.0, nuH = -1.0, nuC = -1.0;
  double mH = 0.0, mC = 0.0;  // A·η·ν
  std::string etaBasis;
  std::vector<std::string> solarMissing;
};

struct EnvelopeValue {
  std::string status;  // meets (基準値以下) / exceeds (基準値を超える) / no_standard / not_evaluated
  std::optional<double> value, standard;
  double raw = 0.0;  // before the rounding (evaluated)
  std::vector<std::string> missing;  // why not evaluated, in people's words
};

struct EnvelopePerformance {
  int region = 0;  // 1-8; 0 not given
  std::string route;  // energy_route
  double aEnv = 0.0, sumQ = 0.0, sumMH = 0.0, sumMC = 0.0;
  EnvelopeValue ua, etaAH, etaAC;
  std::vector<EnvelopeHeatRow> rows;  // the larger heat loss first (not evaluated last)
  std::vector<std::string> cautions;  // what the reference calculation leaves out or decides
  std::vector<std::string> shortCautions;  // the same in short (the table)
  std::vector<std::string> leftOut;   // lane lawsafe1 E3: of the envelope but not among the rows, with what to do
  std::vector<std::string> sources;   // the versions of the coefficients' tables (must be shown with the result)
};

EnvelopePerformance envelopePerformance(const Document& document);
// The same worked out from given inputs (for tests: a hand-made box), region 1-8 or 0.
EnvelopePerformance envelopePerformanceOf(const EnvelopeInputs& inputs, int region);

// Values of the sources (exposed for tests): 付録B 表1, 付録C 表1・2, 表3.1, 第三節 表3〜6, 表13・14, B.4, the 基準省令's table.
double envelopeTemperatureFactor(const std::string& adjacent, int region);  // -1 unknown
double envelopeOrientationFactor(bool heating, const std::string& direction, int region);  // -1 unknown / none
double groundPerimeterPsi(double heightOverGroundMm);
std::optional<double> uaStandard(int region);
std::optional<double> etaACStandard(int region);
// 付録B.4 (上方の日よけ) or B.4's none; y1, y2, z in mm.
double overhangFactor(bool heating, const std::string& direction, int region, double y1, double y2, double z);

std::string envelopeStatusLabel(const std::string& status);  // 基準値以下（参考）...
// One line for the screens: UA ・ηAC (参考値) and their 参考の照合.
std::string envelopePerformanceSummary(const EnvelopePerformance& p);
// A part for people: 外壁 名前（1FL・南） (the level and direction tell alike parts apart).
std::string envelopeRowName(const EnvelopePart& part);
// "熱の逃げの大きい部位：…" with the first `count` parts and their shares ("" when none is worked out); while UA is not
// worked out the shares are said to be among the parts worked out.
std::string envelopeTopLosses(const EnvelopePerformance& p, int count = 3);

// scheduleTable 19: 外皮の参考計算 (the parts, the larger heat loss first).
draw::Table envelopePerformanceTable(const Document& document);
std::vector<ObjectId> envelopePerformanceTargets(const Document& document);  // per row of table 19
std::vector<int> envelopePerformanceInputRows(const Document& document);     // table 17's row per row of table 19 (-1 none)
// Stage 9: 外皮の参考計算（UA・ηAC）, when the route is not 仕様基準.
std::vector<PermitCheck> envelopePerformanceChecks(const Document& document);
// For the AI (envelope_performance).
std::string envelopePerformanceJson(const Document& document);

}  // namespace sbr::doc
