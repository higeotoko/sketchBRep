#pragma once
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <TopoDS_Edge.hxx>
#include <TopoDS_Shape.hxx>

#include "sbr/FrameHole.h"  // lane sashmodel1
#include "sbr/doc/Document.h"

namespace sbr::doc {
struct SashSolidsAsk;
}
namespace sbr::draw {
// Door / window fittings of wall openings, drawn as plan symbols (view and drawings).
// A fitting is {"type": T, ...}:
//   none            plain opening, no symbol (removes a fitting)
//   window          glass lines inside the wall
//   swing_single    hinged door: "hinge" left|right, "swing" in|out
//   swing_double    pair of hinged leaves meeting in the middle: "swing" in|out
//   sliding_single  片引き: one leaf, "slide" left|right (the side it opens to)
//   sliding_double  引違い: two leaves on two tracks
//   sliding_bi      両引き: two leaves opening to both sides
//   projected       すべり出し窓 (lane frameinputs, 例題I 抜-5): "pivot" vertical (縦すべり出し: "hinge" left|right, as
//                   seen from the cut side) | horizontal (横すべり出し, hung at its top); opens outwards (the cut side).
//   shutter / sliding_pocket / sliding_triple / hatch, "hung", "cover" (雨戸・窓シャッター): FittingExtras.h (lane fittings1)
// "frame_depth" (枠の見込み) and "reveal" (ちり) mm, both optional and never assumed (lane detailrest2).
// Lane detailrest3 (docs/lanes/detailrest3.md), all optional and never assumed: "frame_material" (枠の材, words); "undercut" (戸の下の
// すき間 mm, over the 敷居・沓摺 or the floor); "threshold" none | shikii (敷居) | kutsuzuri (沓摺) with "threshold_height" (over the floor,
// 0: level with it) and "threshold_width" (見込み); "casing" none | yes with "casing_width" (見付) and "casing_thickness".
// Doors (a fitting other than window / projected): "transom" mm (lane frameinputs: 欄間付き扉), the height of the
// fixed glass over the leaves, from the opening's top (a bar between; 0 = none).
// "out" is the side the opening was cut from (its face normal), "in" the other side.
// left / right are as seen from the side the door opens to (swing), or from the cut side
// (sliding). Symbols are drawn to the opening's real width and wall thickness; their
// leaf thickness (30 mm), track gap (20 mm), overlaps (25 / 50 mm) and glass gap (30 mm)
// are drawing conventions, not product dimensions.
Result<std::string> normalizeFitting(const std::string& fitting);
// Lane detailrest3: what is given of these, in a person's words ("" when not; a size of one that is there: 「未入力」).
struct FittingEdges {
  std::string material, undercut, threshold, casing;
  bool empty() const { return material.empty() && undercut.empty() && threshold.empty() && casing.empty(); }
  std::string line(bool door) const;  // 「枠の材 杉、戸の下のすき間 10、敷居・沓摺 なし、ケーシング 未入力」; "" when nothing is given
};
FittingEdges fittingEdges(const std::string& fitting);

// The kinds offered to people (label in Japanese, fitting JSON), "none" first.
struct FittingChoice {
  std::string label;
  std::string fitting;
};
// The way a fitting opens, from a point in plan (docs/188, as the owner's SketchUp extension picks
// it): on which side of the wall the point is (in / out), and over which half of the opening (the
// hinge, the side a 折れ戸 gathers at, the way a 片引き opens). `center` and `normal`: the
// opening's middle on its face and the face's direction (OpeningInfo), `depth` the wall's
// thickness there. The fitting's type and sizes stay. Refused for fittings with no way to choose.
Result<std::string> fittingTowards(const std::string& current, const gp_Pnt& center, const gp_Dir& normal, double depth,
                                   const gp_Pnt& point);
const std::vector<FittingChoice>& fittingChoices();
// docs/188 (as the owner's SketchUp extension asks): the kinds alone ({"type": ...}), and for a
// kind the ways it can open (the keys that say so: hinge / swing / slide / fold), labelled.
const std::vector<FittingChoice>& fittingKinds();
std::vector<FittingChoice> fittingWays(const std::string& type);

struct SymbolOptions {
  double z = 0.0;                       // plan height (the cut): openings it passes through
  const std::set<std::string>* only = nullptr;  // host ids to draw (all when null)
  // docs/188: only this opening (its id), drawn with this fitting instead of its own (a preview).
  std::string onlyOpening;
  std::string fittingOverride;
  // docs/299: this opening (its id) is left out: the plan while a preview shows it another way.
  std::string skipOpening;
  // Lane drawfix2 (docs/453 D-8): instead, the openings of the storey [storeyBottom, storeyTop) (their sills) the plane z
  // does not pass through: a 腰高窓 or 高窓 over the cut, a 地窓 under it. The plan draws them in the hidden pen.
  bool beyondCut = false;
  double storeyBottom = 0.0, storeyTop = 0.0;
  // Lane plainplan1: a small-scale plan (1:75 and smaller): a sliding leaf is one line, the two of a 引違い apart enough to read.
  bool oneLine = false;
  double paper = 100.0;  // lane marks1: one paper mm (the short line where a 引違い's leaves meet)
  const std::set<std::string>* pastStorey = nullptr;  // lane houses6a: walls whose openings over storeyTop are this storey's too
};
// World edges (lines and arcs at height z) for every fitted opening the plane z passes through.
std::vector<TopoDS_Edge> openingSymbols(const doc::Document& document, const SymbolOptions& options);

// The fittings as solids (docs/97 N-01, docs/146), for the 3D view and elevations / sections:
// a frame lining the opening (30 wide, through the wall; no bottom rail for doors), and closed:
// glass (6 thick) for windows, leaves (40 thick) for doors, as the fitting's type has them.
// Display only: not objects of the model. A fitting with its sill on the floor is a door.
struct FittingSolid {
  TopoDS_Shape shape;
  std::string part;  // frame | glass | leaf | sash | handle | symbol | cover (雨戸・窓シャッター) | trim (額縁)
  doc::ObjectId host;
  std::string openingId;
  std::string finish;  // lane sashmodel1: "resin" (the room's side of a sash), "packing" (beside the 額縁), "wood" (an inner door's frame), "stop" (its 戸当り); empty: the part's own
};
// The colour and opacity a fitting's part is shown and written out with (the 3D, IFC, SKP, glTF ...).
struct FittingColor {
  double r, g, b, opacity;
};
FittingColor fittingColor(const std::string& part, const std::string& finish);
// Who the fittings are made for: the screen; a drawing; a drawing at a small scale (drawingUse); a file for others.
enum class FittingUse { Screen, Drawing, MiddleDrawing, SmallDrawing, Exchange };
FittingUse drawingUse(double paperScale);  // 1 : paperScale
// The sash asked for as fittings of an opening: `at` the foot of its left end as seen from the room, on the frame's room face,
// `right` along it. false: nothing (too small).
bool putSash(const doc::SashSolidsAsk& ask, const gp_Pnt& at, const gp_Vec& right, const doc::ObjectId& host, const std::string& opening, std::vector<FittingSolid>& out);
// How it is made for each use, and how deep its fin stands from the frame's room face.
void sashFor(FittingUse use, doc::SashSolidsAsk& ask);
constexpr double kSashFin = 52.0;
// Lane sashshape2: what the 3D asks for the sash of an opening of an outer wall (null: it is not one the section tells, or it stands
// at a bay window's front), for the drawings of its front. `fromRoom`: the opening was cut from the room's side.
struct SashAsked {
  std::shared_ptr<const doc::SashSolidsAsk> ask;
  bool fromRoom = false;
  std::string why;  // lane sashshape3: a window or door of an outer wall that is drawn as boxes: why, in a person's words
  explicit operator bool() const { return ask != nullptr; }
};
SashAsked openingSash(const doc::Document& document, const doc::ObjectId& host, const std::string& openingId);
// Lane look3 (docs/lanes/look3.md): the drawings: a window or a sliding unit with a product of the sash
// catalogue is given its frame between the catalogue's outer size W x H and its inner reference size w x h, its panes
// without stiles (the catalogue gives no width of a sash's stile), and a sliding unit's meeting line (召合せ) where its
// panes meet. Without a product: as before.
// Lane sashmodel1, sashshape2 (docs/lanes/sashmodel1.md): the windows and doors of an outer wall are put together from
// the sash's section (SashSolids.h) instead; in their plain form for the drawings.
// `holes`: given, the openings whose wall is to be shown with the frame's outline cut out (FrameHole.h) are told there, and
// their frames are not made to cover the wall's strip beside them.
std::vector<FittingSolid> fittingSolids(const doc::Document& document, const std::set<std::string>* only = nullptr,
                                        FittingUse use = FittingUse::Screen, FrameHoles* holes = nullptr);
// `wall` (its world shape) as it is to be shown; itself when it has no such opening.
TopoDS_Shape wallAsShown(const TopoDS_Shape& wall, const std::vector<FrameHole>& holes);
}  // namespace sbr::draw
