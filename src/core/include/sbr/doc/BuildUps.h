// The symbols of the parts' build-ups (部位の構成の記号) on the construction drawings: a roof R1…, an outer wall W1…, an
// inner wall W…, a floor's structure FS1…, a floor's finish FF1… (not F1: the foundation's section mark) and a ceiling
// C1…, one for each build-up of the whole building. The 部位の構成表 says once what each is made of; the 矩計図 and the
// 天井伏図 point with the symbol alone. Everything is the model's: a part with no build-up given has no symbol.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
struct Object;

struct BuildUp {
  std::string code, part;     // "W1", 「外壁」
  std::string name;           // the type's name, may be empty
  std::string layers;         // 「窯業系サイディング 16＋通気胴縁（通気層） 18＋…」, outside or top first
  double thickness = 0.0;     // the layers' sum; 0: not known
  std::string insulation;
  std::vector<std::string> places;  // the storeys or the rooms, each once; a roof's: 「2FL の上」「下屋 1FL の上」
  bool insulationApart = false;     // lane drawreview5: its 外張り・内張り insulation is none of the layers (nor in their sum)
  double insulationUnder = 0.0;     // lane workset3: a floor's 充填 insulation in none of its layers: between the timbers under them (its thickness)
  // Lane finishspec1: its layers one by one, outside or top first (a ceiling's: its board and its finish), for the 部位の構成図.
  struct Layer {
    std::string name, role;
    double thickness = 0.0;  // 0: not given
    bool insulated = false;  // the insulation filled in goes in this one
  };
  std::vector<Layer> cut;
  std::string finish, base;  // the finish material's name (what is ordered) and what it is on; an inner wall and a floor's structure have none
};
struct BuildUps {
  std::vector<BuildUp> list;                 // roofs, outer walls, inner walls, floors, floor finishes, ceilings
  std::map<ObjectId, std::string> ofObject;  // a roof, a wall, a slab -> its symbol
  std::map<ObjectId, std::string> floorOf;   // a room (its marker) -> its floor finish's
  std::map<ObjectId, std::string> ceilingOf; // a room -> its ceiling's
  std::map<ObjectId, std::string> wallOf;    // lane detailrest2: a room -> its walls' finish's (WF1; what the wall is made of is W1)
  std::vector<std::string> bare;             // the parts there are with no build-up given: 「内壁（1FL）」
  std::vector<BuildUp> bareFloors;           // lane drawreview5: the floor slabs with none, by thickness (no symbol)
};
BuildUps buildUps(const Document& document);
// Lane workset3: the closed rooms' names as the tables list them: with the storey where rooms of one name are on two (「トイレ（1FL）」).
std::map<ObjectId, std::string> roomPlaceNames(const Document& document);
// base499: what a floor slab with no layers is known to be made of: the frame's 床下地合板 lying in the slab's own thickness and
// filling it from its underside, and the finish over them up to the FL (「床下地合板（架構）：構造用合板 特類 2級 12＋FL までの仕上げ 12」).
// Empty when there is none, or they do not fill it so.
std::string floorBoardsOf(const Document& document, const Object& slab);
// The rooms' ceiling symbols alone (the 天井伏図's), numbered through the building from the lowest storey.
std::map<ObjectId, std::string> ceilingCodes(const Document& document);
// 部位の構成表; no rows without a build-up.
inline constexpr const char* kBuildUpTableTitle = "部位の構成表";
draw::Table buildUpTable(const Document& document);
}  // namespace sbr::doc
