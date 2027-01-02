#pragma once

// A2-6 (docs/lanes/vent3.md): the 24-hour ventilation's capacity worked out with the whole pressure loss of the way
// (建築基準法 第28条の2 第三号、令第20条の8 第1項第一号イ(3)、平成15年国土交通省告示第274号 第1 一: 給気機又は排気機は、
// 換気経路の全圧力損失（直管部損失、局部損失、諸機器その他における圧力損失の合計）を考慮して計算により確かめられた
// 給気能力又は排気能力を有する). Read 2026-12-02: 告示274号 on the MLIT notice database (平成18年告示第1169号 までの
// 改正), 令第20条の8 on the e-Gov law API.
//
// The notice gives no formula. How it is checked follows MLIT's own answer to the public comments on the notice
// (国土交通省「ご意見・ご質問／国土交通省の考え方」, https://www.mlit.go.jp/pubcom/02/kekka/pubcomk137/02.pdf, read
// 2026-12-02): to the reading "① 配管を伴う場合：最長管の圧力損失係数を算定し、必要風量が流れた時の圧力損失と換気扇の機外静圧
// とを比較し判定する。② 配管を伴わない場合（壁取付換気扇）：換気扇の開放状態の換気量と必要換気量を比較して判定する。
// 換気扇の風量静圧特性はメーカー表示値を使う。配管部材の圧力損失係数はメーカー表示を使ってもよい。建物の給気側（給気口や
// 隙間）の圧力損失は考慮しなくてもよい" MLIT answered "品確法の算定方法と同じもので結構です". So:
// - a ducted fan: the losses of its longest way at the fan's design airflow (直管部: length × loss per metre; 局部: bends,
//   terminals; 諸機器その他: count × loss each — every value from the maker's data or a manual, with its source) summed,
//   against the fan's static pressure at that airflow read from its P-Q points (straight lines between the points);
// - a fan without a duct: its airflow at 0 Pa (開放状態) against its design airflow; or, when the losses of its wall pipe
//   and outdoor terminal are given (docs/lanes/rules-struct; 建研 第五章 Ver.07 付録 B.2 壁付け式), those at the design
//   airflow against its static pressure there, as a ducted one (straight / terminal parts only);
// - the design airflows of the unit's exhaust (第三種) / supply (第二種) / both (第一種) fans summed against Σ Vr of the
//   居室 it serves (令第20条の8 第1項第一号イ(1)(2)).
// Nothing here is a pass: 足りる / 不足 / 未評価 / 未入力 are comparisons of what was given.
//
// The inputs are kept on the room markers in "vent_calc" (JSON, as ventilationCalcJson writes it); every room of one
// ventilation unit (its "fan_unit" name) gets the same, as the airflow and the method do (docs/213, A2-3).

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

// One part of a fan's way: kind straight (直管部, count = metres, unitPa = Pa per metre), bend (曲がり・分岐など局部,
// count = pieces), terminal (給気口・排気口・フードなど端末, pieces), device (フィルター・消音器など諸機器, pieces),
// other (その他, pieces). unitPa: the loss at the fan's design airflow, from the source.
// exponent (docs/lanes/rules-struct, A2-6): n of the part's 風量-静圧特性 ΔP(Q) = a·Q^n (建研「エネルギー消費性能の計算方法
// （住宅）」第五章 換気設備 Ver.07 付録 D: each part's characteristic as a power fit), from the same source; with it the
// part's loss at another airflow is count·unitPa·(Q / design airflow)^n. No default: none given, no operating point.
struct VentLoss {
  std::string kind, label;
  double count = 0.0, unitPa = 0.0;
  std::string source;
  std::optional<double> exponent;
};
// A fan (送風機): role supply (給気機) / exhaust (排気機); flowM3h its design airflow (m3/h); pq its static pressure -
// airflow points (m3/h, Pa) from the maker's data (pqSource); ducted: a duct way (losses) or none (wall-mounted).
struct VentFan {
  std::string name, role;
  double flowM3h = 0.0;
  bool ducted = true;
  std::vector<std::pair<double, double>> pq;
  std::string pqSource;
  std::vector<VentLoss> losses;
};
struct VentilationCalc {
  std::vector<VentFan> fans;
};

// JSON: {"fans": [{"name", "role", "flow_m3h", "ducted", "pq": [[q, p], ...], "pq_source",
//                  "losses": [{"kind", "label", "count", "unit_pa", "source"}]}]}. Read: an error names what is wrong.
Result<VentilationCalc> ventilationCalcFromJson(const std::string& text);
std::string ventilationCalcJson(const VentilationCalc& calc);
std::string ventLossKindLabel(const std::string& kind);  // 直管部 / 局部（曲がり等）/ 局部（端末）/ 諸機器 / その他
// The calculation kept on a room (empty: none, or it does not read).
std::optional<VentilationCalc> ventilationCalcOf(const Document& document, const ObjectId& room);
// Kept on the room and every other room of its ventilation unit, one undo step. No fans: taken away.
Status setVentilationCalc(Modeler& modeler, const ObjectId& room, const VentilationCalc& calc);

// The static pressure at airflow q on the points (straight lines between them, sorted by airflow); none outside them.
std::optional<double> pqPressureAt(std::vector<std::pair<double, double>> pq, double q);
// The airflow at 0 Pa (開放状態): the largest airflow of a point at 0 Pa; none when there is no such point.
std::optional<double> pqOpenFlow(std::vector<std::pair<double, double>> pq);

// The operating point (docs/lanes/rules-struct, A2-6; 建研 第五章 3.8 設計風量: the airflow estimated from the fan's
// 静圧-風量特性 and the way's): where the fan's P-Q line meets the way's resistance Σ count·unitPa·(Q/Qd)^n, found by
// bisection on each P-Q segment where the difference changes sign. Needs every part's exponent; none outside the points.
// Reference only: 足りる / 不足 stays the comparison at the design airflow (建研 付録 B, MLIT's answer).
struct VentOperatingPoint {
  std::optional<double> flowM3h, pressurePa;
  std::string why;  // when there is none
};
VentOperatingPoint ventOperatingPoint(const VentFan& fan);

struct VentFanResult {
  VentFan fan;
  double straightPa = 0, localPa = 0, devicePa = 0, lossPa = 0;  // 直管部・局部・諸機器その他・合計
  std::optional<double> fanPa, openFlow;
  VentOperatingPoint operating;  // the operating point (reference)
  std::string state;  // 足りる / 不足 / 未評価
  std::string text;
};
VentFanResult ventFanResult(const VentFan& fan);  // one fan by itself (the screen shows it as it is typed)
struct VentUnitCalc {
  std::string unit;                  // the ventilation unit's name, or the room's name when it has none
  std::vector<ObjectId> rooms;       // its rooms (the 居室 first)
  std::vector<std::string> roomLines;  // 居室 with its Vr
  std::optional<double> required;    // Σ Vr of the 居室 (m3/h); none when one cannot be worked out
  std::string method, capacity;      // as given on its rooms (A2-3)
  double enteredM3h = 0;             // the effective airflow given on its rooms
  bool hasCalc = false, mixed = false;  // mixed: its rooms were given different calculations
  std::vector<VentFanResult> fans;
  double supplyM3h = 0, exhaustM3h = 0;
  std::string state;  // 足りる / 不足 / 未評価 / 未入力 / 要確認 / 明らかな場合
  std::string text;
};
// The units with a calculation, or with a 居室 whose capacity is to be checked by calculation (A2-3 "calculated").
std::vector<VentUnitCalc> ventilationCapacityCalcs(const Document& document);
// scheduleTable 16: 換気能力の計算書 (one block per unit: the unit, its fans, their losses item by item).
draw::Table ventilationCapacityTable(const Document& document);
// Stage 3: the row 給気・排気能力の計算書 (nothing when there is no unit to show).
std::vector<PermitCheck> ventilationCapacityChecks(const Document& document);

}  // namespace sbr::doc
