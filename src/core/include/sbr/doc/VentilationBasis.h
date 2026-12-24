#pragma once

// A2-3 (docs/lanes/vent.md): how the mechanical ventilation of a 居室 meets the rules beyond its airflow, as the person
// gives it on the room (kept in its "room_daylight" with the airflow, Modeler::setRoomVentilation; rooms of one
// ventilation unit share it):
// - the kind (令第129条の2の5第2項第一号: 給気機と排気機 = 第一種、給気機と排気口 = 第二種、給気口と排気機 = 第三種);
// - 平成15年国土交通省告示第274号 第1 三: the room's air pressure at least that of the 天井裏・小屋裏・床裏・壁・物置
//   and the like, those parts excepted that are cut off by a continuous airtight layer or 通気止め (イ) or use only
//   F☆☆☆ or better boards and insulation (ロ, 第一種・第二種ホルムアルデヒド発散建築材料・大臣認定 以外);
// - 同 第1 一: the fans' capacity checked by working out the whole pressure loss of the way (直管部損失・局部損失・
//   諸機器その他), or the reason it is plainly enough (ただし書き), with its basis.
// Read 2026-12-01: 告示274号・273号 on the MLIT notice database (平成18年告示第1169号 までの改正), 令 on e-Gov
// (令和8年政令第284号 施行 2026-11-01). Nothing here judges the design: missing or doubtful inputs are 要確認.

#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

// The values kept on a room ("vent_method", "vent_pressure", "vent_capacity", "vent_capacity_basis").
// method: type1 / type2 / type3 / "" ; pressure: positive (本文：居室の空気圧を天井裏等以上) / airtight (イ) /
// f3star (ロ) / "" ; capacity: calculated (全圧力損失を考慮した計算) / obvious (ただし書き：明らかな場合) / "".
bool validVentMethod(const std::string& v);
bool validVentPressure(const std::string& v);
bool validVentCapacity(const std::string& v);
std::string ventMethodLabel(const std::string& v);    // 第一種換気 ...; "" for ""
std::string ventPressureLabel(const std::string& v);  // 本文 / イ / ロ ...
std::string ventCapacityLabel(const std::string& v);

// Stage 3 (平面): three rows over the 居室 (a room given a daylight kind of dwelling / other): 機械換気の方式、
// 居室の空気圧（告示274号 第1 三）、給気・排気能力の確かめ方（同 第1 一）. 入力済み when every 居室 has it (and
// nothing doubtful), 要確認 otherwise; never a pass. Empty when there is no 居室.
std::vector<PermitCheck> ventilationBasisChecks(const Document& document);

// Lane refcompare2 (docs/lanes/refcompare2.md): how the 天井裏等 of each ventilation unit's 居室 meet 告示274号 第一第三号, for the
// paper with the airflow and the check of the set: one per unit and way given.
struct AtticMeasure {
  std::string unit;    // the unit's name; empty: the room's own fan
  std::string method, pressure;
  std::vector<std::string> rooms;
  std::string state;   // 入力済み / 未入力 / 要確認 (本文 with a 第三種: the rooms tend to be below the 天井裏等)
  std::string label() const;  // 「1階 第3種換気」, or 「LDK の換気設備」
};
std::vector<AtticMeasure> atticMeasures(const Document& document);
std::string atticMeasureText(const AtticMeasure& measure);  // the way in the notice's words, or 未入力 / 要確認

// ---- docs/lanes/vent2.md (A2-3 の残り): 平成15年国土交通省告示第273号 (read 2026-12-01 on the MLIT notice database,
// 平成18年告示第1169号 までの改正). Kept per room (not shared by a ventilation unit) in "room_daylight":
// "hcho_route": how the room meets 令第20条の8 (and 令第20条の7 の表の区分) by 告示273号 instead of the plain 0.5 / 0.3:
//   n1   第1   天井高 2.7 m 以上 + 機械換気 Vr = nAh (n 0.6 … 0.1 by the ceiling height): 0.7 回以上に相当;
//   n2_1 第2一 天井高 2.9 m 以上 + 機械換気 Vr = nAh (n 0.4 … 0.1);
//   n2_2 第2二 外気に常時開放された開口部等の換気上有効な面積の合計 ≥ 床面積 × 15/10000 (no mechanical ventilation);
//   n2_3 第2三 使用時に外気に開放される開口部等 ≥ 15/10000 (住宅等の居室: 第3 二 の読み替えで家具等の売場だけ);
//   n2_4 第2四 真壁造 (外壁に合板等の板状の材料を用いない) で、天井・床に板状の材料を用いない ("no_boards") か、
//        外壁の開口部の建具（通気の空隙のある物）に木製枠を用いる ("wood_frames") — "hcho_shinkabe".
// "hcho_open_m2": the area of n2_2 / n2_3 (m2). 第3 (住宅等の居室) and 第4 (それ以外) take 第1 or any of 第2.
bool validHchoRoute(const std::string& v);     // "" / n1 / n2_1 / n2_2 / n2_3 / n2_4
bool validHchoShinkabe(const std::string& v);  // "" / no_boards / wood_frames
std::string hchoRouteLabel(const std::string& v);
// 告示273号 第1 (route n1, ceiling ≥ 2700 mm) or 第2一 (n2_1, ≥ 2900 mm): n by the ceiling height (mm); nullopt when
// the route has no n or the ceiling is too low for it.
std::optional<double> notice273N(const std::string& route, double ceilingMm);
// What the route makes of a room's mechanical ventilation (令第20条の8). mechanical: it still needs one (n1, n2_1, or
// no route); then n (when the route gives it) replaces the plain 0.5 / 0.3. Otherwise state/text say whether the
// room is out of 第1項 (第2項 + 告示273号 第3 / 第4): 対象外 (met), 参考値を外れる (area short), 要確認 (the
// conditions to see on the drawings, or the input missing). text: one line with the basis.
struct HchoRouteResult {
  bool mechanical = true;
  std::optional<double> n;
  std::string state, text;
};
HchoRouteResult hchoRouteResult(const RoomRow& room);
// 令第20条の7第1項第二号の表: the band a room's ventilation counts as by 告示273号: 0.7 (第1 met), 0.5 (住宅等以外 with
// 第2 met), or nullopt (nothing from the notice). airflowOk: the room's mechanical airflow meets Vr of the route.
std::optional<double> notice273Band(const RoomRow& room, bool airflowOk);

// ---- docs/lanes/vent2.md (A2-1 の残り): 令第20条の3 (e-Gov, 令和8年政令第284号 施行 2026-11-01) for a room with
// cooking appliances. "fire_room" on the room: kitchen (調理室) / other (調理室以外) / "" (from the room's name:
// 台所・キッチン・調理・厨房 or a name ending in K / DK / LDK is a kitchen).
bool validFireRoom(const std::string& v);
bool isKitchenRoom(const RoomRow& room);
// What fireRoomVentilation adds for one room: whether 第1項第二号 / 第三号 takes it out (no ventilation equipment
// needed), and the lines on 第2項第一号イ(1)(2)(3)(5) from the devices placed (supply vents' and exhaust fans'
// heights against the room's ceiling, the supply vents with fans present, more than 12 kW without a hood).
// roomId: the room marker (empty: outside the closed rooms). heatKw: the non-sealed fuel appliances' heat (kerosene
// kg/h × 43.1 / 3.6, 告示1826号 別表の発熱量). The devices are those of the room (any kind).
struct FireRoomFindings {
  bool exempt = false;
  std::string exemptText;           // why it is out (第1項第二号・第三号), when exempt
  std::vector<std::string> lines;   // what was looked at (exempt or not)
  bool attention = false;           // a line to look at (要確認)
};
FireRoomFindings fireRoomFindings(const Document& document, const ObjectId& roomId,
                                  const std::vector<const Modeler::DeviceInfo*>& devices, double heatKw,
                                  bool heatKnown = true);

// docs/lanes/vent2.md: 令第129条の2の5第2項第二号〜第五号 (機械換気設備の給気口・排気口の位置と構造、防虫・防雨、
// 外気の流れ、風道の材料) as a row to confirm on the drawings and specifications; only when there is a 居室 with
// mechanical ventilation.
std::vector<PermitCheck> mechanicalVentilationStructureChecks(const Document& document);

}  // namespace sbr::doc
