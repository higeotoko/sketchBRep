#pragma once
// Lane partdetail2 (docs/lanes/partdetail2.md): 式台, the low step of boards before the 上がり框, a kind of 造作 (Furnishing.h,
// key "entrance_platform"). Its floor is the earth floor (土間), its back the front of the 上がり框.

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;
struct FurnishingSpec;
struct FurnishingFit;

inline constexpr const char* kEntrancePlatform = "entrance_platform";
// Its boards in its own coordinates: x0, y0, z0, x1, y1, z1 (as furnishingGuardParts): the tread, the front board, the bearers.
std::vector<std::array<double, 6>> platformParts(const FurnishingSpec& spec);
// The 上がり框's front face nearest the click: where a platform's back goes; its height half the step unless given (`usual`: false).
struct StepFace {
  ObjectId step, room;
  gp_Pnt a, b;     // its ends, at the earth floor's top
  gp_Dir front;    // out over the earth floor
  double drop = 0, away = 0;  // the raised floor over the earth floor; from the point asked
  std::string name;           // the room's
};
std::optional<StepFace> stepFaceNear(const Document& document, const gp_Pnt& at);
FurnishingFit fitPlatform(const Document& document, const FurnishingSpec& spec, const gp_Pnt& pick, bool keepWidth);
}  // namespace sbr::doc
