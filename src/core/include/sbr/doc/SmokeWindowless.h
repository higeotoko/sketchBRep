#pragma once
// Lane smoke2 (docs/lanes/smoke2.md): 排煙上の無窓居室 (建築基準法施行令 第116条の2第1項第二号) of each 居室, from the
// model: the part of its outer openings that opens, counted only inside the band of the wall 令和7年国土交通省告示第992号
// gives (天井の高さ 2.6 m 以下: 天井から下方 80 cm 以内; 2.6 m を超える: 床面から 1.8 m 以上), against 1/50 of its floor.
// A room ends 無窓 / 無窓でない / 未判定 (with the input that is missing), never 適合. For a 無窓 room, the 排煙設備
// (令第126条の2) and whether 平成12年建設省告示第1436号 第三号イ (令和7年国交告第998号 第二条で旧第四号から移った) takes it
// away, only from what the model shows; else the person's decision (Modeler::setRoomSmoke) with its source.
//
// Read 2026-12-21: 施行令 on e-Gov (law API, 令和8年政令第355号まで、2026-11-24 施行版); 告示992号・998号 and 国住指第322号
// (令和7年10月31日) from MLIT; 告示1436号 from MLIT's text (平成27年改正まで) with 令和6年国交告第221号 第十条 and 998号 第二条.

#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;
struct PermitCheck;

struct SmokeOpening {
  std::string mark, openingId, hostName;
  ObjectId host;
  std::size_t index = 0;
  std::string fitting;                    // for people (引違い …), empty for a plain opening
  double width = 0, bottom = 0, top = 0;  // mm; bottom / top from the room's floor
  double inBand = 0;                      // mm: the height of the opening inside the band (its mean over the width, by its shape: lane slopewin1)
  double ratio = -1;                      // the part that opens (0 to 1); below 0: not known
  std::string how;                        // how the part was read (or what is missing)
  std::string input;                      // when not known: what to give, in words (the tool too)
  double area = 0;                        // mm2: width × inBand × ratio (0 when not known)
};

struct SmokeRoom {
  ObjectId id;
  std::string name, level;
  std::vector<std::string> joined;  // the room it is one with (令116条の2第2項), by name
  double floor = 0;                 // mm2 (壁芯; with the joined room)
  double ceiling = 0;               // mm, from the floor (0: not given)
  std::string band;                 // 「天井から下方 80 cm 以内（1,600〜2,400 mm）」…, empty when it cannot be told
  double bandLow = 0, bandHigh = 0; // mm from the floor
  std::vector<SmokeOpening> openings;
  double area = 0, required = 0;    // mm2: counted / floor ÷ 50
  std::string state;                // 無窓 / 無窓でない / 未判定
  std::string reason;
  // 令第126条の2 for a 無窓 room (and what it would be for one 未判定): 排煙設備が要る / 告示1436号 第三号イで要しない /
  // 人の確認 / 排煙設備を設ける（人の決め）/ empty for a room that is not 無窓.
  std::string smokeEquipment, smokeEquipmentText;
  // Lane energyfix: what the person decided (Modeler::setRoomSmoke: notice1436_3i / equipment / other; empty: not given)
  // and its source.
  std::string decision, decisionSource;
  // 令第128条の3の2第一号 (無窓 and over 50 m², ceiling 6 m or less): its 内装 (令第128条の5第5項).
  bool interiorRestricted = false;
};

struct SmokeReview {
  std::vector<SmokeRoom> rooms;
  std::vector<std::string> notes;     // the reading, the sources, what is not counted
  std::vector<std::string> notDone;   // the checks that depend on it which SketchBRep does not make
};

SmokeReview smokeWindowlessReview(const Document& document);
// Lane energyfix: how a 無窓 (or 未判定) room is handled, as the sheets write it: the decision with its source, or 「未入力」
// (never chosen by the app); empty for a room that is not 無窓.
std::string smokeHandlingText(const SmokeRoom& room);
std::string smokeWindowlessJson(const Document& document);
// The rows of 工程 9 (居室): one for 排煙上の無窓居室 and, when a room is 無窓, one for 排煙設備 (令第126条の2) and one
// for 内装の制限 (令第128条の3の2).
std::vector<PermitCheck> smokeWindowlessChecks(const Document& document);

}  // namespace sbr::doc
