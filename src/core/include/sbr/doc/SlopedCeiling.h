// Lane nobori4 (docs/406 その 22, docs/lanes/nobori4.md): a ceiling that follows the roof (勾配天井).
//
// The ceiling's underside over a plan point: the underside of the roof over it (the roof's lowest layer: the 垂木 of a
// 和小屋, the 野地板 of a 登り梁＋野地直張り build-up) less the plumb depth of the 登り梁 on that roof plane (their top is
// on the roof's underside: the read-back sloped_beams low_end_top / high_end_top), never higher than the room's ceiling
// height when one is given (the rest flat at it). Worked out from the roofs as they stand (construction::roofsToFit),
// so gable, shed, hip and an L with its valley all give it; the roofs looked at are those bearing above the room's floor
// and below the next floor level over it (a 1F room under a 2F floor is not under the main roof).
//
// 令第21条第2項 (e-Gov, 令和8年11月24日施行の版で読んだ): 天井の高さは室の床面から測り、一室で天井の高さの異なる部分がある
// 場合においては、その平均の高さによる。The average is worked out as the room's volume under the ceiling over its floor
// area (容積 ÷ 床面積: the usual reading; the article gives no formula).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
struct SlopedCeilingPiece {
  std::vector<gp_Pnt> outline;  // plan (z 0), the outer loop
  double a = 0.0, b = 0.0, c = 0.0;  // the ceiling's underside z = a x + b y + c (world)
  bool flat = false;                 // at the ceiling height (cut off there), or a part not under a roof
  double area = 0.0;                 // mm2
  double mean = 0.0;                 // mm from the floor (over this piece)
  std::string roof;                  // the roof object's id ("" for a flat part)
  double drop = 0.0;                 // the 登り梁's plumb depth taken off the roof's underside (0: under the roof itself)
};
struct SlopedCeiling {
  double floorZ = 0.0;
  double area = 0.0;      // mm2 with a ceiling (the room's inner outline, less any part with neither roof nor height)
  double volume = 0.0;    // mm3 under the ceiling
  double average = 0.0;   // mm (令21条2項 平均の高さ = volume / area)
  double lowest = 0.0, highest = 0.0;  // mm from the floor
  double uncovered = 0.0;              // mm2 of the room under no roof and with no ceiling height (no ceiling there)
  bool underBeams = false;             // some part hangs under 登り梁
  std::vector<SlopedCeilingPiece> pieces;
  std::vector<std::string> notes;  // for a person (what was read, what is missing)
};
// The ceiling of a room that has a sloped ceiling (RoomFinish::slopedCeiling); nullopt when it is not sloped, its
// outline is not known, or no roof is over it.
std::optional<SlopedCeiling> slopedCeiling(const Document& document, const RoomInfo& room, const RoomFinish& finish);
// The ceiling board: `thickness` (mm, plumb) over the underside of every piece, one solid per piece (a compound).
TopoDS_Shape slopedCeilingBoard(const SlopedCeiling& ceiling, double thickness);
// The underside z over a plan point (world), or nullopt where no piece is.
std::optional<double> slopedCeilingZ(const SlopedCeiling& ceiling, double x, double y);
// The ceiling of the room (by its marker's id) as worked out from the roofs, for the schedules: nullopt as above.
std::optional<SlopedCeiling> slopedCeilingOfRoom(const Document& document, const ObjectId& room);
}  // namespace sbr::doc
