// A3-5 (docs/lanes/intake.md): the daylight kind (法28条の居室の区分) guessed from the room's kind, so a room the person
// did not mark is not left 未入力 when its name already says what it is. A guess, shown as one: the person's choice wins.

#include "sbr/doc/Basement.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

std::string guessDaylightKind(const std::string& roomKind, const std::string& mainUse) {
  const RoomKind* kind = findRoomKind(roomKind);
  if (!kind) return {};
  if (!kind->habitable) return "none";
  // A 居室 of a dwelling (住宅・長屋): 住宅の居住のための居室. Other uses (学校・病院・寄宿舎 …) have their own rows of
  // 令第19条: not guessed.
  return dwellingUseKind(mainUse) == "住宅" ? "dwelling" : std::string();
}

std::string daylightKindGuessText(const std::string& guess) {
  if (guess == "dwelling") return "室の種類から：住宅の居住のための居室";
  if (guess == "other") return "室の種類から：その他の居室";
  if (guess == "none") return "室の種類から：居室でない";
  return {};
}

}  // namespace sbr::doc
