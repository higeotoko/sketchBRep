#pragma once
// Lane drawpolish1 (docs/lanes/drawpolish1.md): 建築基準法施行令 第129条の2の5 第2項第三号 (e-Gov, 令和8年11月24日施行の版, read
// 2026-12-24): the openings of the mechanical ventilation straight to the outside air (the 給気口 and 排気口, and a supply
// fan's intake) are given an equipment against rain coming in and against rats, insects, dust and the like. What it is
// (深形フード・防虫網 ...) is the person's to give, a line per device ("device_outside_guard"); 「未入力」 until then. Said in the
// 機器表 and by the row of stage 3; nothing is judged from the words.

#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;
class Modeler;

// A device whose duct or hole opens to the outside: 給気口, 換気扇, レンジフード.
bool opensOutside(const std::string& deviceKind);
// One line; "" takes it away. One undo step.
Status setDeviceOutsideGuard(Modeler& modeler, const ObjectId& id, const std::string& words);

// Lane refcompare5: the product and the diameter of its duct or hole, for the 換気・空調図 (AirPlan.h). Nothing given: that one
// stays; "" takes it away. One undo step.
Status setDeviceAirwork(Modeler& modeler, const ObjectId& id, const std::optional<std::string>& product, const std::optional<std::string>& duct);

struct VentOutlet {
  ObjectId id;
  std::string kind;   // the device's kind
  std::string label;  // 給気口 / 換気扇（排気） ...
  std::string room, level;
  std::string guard;  // as given; empty: not given
  std::string product, duct;  // lane refcompare5: the product, the diameter of its duct or hole (「100φ」)
};
std::vector<VentOutlet> ventOutlets(const Document& document);
// The rows of the 機器表 (部位・仕様・性能値・位置・制御方法・数・資料), the outlets of one kind and guard in one row.
std::vector<std::vector<std::string>> ventOutletRows(const Document& document);
}  // namespace sbr::doc
