#pragma once

// docs/lanes/fire.md (A7-1・A8-7): fire performance on the permit drawings.
//
// 1. The interior finish materials carry a fire class (不燃・準不燃・難燃・なし, Modeler::InteriorMaterial::fire) and a
//    room with fire below the top floor of a house (令128条の4第4項) is compared: its walls and ceiling to be 準不燃材料
//    or better (令128条の5第6項・第1項第2号イ), or the 一戸建ての住宅's combination of 平成21年国交省告示第225号
//    (第1項第2号ロ: the こんろ zone in 特定不燃材料, the rest 難燃材料等), chosen per room.
// 2. The outer walls', eaves' and roof's fire construction (告示の仕様 or 大臣認定) chosen from the options below and
//    compared by the fire zone: 法22条 (roof), 法23条 (outer walls in 延焼のおそれのある部分: 準防火構造), 準防火地域
//    (法61条・令136条の2第三号イ: outer walls and eaves there 防火構造; 法62条: roof). Only what the person chose:
//    never guessed from the wall's layers. Read on e-Gov and the MLIT notice database on 2026-12-02 (the record).
//
// Kept in the structural specifications' JSON (PersistentSettings::structuralSpecs, key "fire"), as the
// 構造詳細図 shows the fire construction (規則第1条の3).

#include <map>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;

// One choice of fire construction. part: wall / eave / roof. level: what it meets —
// "fire" 防火構造 (令108条), "quasi" 準防火構造 (令109条の10), "roof" 屋根 (令136条の2の2・令109条の9),
// "shielded" (an eave shut off from the attic by the wall: 告示1359号 第2 は掛からない).
struct FireSpecOption {
  std::string code, part, level, label, basis;
  bool certified = false;  // 大臣認定: its number is required
};
const std::vector<FireSpecOption>& fireSpecOptions();
const FireSpecOption* fireSpecOption(const std::string& code);

// A room with fire: how its walls and ceiling are finished (令128条の5第6項).
struct KitchenFinish {
  std::string method;     // "" / "standard": 準不燃材料以上 (第1項第2号イ); "notice225": 告示225号の組合せ (ロ);
                          // "notice251_4": 令和2年告示第251号 第四号 (第7項; sprinklers + 令126条の3 の排煙設備,
                          // docs/lanes/rules-fire.md): out of the rule, always 要確認, the source required

  std::string stoveZone;  // notice225: the finish within the こんろ zone (a material name as on the interior list)
};

struct FireEnvelope {
  std::string wall, wallCert, eave, eaveCert, roof, roofCert, source;
  std::map<std::string, KitchenFinish> kitchens;  // by room id
  bool empty() const {
    return wall.empty() && wallCert.empty() && eave.empty() && eaveCert.empty() && roof.empty() && roofCert.empty() &&
           source.empty() && kitchens.empty();
  }
};
FireEnvelope fireEnvelopeOf(const Document& document);
// "" when it may be kept; else why not (Japanese, for the person).
std::string fireEnvelopeProblem(const FireEnvelope& envelope);
std::string fireEnvelopeJson(const FireEnvelope& envelope);  // the "fire" object as text ("{}" when empty)

// The interior materials' fire class as words ("" not given).
std::string interiorFireClassName(const std::string& fire);
bool validInteriorFireClass(const std::string& fire);

// 令128条の4第4項・第128条の5第6項 (the row 内装制限（火を使用する室）of stage 4).
PermitCheck interiorFireCheck(const Document& document);

// The outer walls in the 延焼のおそれのある部分 (法2条6号: 1階 3 m・2階以上 5 m from the registered fire lines).
struct FireSpreadWall {
  ObjectId wall;
  std::string level;
  double distance = 0;  // mm, in plan, to the nearest line
  int metres = 0;
};
struct FireSpreadWalls {
  bool configured = false;  // the fire lines are registered and current
  std::vector<FireSpreadWall> walls;
};
FireSpreadWalls fireSpreadWalls(const Document& document);

// Stage 10's rows: 外壁（延焼のおそれのある部分）, 軒裏, 屋根 by the fire zone.
std::vector<PermitCheck> fireEnvelopeChecks(const Document& document);

// Words to write on an elevation looking from `toViewer` (the side seen): on each outer wall in the 延焼のおそれの
// ある部分 facing it, its construction as chosen; only when a construction is chosen.
struct FireElevationLabel {
  gp_Pnt at;
  std::string text;
};
std::vector<FireElevationLabel> fireElevationLabels(const Document& document, const gp_Dir& toViewer);

}  // namespace sbr::doc
