// Lane furniture1 (docs/lanes/furniture1.md): 造作 (what the carpenter makes in the rooms) as objects of the model:
// 玄関収納, カウンター, 棚, 押入の中段と枕棚, ハンガーパイプ, 洗面台, キッチン, 手すり.
// Lane fitout1 (docs/lanes/fitout1.md): the small things on a wall (紙巻器, タオル掛け, 鏡, 物干し金物, カーテンレール, ニッチ), the
// 手すり・柵 at a 吹抜け and at the top of a stair, where the 下地 behind is, movable shelves, drawers.
//
// Each is a solid of its own that keeps its sizes (attribute "furnishing", JSON); its shape is made from them, so a size
// changed makes it again. Its own coordinates: the origin on the floor at the wall, in the middle of its width; X along the
// wall to the right as one faces it, Y into the wall, Z up: it takes y from -depth to 0. Moved, turned, copied and mirrored
// like any object.
//
// They are drawn on the construction set only (平面詳細図, 展開図, 造作の図): the application's drawings are the same with
// and without them. The sizes given when none are asked for are for drawing (目安), not values of a law or of a product.
// A maker's kitchen or washbasin is a fixture (Fixtures.h); a stair's own handrail is the stair's (geom::StairSpec).
#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;
class Modeler;

inline constexpr const char* kFurnishing = "furnishing";  // the object's kind, and the attribute with its sizes

struct FurnishingSpec {
  std::string kind;
  double width = 0;   // along the wall
  double depth = 0;   // out from the wall (a pipe, a rail: to its centre)
  double height = 0;  // a cabinet: its own; shelves: the lowest's underside to the highest's top; 押入: the 枕棚's top (none: the 中段's)
  // From the floor: a cabinet's and the shelves' underside, a counter's top, a pipe's centre, a rail's top.
  double mount = 0;
  double board = 0;   // a board's thickness; a pipe's and a rail's diameter
  int tiers = 0;      // shelves: the boards; a cabinet: the boards inside
  int doors = 0;      // a cabinet's (0: open)
  double middle = 0;      // 押入: the 中段's top (0: none)
  double upperDepth = 0;  // 押入: the 枕棚's depth (0: none)
  std::string mark;   // 造1 …
  std::string name;   // for people (empty: the kind's)
  std::string material, finish, hardware, backing, note;  // as given; empty: 未入力 on the drawings
  std::optional<bool> needsBacking;  // whether its wall needs 下地の補強 (none: as is usual for the kind)
  bool guide = true;  // its sizes are still the usual ones, nobody's own
  // Lane fitout1. The part of the wall with 下地 (合板・受け材) behind it, as a person gave it: its width (its middle at the
  // piece's), its lower and upper edge from the floor; below 0: not given.
  double backingWidth = -1, backingBottom = -1, backingTop = -1;
  bool backingGiven() const { return backingWidth > 0 && backingBottom >= 0 && backingTop > backingBottom; }
  std::string shelfType;  // the boards of shelves, of a cabinet: movable (可動) / fixed (固定); empty: not given
  int drawers = 0;        // a cabinet's 引出し, one over another: a column beside the doors, the whole front without doors
  bool drawersLeft = false;  // that column at the left end (else the right)
  int bars = 0;           // a 柵: its upright bars between the posts (0: what is in it is not given)
};

struct FurnishingKind {
  std::string key, label;
  FurnishingSpec usual;
  bool fill = false;     // goes from wall to wall (押入, ハンガーパイプ)
  bool backing = false;  // fixed to the wall alone: its wall usually needs 下地の補強
  std::string mountWord;  // what `mount` measures
};
// Lane fitout1: what the kinds have in common.
bool furnishingCabinet(const std::string& kind);  // doors, boards inside, drawers
bool furnishingBar(const std::string& kind);      // a round bar: `board` its diameter, `depth` to its centre
bool furnishingGuard(const std::string& kind);    // stands on the floor by itself (吹抜け, 階段の上り口)
bool furnishingSmall(const std::string& kind);    // 壁の小物
const std::vector<FurnishingKind>& furnishingKinds();
const FurnishingKind* furnishingKind(const std::string& key);

// The sizes put in order (a counter is one board high ...), or why they cannot be.
Result<FurnishingSpec> checkedFurnishing(FurnishingSpec spec);
std::vector<std::array<double, 6>> furnishingGuardParts(const FurnishingSpec& spec);  // x0, y0, z0, x1, y1, z1 in its own coordinates
double furnishingBottom(const FurnishingSpec& spec);  // from the floor
double furnishingTop(const FurnishingSpec& spec);
double furnishingReach(const FurnishingSpec& spec);   // out from the wall, the whole of it
TopoDS_Shape furnishingShape(const FurnishingSpec& spec);  // in its own coordinates; null when it cannot be made

struct FurnishingInfo {
  ObjectId id;
  FurnishingSpec spec;     // `mark` as it is shown: no two different ones share one
  gp_Trsf place;           // its own coordinates -> the world
  std::string label;       // its name for people
  ObjectId room;           // empty: in no closed room
  std::string roomName, level;
  std::vector<std::string> problems;  // 要確認, in words
  gp_Pnt at(double x, double y, double z) const { return gp_Pnt(x, y, z).Transformed(place); }
  gp_Dir front() const;  // out of the wall
  std::vector<gp_Pnt> outline() const;  // world, on the floor: back left, back right, front right, front left as one faces it
  bool needsBacking() const;
};
bool isFurnishing(const Object& object);
// Lane codereview15: what of a mirrored one is not the same turned over (its drawers beside its doors): its sizes and its shape.
Status turnFurnishingOver(Object& object);
// In the model's order; `all`: hidden ones too.
std::vector<FurnishingInfo> furnishingsIn(const Document& document, bool all = false);
std::optional<FurnishingInfo> furnishingOf(const Document& document, const ObjectId& id);

// Where one goes for a click at `pick` (world): its back to the room's wall nearest the click, slid along it to stay in the
// room; a kind that goes from wall to wall takes the wall's length (the wall without a door first) unless its width is the
// person's (`keepWidth`). Outside a room: at the click, facing -Y. `said`: the words for the person.
struct FurnishingFit {
  FurnishingSpec spec;
  gp_Trsf place;
  std::string room, said;
  bool inRoom = false;
  double wallLeft = 0, wallRight = 0;  // the wall's ends from its middle, along its own X (in a room)
};
FurnishingFit fitFurnishing(const Document& document, const FurnishingSpec& spec, const gp_Pnt& pick, bool keepWidth = false, bool usualDepth = false);
gp_Trsf furnishingPlace(const gp_Pnt& atWall, const gp_Dir& front);

// What a person asks for: keys not given stay (or are the kind's usual ones when placing).
struct FurnishingInput {
  std::string kind;  // placing only
  std::optional<double> width, depth, height, mount, board, middle, upperDepth;
  std::optional<double> backingWidth, backingBottom, backingTop;  // lane fitout1; below 0: taken away
  std::optional<int> tiers, doors, drawers, bars;
  std::optional<bool> drawersLeft;
  std::optional<std::string> shelfType;
  std::optional<std::string> mark, name, material, finish, hardware, backing, note;
  std::optional<bool> needsBacking;
  std::optional<gp_Pnt> position;  // placing: the click, or with `front` the middle of its back on the floor
  std::optional<gp_Dir> front;
  bool refit = false;  // changing: put again at the wall nearest its (new) place
  int keep = 0;        // changing the width: which end stays as one faces it: -1 left, 1 right, 0 the middle
  bool sized() const { return width || depth || height || mount || board || middle || upperDepth || tiers || doors || drawers || bars; }
};
// One undo step each; refused in words, nothing changed.
Result<ObjectId> placeFurnishing(Modeler& modeler, const FurnishingInput& input, std::string* said = nullptr);
Status changeFurnishing(Modeler& modeler, const ObjectId& id, const FurnishingInput& input, std::string* said = nullptr);

// The rooms that usually have some and have none (押入・クローゼット・玄関): 「造作が未入力の室」.
std::vector<std::string> roomsWithoutFurnishings(const Document& document);

std::string furnishingCatalogJson();
std::string furnishingsJson(const Document& document);
std::string furnishingJson(const Document& document, const ObjectId& id);
// A change as JSON keys (the screens' and the AI's): width, depth, height, mount, board, tiers, doors, middle, upper_depth, mark,
// name, material, finish, hardware, backing, note, needs_backing, position, front, refit, keep; lane fitout1: backing_width, backing_bottom,
// backing_top (null: taken away), shelf_type, drawers, drawer_side (left / right), bars. Unknown keys are refused.
Result<FurnishingInput> furnishingInputFromJson(const std::string& text);
}  // namespace sbr::doc
