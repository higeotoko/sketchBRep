// Lane fittings1 (docs/lanes/fittings1.md): the fittings of a house that were missing, and what stands on a window's outside.
//   shutter          "form": roll (巻き上げ) | overhead (オーバーヘッドドア): a door whatever its sill
//   sliding_pocket   引込み戸: "slide" left|right, the side whose wall takes the whole leaf
//   sliding_triple   3枚引き戸: "slide" left|right (all to one side) | both (3枚引違い)
//   hatch            壁の点検口: a door whatever its sill
//   "hung": "top"    上吊り, of 片引き・両引き・引込み戸・3枚引き戸
//   "cover"          of a window or a door that is not one of the above: shutter (窓シャッター) | amado (雨戸, "cover_side":
//                    left|right|both seen from outside, where its 戸袋 is). Kept in the opening's fitting, so it goes with the
//                    window when that is moved, resized, copied, mirrored or removed, in the same undo step.
//   "case_height" / "case_depth" (the シャッターケース; depth: the 戸袋 too), "case_width" (the 戸袋): only as a person gave
//                    them. Without them the shapes are signs, and the drawings and the schedule say 未入力.
#pragma once

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <TopoDS_Edge.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Modeler.h"

namespace sbr::draw {
// Whether a fitting is a door: a shutter and a hatch always, a window never, the others with their sill on the floor.
bool doorFitting(const std::string& type, double sill);
// Whether a cover (雨戸・窓シャッター) can stand on it.
bool takesCover(const std::string& type);
// Checks and copies the keys above from `in` to `out` (normalizeFitting's).
Status normalizeFittingExtras(const nlohmann::json& in, nlohmann::json& out);
bool isFittingExtraKey(const std::string& key);
// The cover an opening has goes on with its next fitting, unless that one names its own ("cover": "none" takes it away).
void keepCover(const nlohmann::json& before, nlohmann::json& next);
// What the extras add to the fitting's name: 「・上吊り」「・窓シャッター付き」「（ケース 高さ 300）」.
std::string fittingExtraWords(const nlohmann::json& fitting);

// An opening as its fitting is drawn: `outside`: whether the face it was cut from is the outer one.
struct FittingPlace {
  gp_Pnt face;  // the opening's middle on the face it was cut from (z: the plan's height for symbols)
  gp_Vec n, u;  // out of that face; along the wall, to the right as seen from there
  double w = 0, h = 0, t = 0, z0 = 0;
  bool outside = true;
  bool exterior = false;  // lane sashshape3: of an outer wall: its fitting is drawn by its parts
  // Lane sashshape3: what the sash in it takes outside the opening at each side and over its head, and stands off the wall's outer face.
  double frameSide = 0, frameHead = 0, frameNose = 0;
  double pocketAt = 0;    // lane sashshape3: a 引込み戸's leaf, its middle from the wall's outer face; 0: in the middle of the wall
  bool plain = false;     // for a drawing at a small scale
};
// Lane sashshape3: the shutter of this fitting (窓シャッター or a garage's) as it is asked of its maker; nothing: none, or not in an outer wall.
struct ShutterAsk;
std::optional<ShutterAsk> shutterAskOf(const nlohmann::json& fitting, const FittingPlace& at);
FittingPlace fittingPlace(const doc::Document& document, const doc::Object& wall, const doc::Modeler::OpeningInfo& opening, double z = 0.0);

// Plan symbols. False: the fitting's type is not one of these (its cover is drawn all the same).
bool extraSymbols(const nlohmann::json& fitting, const FittingPlace& at, std::vector<TopoDS_Edge>& out);
using PutSolid = std::function<void(const TopoDS_Shape&, const char* part)>;
// The leaves of these types, closed, between zi0 and top, iw wide. False: not one of them.
bool extraLeaves(const nlohmann::json& fitting, const FittingPlace& at, double iw, double zi0, double top, double leaf, const PutSolid& add);
// The panes of a 3枚引き window. False: not one.
bool extraPanes(const nlohmann::json& fitting, const FittingPlace& at, double iw, double zi0, double zi1, double glass, const PutSolid& add);
// What stands outside the frame: a window's cover (part "cover"), a shutter's case where its sizes are given.
void extraOutside(const nlohmann::json& fitting, const FittingPlace& at, const PutSolid& add);

// What a drawing of these walls says of them (empty: none there). `storey`: only openings of [first, second); `towards`: only
// those seen from there (an elevation).
std::vector<std::string> fittingNotes(const doc::Document& document, const std::set<std::string>& walls, bool plan,
                                      std::optional<std::pair<double, double>> storey, std::optional<gp_Dir> towards);
// What is in the way of a 引込み戸's pocket or a 戸袋: the wall's end, another opening, a column. For a person to check.
std::vector<std::string> fittingProblems(const doc::Document& document, const doc::ObjectId& wall, const std::string& openingId);
// Lane detailfix1: what the edits since the last call took away and nobody named, for the screen (the AI's answers have them
// as notes); empties the list. Call it before an edit too.
std::string takeTold();
}  // namespace sbr::draw
