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

#include <string>
#include <vector>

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

}  // namespace sbr::doc
